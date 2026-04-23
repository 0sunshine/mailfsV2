#include "client.h"
#include <stdexcept>
#include <sstream>

// Global curl init (call once at program start)
struct CurlGlobal {
    CurlGlobal()  { curl_global_init(CURL_GLOBAL_ALL); }
    ~CurlGlobal() { curl_global_cleanup(); }
};
static CurlGlobal g_curl;

CurlHandle::CurlHandle() : handle_(curl_easy_init()) {
    if (!handle_) throw std::runtime_error("curl_easy_init failed");
}

CurlHandle::~CurlHandle() {
    if (handle_) curl_easy_cleanup(handle_);
}

ImapConn make_conn(const AccountConfig& ac) {
    ImapConn c;
    c.host = ac.host;
    c.port = ac.port;
    c.user = ac.user;
    c.pass = ac.pass;
    std::ostringstream ss;
    ss << "imaps://" << ac.host << ":" << ac.port << "/";
    c.base_url   = ss.str();
    c.verify_ssl = ac.verify_ssl;
    return c;
}

bool is_retryable_curl_error(CURLcode code) {
    switch (code) {
        case CURLE_OPERATION_TIMEDOUT:
        case CURLE_COULDNT_CONNECT:
        case CURLE_RECV_ERROR:
        case CURLE_SEND_ERROR:
        case CURLE_GOT_NOTHING:
        case CURLE_PARTIAL_FILE:
            return true;
        default:
            return false;
    }
}

void curl_exec_or_throw(CURL* curl, const std::string& op) {
    CURLcode res = curl_easy_perform(curl);
    if (res == CURLE_OK) return;

    // Non-retryable: auth failure, TLS errors
    if (res == CURLE_LOGIN_DENIED ||
        res == CURLE_SSL_CONNECT_ERROR ||
        res == CURLE_SSL_CERTPROBLEM ||
        res == CURLE_SSL_CIPHER ||
        res == CURLE_SSL_CACERT ||
        res == CURLE_PEER_FAILED_VERIFICATION) {
        throw std::invalid_argument(
            op + " non-retryable error: " + curl_easy_strerror(res)
        );
    }

    if (is_retryable_curl_error(res)) {
        throw std::runtime_error(
            op + " transient error: " + curl_easy_strerror(res)
        );
    }

    // Other curl errors: treat as non-retryable
    throw std::invalid_argument(
        op + " curl error " + std::to_string(res) + ": " + curl_easy_strerror(res)
    );
}
