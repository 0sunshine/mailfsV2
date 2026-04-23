#include "append.h"
#include "uid_ops.h"
#include "retry.h"
#include <sstream>
#include <cstring>
#include <algorithm>
#include <curl/curl.h>

struct ReadState {
    const uint8_t* data;
    size_t         remaining;
};

static size_t read_callback(char* buf, size_t size, size_t nmemb, void* ud) {
    auto* st = static_cast<ReadState*>(ud);
    size_t avail = size * nmemb;
    size_t to_copy = std::min(avail, st->remaining);
    std::memcpy(buf, st->data, to_copy);
    st->data      += to_copy;
    st->remaining -= to_copy;
    return to_copy;
}

static size_t collect_response(char* ptr, size_t size, size_t nmemb, void* ud) {
    auto* s = static_cast<std::string*>(ud);
    s->append(ptr, size * nmemb);
    return size * nmemb;
}

static std::string folder_url(const ImapConn& conn, const std::string& folder) {
    std::string enc;
    for (unsigned char c : folder) {
        if (c == ' ')      enc += "%20";
        else if (c == '/') enc += '/';
        else               enc += static_cast<char>(c);
    }
    return conn.base_url + enc;
}

uint32_t imap_append_message(const ImapConn& conn,
                              const std::string& folder,
                              const std::vector<uint8_t>& raw_mime,
                              const RetryConfig& retry) {
    std::string response;
    with_retry(retry, "APPEND", [&]() {
        CurlHandle h;
        CURL* curl = h.get();

        ReadState rs{raw_mime.data(), raw_mime.size()};

        curl_easy_setopt(curl, CURLOPT_USERNAME,   conn.user.c_str());
        curl_easy_setopt(curl, CURLOPT_PASSWORD,   conn.pass.c_str());
        curl_easy_setopt(curl, CURLOPT_URL,        folder_url(conn, folder).c_str());
        curl_easy_setopt(curl, CURLOPT_USE_SSL,    CURLUSESSL_ALL);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, conn.verify_ssl ? 1L : 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, conn.verify_ssl ? 2L : 0L);
        curl_easy_setopt(curl, CURLOPT_UPLOAD,     1L);
        curl_easy_setopt(curl, CURLOPT_INFILESIZE_LARGE,
                         static_cast<curl_off_t>(raw_mime.size()));
        curl_easy_setopt(curl, CURLOPT_READFUNCTION, read_callback);
        curl_easy_setopt(curl, CURLOPT_READDATA,     &rs);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, collect_response);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA,     &response);

        curl_exec_or_throw(curl, "APPEND");
    });

    // Try to parse APPENDUID from server response: [APPENDUID <uidvalidity> <uid>]
    auto pos = response.find("APPENDUID");
    if (pos != std::string::npos) {
        std::istringstream iss(response.substr(pos + 9));
        uint32_t uidvalidity = 0, uid = 0;
        iss >> uidvalidity >> uid;
        if (uid > 0) return uid;
    }

    // Fallback: UID SEARCH ALL to find the highest UID (just-appended message)
    auto uids = imap_list_uids(conn, folder, retry);
    if (!uids.empty()) {
        return *std::max_element(uids.begin(), uids.end());
    }
    return 0;
}
