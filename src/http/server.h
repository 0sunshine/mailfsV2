#pragma once
#include <string>
#include <functional>
#include "../config/config.h"

// Forward-declare so callers can call stop() without pulling in httplib.h
namespace httplib { class Server; }

struct HttpServerOptions {
    std::string addr{"0.0.0.0"};
    int         port{8080};
    std::string basic_user;  // empty = no auth
    std::string basic_pass;
    std::string db_path;
    AccountConfig account;
    RetryConfig   retry;
    // Optional: called with the server instance just before listen() starts.
    // Callers can capture the pointer and call server->stop() later.
    std::function<void(httplib::Server&)> on_ready;
};

// Start blocking HTTP server. Returns after stop() is called.
void run_http_server(const HttpServerOptions& opts);
