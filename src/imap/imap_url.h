#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <cstdio>

// Convert a UTF-8 IMAP folder name to a percent-encoded URL path segment.
// IMAP mailbox names use modified UTF-7 (RFC 3501) for non-ASCII characters,
// with ',' instead of '/' in the base64 alphabet.  The hierarchy delimiter '/'
// is kept as '/' in the URL.  '&' is percent-encoded as '%26'.
inline std::string imap_folder_to_url_path(const std::string& folder) {
    static const char b64[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+,";

    // Encode a run of UTF-16BE words in modified base64, no padding
    auto encode_utf16be = [&](const std::vector<uint16_t>& words) -> std::string {
        std::vector<uint8_t> bytes;
        for (uint16_t w : words) {
            bytes.push_back(static_cast<uint8_t>((w >> 8) & 0xFF));
            bytes.push_back(static_cast<uint8_t>(w & 0xFF));
        }
        std::string out;
        size_t i = 0;
        while (i < bytes.size()) {
            uint32_t b = 0;
            int valid = 0;
            for (int j = 0; j < 3 && i < bytes.size(); ++j, ++i) {
                b = (b << 8) | bytes[i];
                valid += 8;
            }
            b <<= (24 - valid);
            for (int j = 0; valid > 0 && j < 4; ++j) {
                out += b64[(b >> 18) & 0x3F];
                b <<= 6;
                valid -= 6;
            }
        }
        return out;
    };

    // Step 1: UTF-8 → IMAP modified UTF-7
    std::string mutf7;
    std::vector<uint16_t> non_ascii;

    auto flush = [&]() {
        if (!non_ascii.empty()) {
            mutf7 += '&';
            mutf7 += encode_utf16be(non_ascii);
            mutf7 += '-';
            non_ascii.clear();
        }
    };

    size_t i = 0;
    while (i < folder.size()) {
        unsigned char c = static_cast<unsigned char>(folder[i]);
        if (c == '/') {
            flush();
            mutf7 += '/';
            ++i;
        } else if (c < 0x80) {
            flush();
            if (c == '&') mutf7 += "&-";
            else          mutf7 += static_cast<char>(c);
            ++i;
        } else {
            // Decode UTF-8 codepoint
            uint32_t cp;
            int n;
            if      ((c & 0xE0) == 0xC0) { cp = c & 0x1F; n = 2; }
            else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; n = 3; }
            else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; n = 4; }
            else                          { cp = 0xFFFD;   n = 1; }
            for (int j = 1; j < n && i + j < folder.size(); ++j)
                cp = (cp << 6) | (static_cast<unsigned char>(folder[i + j]) & 0x3F);
            i += n;
            if (cp >= 0x10000) {
                cp -= 0x10000;
                non_ascii.push_back(static_cast<uint16_t>(0xD800 | (cp >> 10)));
                non_ascii.push_back(static_cast<uint16_t>(0xDC00 | (cp & 0x3FF)));
            } else {
                non_ascii.push_back(static_cast<uint16_t>(cp));
            }
        }
    }
    flush();

    // Step 2: percent-encode '&' (used by modified UTF-7) for URL safety
    std::string out;
    for (unsigned char c : mutf7) {
        if (c == '&') {
            out += "%26";
        } else if (c > 0x7E || c < 0x21 || c == '%' || c == '?' || c == '#') {
            char buf[4];
            snprintf(buf, sizeof(buf), "%%%02X", c);
            out += buf;
        } else {
            out += static_cast<char>(c);
        }
    }
    return out;
}
