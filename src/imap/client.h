#pragma once
#include <string>
#include <vector>
#include <functional>
#include <curl/curl.h>
#include "../config/config.h"

// Thin RAII CURL handle
class CurlHandle {
public:
    CurlHandle();
    ~CurlHandle();
    CurlHandle(const CurlHandle&) = delete;
    CurlHandle& operator=(const CurlHandle&) = delete;

    CURL* get() const { return handle_; }

private:
    CURL* handle_;
};

// Connection parameters derived from AccountConfig
struct ImapConn {
    std::string host;
    int         port;
    std::string user;
    std::string pass;
    std::string base_url;  // e.g. "imaps://imap.qq.com:993/"
    bool        verify_ssl{true};
};

ImapConn make_conn(const AccountConfig& ac);

// Check whether a CURLcode represents a transient/retryable error
bool is_retryable_curl_error(CURLcode code);

// Execute a curl operation; throws std::runtime_error on retryable error,
// std::invalid_argument on non-retryable error (auth, TLS)
void curl_exec_or_throw(CURL* curl, const std::string& op);
