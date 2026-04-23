#pragma once
#include <string>
#include <cstdint>
#include <vector>

// Parsed metadata from an email body text/plain part
struct EmailBodyMeta {
    std::string subject;      // filename/contentType/blockIndex-totalBlocks
    std::string file_md5;
    std::string block_md5;
    uint64_t    file_size{0};
    uint32_t    block_size{0};
    std::string create_time;  // ISO 8601
    std::string owner;
    std::string local_path;
    std::string mail_folder;

    // Parsed from subject
    std::string filename;
    std::string content_type;
    uint32_t    block_index{0};
    uint32_t    total_blocks{0};
};

// Parse key:value lines from text/plain metadata body
// Throws std::invalid_argument if required fields missing
EmailBodyMeta parse_email_metadata(const std::string& body_text);

// Parse "filename/contentType/blockIndex-totalBlocks" from subject field
void parse_subject(const std::string& subject, std::string& filename,
                   std::string& content_type, uint32_t& block_index,
                   uint32_t& total_blocks);

// Decode %XX URL encoding
std::string url_decode(const std::string& s);

// Decode attachment base64 body from raw MIME message (second part)
std::vector<uint8_t> extract_attachment(const std::string& raw_mime);
