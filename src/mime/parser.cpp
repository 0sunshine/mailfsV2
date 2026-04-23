#include "parser.h"
#include "../crypto/crypto.h"
#include <sstream>
#include <stdexcept>
#include <algorithm>
#include <cctype>

std::string url_decode(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size()) {
            int val = 0;
            for (int j = 1; j <= 2; ++j) {
                char c = s[i + j];
                val <<= 4;
                if      (c >= '0' && c <= '9') val |= c - '0';
                else if (c >= 'a' && c <= 'f') val |= c - 'a' + 10;
                else if (c >= 'A' && c <= 'F') val |= c - 'A' + 10;
            }
            out += static_cast<char>(val);
            i += 2;
        } else if (s[i] == '+') {
            out += ' ';
        } else {
            out += s[i];
        }
    }
    return out;
}

void parse_subject(const std::string& subject, std::string& filename,
                   std::string& content_type, uint32_t& block_index,
                   uint32_t& total_blocks) {
    // Format: encoded_filename/contentType/blockIndex-totalBlocks
    auto slash1 = subject.find('/');
    if (slash1 == std::string::npos)
        throw std::invalid_argument("Invalid subject format: " + subject);
    auto slash2 = subject.find('/', slash1 + 1);
    if (slash2 == std::string::npos)
        throw std::invalid_argument("Invalid subject format: " + subject);

    filename     = url_decode(subject.substr(0, slash1));
    content_type = subject.substr(slash1 + 1, slash2 - slash1 - 1);

    std::string range = subject.substr(slash2 + 1);
    auto dash = range.find('-');
    if (dash == std::string::npos)
        throw std::invalid_argument("Invalid block range in subject: " + subject);
    block_index  = static_cast<uint32_t>(std::stoul(range.substr(0, dash)));
    total_blocks = static_cast<uint32_t>(std::stoul(range.substr(dash + 1)));
}

EmailBodyMeta parse_email_metadata(const std::string& body_text) {
    EmailBodyMeta m;
    std::istringstream iss(body_text);
    std::string line;

    while (std::getline(iss, line)) {
        // Strip trailing \r
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        auto colon = line.find(':');
        if (colon == std::string::npos) continue;

        std::string key   = line.substr(0, colon);
        std::string value = line.substr(colon + 1);
        // Trim leading space from value
        while (!value.empty() && value.front() == ' ') value.erase(value.begin());

        if      (key == "subject")    m.subject     = value;
        else if (key == "filemd5")    m.file_md5    = value;
        else if (key == "blockmd5")   m.block_md5   = value;
        else if (key == "filesize")   m.file_size   = std::stoull(value);
        else if (key == "blocksize")  m.block_size  = static_cast<uint32_t>(std::stoul(value));
        else if (key == "createtime") m.create_time = value;
        else if (key == "owner")      m.owner       = value;
        else if (key == "localpath")  m.local_path  = value;
        else if (key == "mailfolder") m.mail_folder = value;
    }

    if (m.subject.empty())
        throw std::invalid_argument("Missing 'subject' field in email metadata");

    parse_subject(m.subject, m.filename, m.content_type, m.block_index, m.total_blocks);

    return m;
}

std::vector<uint8_t> extract_attachment(const std::string& raw_mime) {
    // Find the second MIME boundary part (after the text/plain metadata)
    // Locate Content-Type: multipart/mixed boundary
    auto ct_pos = raw_mime.find("Content-Type: multipart/mixed");
    if (ct_pos == std::string::npos) {
        // Not multipart — decode entire body as base64
        auto header_end = raw_mime.find("\r\n\r\n");
        if (header_end == std::string::npos) return {};
        std::string b64 = raw_mime.substr(header_end + 4);
        // Remove whitespace
        b64.erase(std::remove_if(b64.begin(), b64.end(), ::isspace), b64.end());
        return base64_decode(b64);
    }

    auto bound_pos = raw_mime.find("boundary=", ct_pos);
    if (bound_pos == std::string::npos) return {};
    bound_pos += 9;
    char delim = raw_mime[bound_pos] == '"' ? '"' : '\n';
    size_t bound_end = (delim == '"')
        ? raw_mime.find('"', bound_pos + 1)
        : raw_mime.find_first_of("\r\n", bound_pos);
    std::string boundary = "--" + raw_mime.substr(
        (delim == '"') ? bound_pos + 1 : bound_pos,
        (delim == '"') ? bound_end - bound_pos - 1 : bound_end - bound_pos);

    // Find second boundary occurrence (start of attachment part)
    auto first_bound = raw_mime.find(boundary);
    if (first_bound == std::string::npos) return {};
    auto second_bound = raw_mime.find(boundary, first_bound + boundary.size());
    if (second_bound == std::string::npos) return {};

    // Skip headers of second part
    auto part2_start = second_bound + boundary.size() + 2; // +2 for \r\n
    auto part2_body  = raw_mime.find("\r\n\r\n", part2_start);
    if (part2_body == std::string::npos) return {};
    part2_body += 4;

    // Find end of second part
    auto part2_end = raw_mime.find(boundary, part2_body);
    std::string b64 = (part2_end == std::string::npos)
        ? raw_mime.substr(part2_body)
        : raw_mime.substr(part2_body, part2_end - part2_body - 2); // -2 for \r\n before boundary

    // Remove whitespace
    b64.erase(std::remove_if(b64.begin(), b64.end(), ::isspace), b64.end());
    if (b64.empty()) return {};
    return base64_decode(b64);
}
