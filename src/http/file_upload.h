#pragma once
#include "../config/config.h"

// Forward declaration — avoids including httplib.h in this header
namespace httplib { class Server; }

// Register POST /upload route on the server.
// Called from run_http_server() after all other routes are registered.
void register_upload_route(httplib::Server& svr,
                           const std::string& db_path,
                           const AccountConfig& account,
                           const RetryConfig& retry);
