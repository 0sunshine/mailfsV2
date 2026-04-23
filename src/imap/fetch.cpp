#include "fetch.h"
#include "retry.h"
#include <sstream>
#include <curl/curl.h>

static size_t write_bytes(char* ptr, size_t size, size_t nmemb, void* ud) {
    auto* v = static_cast<std::vector<uint8_t>*>(ud);
    v->insert(v->end(), reinterpret_cast<uint8_t*>(ptr),
              reinterpret_cast<uint8_t*>(ptr) + size * nmemb);
    return size * nmemb;
}

static size_t write_string(char* ptr, size_t size, size_t nmemb, void* ud) {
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
    return conn.base_url + enc + ";UID=" + std::to_string(0);
}

static std::string uid_url(const ImapConn& conn, const std::string& folder, uint32_t uid) {
    std::string enc;
    for (unsigned char c : folder) {
        if (c == ' ')      enc += "%20";
        else if (c == '/') enc += '/';
        else               enc += static_cast<char>(c);
    }
    return conn.base_url + enc + "/;UID=" + std::to_string(uid);
}

std::vector<uint8_t> imap_fetch_message(const ImapConn& conn,
                                         const std::string& folder,
                                         uint32_t uid,
                                         const RetryConfig& retry) {
    std::vector<uint8_t> buf;
    with_retry(retry, "UID FETCH RFC822", [&]() {
        CurlHandle h;
        CURL* curl = h.get();
        buf.clear();

        curl_easy_setopt(curl, CURLOPT_USERNAME, conn.user.c_str());
        curl_easy_setopt(curl, CURLOPT_PASSWORD, conn.pass.c_str());
        curl_easy_setopt(curl, CURLOPT_URL,      uid_url(conn, folder, uid).c_str());
        curl_easy_setopt(curl, CURLOPT_USE_SSL,  CURLUSESSL_ALL);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, conn.verify_ssl ? 1L : 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, conn.verify_ssl ? 2L : 0L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_bytes);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buf);

        curl_exec_or_throw(curl, "UID FETCH RFC822");
    });
    return buf;
}

std::string imap_fetch_body_text(const ImapConn& conn,
                                  const std::string& folder,
                                  uint32_t uid,
                                  const RetryConfig& retry) {
    // Fetch full message and extract text/plain part
    auto raw = imap_fetch_message(conn, folder, uid, retry);
    std::string msg(raw.begin(), raw.end());

    // Find the text/plain body: after the blank line separator of the first MIME part
    // Simple approach: find \r\n\r\n after headers, return everything up to the boundary
    auto header_end = msg.find("\r\n\r\n");
    if (header_end == std::string::npos) return msg;

    // For multipart, find the first part's body
    auto body_start = header_end + 4;
    // Find boundary in Content-Type header
    auto ct_pos = msg.find("Content-Type: multipart/mixed");
    if (ct_pos == std::string::npos) {
        // Not multipart, return entire body
        return msg.substr(body_start);
    }

    // Extract boundary=
    auto bound_pos = msg.find("boundary=", ct_pos);
    if (bound_pos == std::string::npos) return msg.substr(body_start);
    bound_pos += 9;
    char delim = msg[bound_pos] == '"' ? '"' : '\n';
    size_t bound_end = (delim == '"') ? msg.find('"', bound_pos + 1) : msg.find_first_of("\r\n", bound_pos);
    std::string boundary = "--" + msg.substr(
        (delim == '"') ? bound_pos + 1 : bound_pos,
        (delim == '"') ? bound_end - bound_pos - 1 : bound_end - bound_pos);

    // Find first part
    auto part1 = msg.find(boundary, body_start);
    if (part1 == std::string::npos) return msg.substr(body_start);
    part1 += boundary.size();
    // Skip \r\n after boundary
    if (msg.substr(part1, 2) == "\r\n") part1 += 2;
    // Find end of part1 headers
    auto part1_body = msg.find("\r\n\r\n", part1);
    if (part1_body == std::string::npos) return "";
    part1_body += 4;
    // Find next boundary
    auto part1_end = msg.find(boundary, part1_body);
    if (part1_end == std::string::npos) return msg.substr(part1_body);
    // Strip trailing \r\n
    size_t len = part1_end - part1_body;
    if (len >= 2) len -= 2;
    return msg.substr(part1_body, len);
}
