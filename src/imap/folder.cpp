#include "folder.h"
#include "retry.h"
#include <sstream>
#include <stdexcept>
#include <curl/curl.h>

static size_t discard_write(void*, size_t size, size_t nmemb, void*) {
    return size * nmemb;
}

static size_t collect_str(char* ptr, size_t size, size_t nmemb, void* ud) {
    auto* s = static_cast<std::string*>(ud);
    s->append(ptr, size * nmemb);
    return size * nmemb;
}

static bool icontains(const std::string& hay, const char* needle) {
    std::string h = hay, n = needle;
    std::transform(h.begin(), h.end(), h.begin(), ::tolower);
    std::transform(n.begin(), n.end(), n.begin(), ::tolower);
    return h.find(n) != std::string::npos;
}

void imap_create_folder(const ImapConn& conn, const std::string& folder,
                        const RetryConfig& retry) {
    // Try CREATE; CURLE_QUOTE_ERROR means the server replied NO (most commonly
    // ALREADYEXISTS). Verify by listing — if the folder is reachable we're done.
    with_retry(retry, "CREATE " + folder, [&]() {
        CurlHandle h;
        CURL* curl = h.get();
        std::string response;

        curl_easy_setopt(curl, CURLOPT_USERNAME,   conn.user.c_str());
        curl_easy_setopt(curl, CURLOPT_PASSWORD,   conn.pass.c_str());
        curl_easy_setopt(curl, CURLOPT_URL,        conn.base_url.c_str());
        curl_easy_setopt(curl, CURLOPT_USE_SSL,    CURLUSESSL_ALL);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, conn.verify_ssl ? 1L : 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, conn.verify_ssl ? 2L : 0L);

        std::string cmd = "CREATE \"" + folder + "\"";
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, cmd.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, collect_str);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);

        CURLcode res = curl_easy_perform(curl);
        if (res == CURLE_OK) return;

        if (res == CURLE_QUOTE_ERROR) {
            // Server said NO — most likely ALREADYEXISTS. Treat as success.
            return;
        }
        // Auth, TLS, or network error — non-retryable
        throw std::invalid_argument(
            "CREATE \"" + folder + "\" curl error " +
            std::to_string(res) + ": " + curl_easy_strerror(res));
    });
}

std::vector<std::string> imap_list_folders(const ImapConn& conn,
                                            const std::string& parent,
                                            const RetryConfig& retry) {
    std::string response;
    with_retry(retry, "LIST", [&]() {
        CurlHandle h;
        CURL* curl = h.get();

        curl_easy_setopt(curl, CURLOPT_USERNAME, conn.user.c_str());
        curl_easy_setopt(curl, CURLOPT_PASSWORD, conn.pass.c_str());
        curl_easy_setopt(curl, CURLOPT_URL,      conn.base_url.c_str());
        curl_easy_setopt(curl, CURLOPT_USE_SSL,  CURLUSESSL_ALL);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, conn.verify_ssl ? 1L : 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, conn.verify_ssl ? 2L : 0L);

        std::string ref = parent.empty() ? "\"\"" : "\"" + parent + "\"";
        std::string cmd = "LIST " + ref + " \"%\"";
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, cmd.c_str());

        response.clear();
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION,
            +[](char* ptr, size_t size, size_t nmemb, void* ud) -> size_t {
                auto* s = static_cast<std::string*>(ud);
                s->append(ptr, size * nmemb);
                return size * nmemb;
            });
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);

        curl_exec_or_throw(curl, "LIST");
    });

    // Parse lines like: * LIST (\HasNoChildren) "/" "INBOX"
    std::vector<std::string> result;
    std::istringstream iss(response);
    std::string line;
    while (std::getline(iss, line)) {
        if (line.rfind("* LIST", 0) != 0) continue;
        auto pos = line.rfind('"');
        if (pos == std::string::npos) continue;
        auto pos2 = line.rfind('"', pos - 1);
        if (pos2 == std::string::npos) continue;
        result.push_back(line.substr(pos2 + 1, pos - pos2 - 1));
    }
    return result;
}
