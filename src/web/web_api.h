#pragma once

#include "core/app_controller.h"
#include <string>

struct HttpResponse {
    int status_code = 200;
    std::string content_type = "application/json; charset=utf-8";
    std::string body;
};

namespace WebApi {

// Shared HTTP request router for both Mac simulator & ESP32-S3 WebServer
HttpResponse handle_request(AppController& app,
                            const std::string& method,
                            const std::string& path,
                            const std::string& body);

} // namespace WebApi
