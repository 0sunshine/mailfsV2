#pragma once
#include <string>
#include <vector>
#include <cstdint>

struct MimeParams {
    std::string subject;       // e.g. "file.mp4/plain/714-856"
    std::string metadata_body; // key:value lines (the text/plain part)
    std::string filename;      // attachment filename
    std::vector<uint8_t> block_data; // raw block bytes (will be base64 encoded)
    std::string from_addr;     // e.g. "mailfs@localhost"
    std::string to_addr;       // e.g. "mailfs@localhost"
};

// Build a multipart/mixed RFC-2822 message:
//   Part 1: text/plain — metadata_body
//   Part 2: application/octet-stream — base64(block_data)
std::vector<uint8_t> build_mime_message(const MimeParams& p);
