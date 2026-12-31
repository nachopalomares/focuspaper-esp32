#include "sim_http_server.h"
#include "web/web_api.h"

#include <arpa/inet.h>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <netinet/in.h>
#include <sstream>
#include <sys/socket.h>
#include <unistd.h>

namespace {

constexpr size_t MAX_HEADER_BYTES = 16384;
constexpr int MAX_CLIENTS_PER_POLL = 4;
constexpr int READ_DEADLINE_MS = 1500;

std::string to_lower_ascii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string trim_ows(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) --b;
    return s.substr(a, b - a);
}

bool parse_content_length(const std::string& val, size_t& out_len) {
    std::string t = trim_ows(val);
    if (t.empty()) return false;
    for (unsigned char c : t) {
        if (!std::isdigit(c)) return false;
    }
    errno = 0;
    char* end = nullptr;
    unsigned long long parsed = std::strtoull(t.c_str(), &end, 10);
    if (errno == ERANGE || end != t.c_str() + t.size()) return false;
    out_len = static_cast<size_t>(parsed);
    return true;
}

const char* reason_phrase(int code) {
    switch (code) {
        case 200: return "OK";
        case 204: return "No Content";
        case 400: return "Bad Request";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 413: return "Payload Too Large";
        case 411: return "Length Required";
        case 500: return "Internal Server Error";
        case 501: return "Not Implemented";
        case 502: return "Bad Gateway";
        default:  return "Error";
    }
}

void send_all(int client_fd, const std::string& wire) {
    size_t sent = 0;
    int flags = 0;
#ifdef MSG_NOSIGNAL
    flags |= MSG_NOSIGNAL;
#endif
    while (sent < wire.size()) {
        ssize_t w = ::send(client_fd, wire.data() + sent, wire.size() - sent, flags);
        if (w <= 0) break;
        sent += static_cast<size_t>(w);
    }
}

void send_response(int client_fd, const HttpResponse& res, bool head_only = false) {
    std::ostringstream out;
    out << "HTTP/1.1 " << res.status_code << " " << reason_phrase(res.status_code) << "\r\n";
    if (!res.content_type.empty() && res.status_code != 204) {
        out << "Content-Type: " << res.content_type << "\r\n";
    }
    if (res.status_code != 204) {
        out << "Content-Length: " << res.body.size() << "\r\n";
    }
    out << "Connection: close\r\n"
        << "Cache-Control: no-store\r\n"
        << "X-Content-Type-Options: nosniff\r\n"
        << "X-Frame-Options: DENY\r\n"
        << "Content-Security-Policy: default-src 'self'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; img-src 'self' data: blob:; base-uri 'none'; frame-ancestors 'none'; form-action 'self'\r\n"
        << "\r\n";
    if (!head_only && res.status_code != 204) {
        out << res.body;
    }
    send_all(client_fd, out.str());
}

} // namespace

SimHttpServer::~SimHttpServer() {
    stop();
}

bool SimHttpServer::start(int preferred_port) {
    stop();
    for (int attempt = 0; attempt < 10; ++attempt) {
        int port = preferred_port + attempt;
        int fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) continue;

        int opt = 1;
        ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(static_cast<uint16_t>(port));

        if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0 &&
            ::listen(fd, 8) == 0) {
            int flags = ::fcntl(fd, F_GETFL, 0);
            ::fcntl(fd, F_SETFL, flags | O_NONBLOCK);
            listen_fd_ = fd;
            port_ = port;
            return true;
        }
        ::close(fd);
    }
    return false;
}

void SimHttpServer::stop() {
    if (listen_fd_ >= 0) {
        ::close(listen_fd_);
        listen_fd_ = -1;
    }
}

std::string SimHttpServer::url() const {
    return "http://localhost:" + std::to_string(port_);
}

void SimHttpServer::poll(AppController& app) {
    if (listen_fd_ < 0) return;
    for (int i = 0; i < MAX_CLIENTS_PER_POLL; ++i) {
        sockaddr_in cli{};
        socklen_t len = sizeof(cli);
        int cfd = ::accept(listen_fd_, reinterpret_cast<sockaddr*>(&cli), &len);
        if (cfd < 0) break;
        handle_client(cfd, app);
        ::close(cfd);
    }
}

void SimHttpServer::handle_client(int client_fd, AppController& app) {
    timeval tv{};
    tv.tv_sec = 0;
    tv.tv_usec = 300000;
    ::setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    ::setsockopt(client_fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#ifdef SO_NOSIGPIPE
    int nosig = 1;
    ::setsockopt(client_fd, SOL_SOCKET, SO_NOSIGPIPE, &nosig, sizeof(nosig));
#endif

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(READ_DEADLINE_MS);

    std::string raw;
    char buf[4096];
    size_t content_length = 0;
    size_t header_end = std::string::npos;
    bool has_content_length = false;
    bool is_chunked = false;
    std::string header_x_fp;
    std::string header_x_fp_pin;
    std::string header_content_type;
    std::string header_origin;
    std::string header_host;

    while (raw.size() < MAX_HEADER_BYTES + MAX_BODY_BYTES + 4) {
        if (std::chrono::steady_clock::now() >= deadline) {
            return;
        }
        ssize_t n = ::recv(client_fd, buf, sizeof(buf), 0);
        if (n <= 0) break;
        raw.append(buf, static_cast<size_t>(n));

        if (header_end == std::string::npos) {
            header_end = raw.find("\r\n\r\n");
            if (header_end == std::string::npos) {
                if (raw.size() > MAX_HEADER_BYTES) {
                    send_response(client_fd, {400, "application/json; charset=utf-8",
                                              "{\"ok\":false,\"error\":\"headers too large\"}"});
                    return;
                }
                continue;
            }
            if (header_end > MAX_HEADER_BYTES) {
                send_response(client_fd, {400, "application/json; charset=utf-8",
                                          "{\"ok\":false,\"error\":\"headers too large\"}"});
                return;
            }

            size_t line_start = raw.find("\r\n");
            if (line_start != std::string::npos) {
                line_start += 2;
                while (line_start < header_end) {
                    size_t line_end = raw.find("\r\n", line_start);
                    if (line_end == std::string::npos || line_end > header_end) line_end = header_end;
                    size_t colon = raw.find(':', line_start);
                    if (colon != std::string::npos && colon < line_end) {
                        std::string name = to_lower_ascii(trim_ows(raw.substr(line_start, colon - line_start)));
                        std::string val = trim_ows(raw.substr(colon + 1, line_end - (colon + 1)));
                        if (name == "content-length") {
                            if (!parse_content_length(val, content_length)) {
                                send_response(client_fd, {400, "application/json; charset=utf-8",
                                                          "{\"ok\":false,\"error\":\"invalid content-length\"}"});
                                return;
                            }
                            if (content_length > MAX_BODY_BYTES) {
                                send_response(client_fd, {413, "application/json; charset=utf-8",
                                                          "{\"ok\":false,\"error\":\"payload too large\"}"});
                                return;
                            }
                            has_content_length = true;
                        } else if (name == "transfer-encoding") {
                            if (to_lower_ascii(val).find("chunked") != std::string::npos) {
                                is_chunked = true;
                            }
                        } else if (name == "x-focuspaper") {
                            header_x_fp = val;
                        } else if (name == "x-focuspaper-pin") {
                            header_x_fp_pin = val;
                        } else if (name == "content-type") {
                            header_content_type = to_lower_ascii(val);
                        } else if (name == "origin") {
                            header_origin = to_lower_ascii(val);
                        } else if (name == "host") {
                            header_host = to_lower_ascii(val);
                        }
                    }
                    line_start = line_end + 2;
                }
            }

            if (is_chunked) {
                send_response(client_fd, {501, "application/json; charset=utf-8",
                                          "{\"ok\":false,\"error\":\"chunked encoding unsupported\"}"});
                return;
            }
        }

        if (header_end != std::string::npos && raw.size() >= header_end + 4 + content_length) {
            break;
        }
    }

    if (header_end == std::string::npos) return;

    size_t req_line_end = raw.find("\r\n");
    if (req_line_end == std::string::npos) return;
    std::istringstream req_line(raw.substr(0, req_line_end));
    std::string method, path;
    if (!(req_line >> method >> path) || method.empty() || path.empty()) {
        send_response(client_fd, {400, "application/json; charset=utf-8",
                                  "{\"ok\":false,\"error\":\"bad request\"}"});
        return;
    }

    size_t qpos = path.find('?');
    if (qpos != std::string::npos) path = path.substr(0, qpos);

    RequestMeta meta;
    meta.x_focuspaper = header_x_fp;
    meta.origin = header_origin;
    meta.host = header_host;
    meta.content_type = header_content_type;
    meta.pin = header_x_fp_pin;

    if (method == "POST") {
        bool csrf_ok = WebApi::validate_post_csrf(meta);
        if (!csrf_ok) {
            send_response(client_fd, {403, "application/json; charset=utf-8",
                                      "{\"ok\":false,\"error\":\"forbidden\"}"});
            return;
        }
        if (!has_content_length) {
            send_response(client_fd, {411, "application/json; charset=utf-8",
                                      "{\"ok\":false,\"error\":\"length required\"}"});
            return;
        }
    }

    if (raw.size() < header_end + 4 + content_length) {
        send_response(client_fd, {400, "application/json; charset=utf-8",
                                  "{\"ok\":false,\"error\":\"incomplete body\"}"});
        return;
    }

    std::string body = raw.substr(header_end + 4, content_length);
    HttpResponse res = WebApi::handle_request(app, method, path, body, meta);
    send_response(client_fd, res, method == "HEAD");
}
