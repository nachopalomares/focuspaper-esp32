#pragma once

#include "core/app_controller.h"
#include <cstddef>
#include <string>

class SimHttpServer {
public:
    static constexpr size_t MAX_BODY_BYTES = 131072;

    SimHttpServer() = default;
    ~SimHttpServer();

    bool start(int preferred_port = 8080);
    void stop();
    void poll(AppController& app);

    bool is_running() const { return listen_fd_ >= 0; }
    int port() const { return port_; }
    std::string url() const;

private:
    void handle_client(int client_fd, AppController& app);
    int listen_fd_ = -1;
    int port_ = 8080;
};
