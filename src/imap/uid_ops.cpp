#include "uid_ops.h"
#include "retry.h"
#include <sstream>
#include <algorithm>
#include <curl/curl.h>

static size_t write_to_string(char* ptr, size_t size, size_t nmemb, void* ud) {
    auto* s = static_cast<std::string*>(ud);
    s->append(ptr, size * nmemb);
    return size * nmemb;
}

static size_t discard_write(void*, size_t size, size_t nmemb, void*) {
    return size * nmemb;
}

static std::string folder_url(const ImapConn& conn, const std::string& folder) {
    // URL-encode the folder name (basic: replace spaces with %20)
    std::string enc;
    for (unsigned char c : folder) {
        if (c == ' ')       enc += "%20";
        else if (c == '/')  enc += '/';
        else                enc += static_cast<char>(c);
    }
    return conn.base_url + enc;
}

std::vector<uint32_t> imap_list_uids(const ImapConn& conn,
                                      const std::string& folder,
                                      const RetryConfig& retry) {
    std::string response;
    with_retry(retry, "UID SEARCH ALL", [&]() {
        CurlHandle h;
        CURL* curl = h.get();

        curl_easy_setopt(curl, CURLOPT_USERNAME, conn.user.c_str());
        curl_easy_setopt(curl, CURLOPT_PASSWORD, conn.pass.c_str());
        curl_easy_setopt(curl, CURLOPT_URL,      folder_url(conn, folder).c_str());
        curl_easy_setopt(curl, CURLOPT_USE_SSL,  CURLUSESSL_ALL);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, conn.verify_ssl ? 1L : 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, conn.verify_ssl ? 2L : 0L);
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "UID SEARCH ALL");
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_to_string);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);

        curl_exec_or_throw(curl, "UID SEARCH ALL");
    });

    // Parse "* SEARCH 1 2 3 ..." lines
    std::vector<uint32_t> uids;
    std::istringstream iss(response);
    std::string line;
    while (std::getline(iss, line)) {
        if (line.rfind("* SEARCH", 0) != 0) continue;
        std::istringstream parts(line.substr(8));
        uint32_t uid;
        while (parts >> uid) uids.push_back(uid);
    }
    std::sort(uids.begin(), uids.end());
    return uids;
}

void imap_delete_uid(const ImapConn& conn,
                     const std::string& folder,
                     uint32_t uid,
                     const RetryConfig& retry) {
    // Step 1: UID STORE +FLAGS (\Deleted)
    with_retry(retry, "UID STORE +FLAGS", [&]() {
        CurlHandle h;
        CURL* curl = h.get();

        curl_easy_setopt(curl, CURLOPT_USERNAME, conn.user.c_str());
        curl_easy_setopt(curl, CURLOPT_PASSWORD, conn.pass.c_str());
        curl_easy_setopt(curl, CURLOPT_URL,      folder_url(conn, folder).c_str());
        curl_easy_setopt(curl, CURLOPT_USE_SSL,  CURLUSESSL_ALL);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, conn.verify_ssl ? 1L : 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, conn.verify_ssl ? 2L : 0L);

        std::string cmd = "UID STORE " + std::to_string(uid) + " +FLAGS (\\Deleted)";
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, cmd.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, discard_write);

        curl_exec_or_throw(curl, "UID STORE +FLAGS");
    });

    // Step 2: EXPUNGE
    with_retry(retry, "EXPUNGE", [&]() {
        CurlHandle h;
        CURL* curl = h.get();

        curl_easy_setopt(curl, CURLOPT_USERNAME, conn.user.c_str());
        curl_easy_setopt(curl, CURLOPT_PASSWORD, conn.pass.c_str());
        curl_easy_setopt(curl, CURLOPT_URL,      folder_url(conn, folder).c_str());
        curl_easy_setopt(curl, CURLOPT_USE_SSL,  CURLUSESSL_ALL);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, conn.verify_ssl ? 1L : 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, conn.verify_ssl ? 2L : 0L);
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "EXPUNGE");
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, discard_write);

        curl_exec_or_throw(curl, "EXPUNGE");
    });
}
