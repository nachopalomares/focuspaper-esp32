#include "sim_http_server.h"
#include "web/web_api.h"

#include <arpa/inet.h>
#include <cstring>
#include <fcntl.h>
#include <netinet/in.h>
#include <sstream>
#include <sys/socket.h>
#include <unistd.h>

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
    while (true) {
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

    std::string raw;
    char buf[4096];
    size_t content_length = 0;
    size_t header_end = std::string::npos;

    while (raw.size() < 131072) {
        ssize_t n = ::recv(client_fd, buf, sizeof(buf), 0);
        if (n <= 0) break;
        raw.append(buf, static_cast<size_t>(n));

        if (header_end == std::string::npos) {
            header_end = raw.find("\r\n\r\n");
            if (header_end != std::string::npos) {
                std::string headers = raw.substr(0, header_end);
                size_t cl = headers.find("Content-Length:");
                if (cl == std::string::npos) cl = headers.find("content-length:");
                if (cl != std::string::npos) {
                    content_length = static_cast<size_t>(std::atoi(headers.c_str() + cl + 15));
                }
            }
        }
        if (header_end != std::string::npos && raw.size() >= header_end + 4 + content_length) {
            break;
        }
    }

    if (header_end == std::string::npos) return;

    std::istringstream req_line(raw.substr(0, raw.find("\r\n")));
    std::string method, path;
    req_line >> method >> path;
    size_t qpos = path.find('?');
    if (qpos != std::string::npos) path = path.substr(0, qpos);

    std::string body = raw.substr(header_end + 4, content_length);
    HttpResponse res = WebApi::handle_request(app, method, path, body);

    const char* status_text = (res.status_code == 200) ? "OK" :
                              (res.status_code == 400) ? "Bad Request" : "Not Found";
    std::ostringstream out;
    out << "HTTP/1.1 " << res.status_code << " " << status_text << "\r\n"
        << "Content-Type: " << res.content_type << "\r\n"
        << "Content-Length: " << res.body.size() << "\r\n"
        << "Connection: close\r\n"
        << "Cache-Control: no-store\r\n\r\n"
        << res.body;
    std::string wire = out.str();
    size_t sent = 0;
    while (sent < wire.size()) {
        ssize_t w = ::send(client_fd, wire.data() + sent, wire.size() - sent, 0);
        if (w <= 0) break;
        sent += static_cast<size_t>(w);
    }
}
