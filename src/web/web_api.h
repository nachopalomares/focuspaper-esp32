#pragma once

#include "core/app_controller.h"
#include <string>

struct HttpResponse {
    int status_code = 200;
    std::string content_type = "application/json; charset=utf-8";
    std::string body;
};

struct RequestMeta {
    std::string x_focuspaper;
    std::string origin;
    std::string host;
    std::string content_type;
    std::string pin;
};

namespace WebApi {

bool validate_post_csrf(const RequestMeta& meta);
bool requires_pin(const AppController& app);
bool validate_pin(const AppController& app, const RequestMeta& meta);

// Shared HTTP request router for both Mac simulator & ESP32-S3 WebServer
HttpResponse handle_request(AppController& app,
                            const std::string& method,
                            const std::string& path,
                            const std::string& body);

HttpResponse handle_request(AppController& app,
                            const std::string& method,
                            const std::string& path,
                            const std::string& body,
                            const RequestMeta& meta);

} // namespace WebApi
