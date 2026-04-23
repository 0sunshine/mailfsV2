#include "file_download.h"
#include "../imap/client.h"
#include "../imap/fetch.h"
#include "../mime/parser.h"
#include <sstream>
#include <stdexcept>
#include <algorithm>

RangeRequest parse_range_header(const std::string& header) {
    RangeRequest r;
    // "bytes=N-M" or "bytes=N-"
    auto pos = header.find("bytes=");
    if (pos == std::string::npos) return r;
    r.has_range = true;
    std::string range = header.substr(pos + 6);
    auto dash = range.find('-');
    if (dash == std::string::npos) return r;
    std::string start_s = range.substr(0, dash);
    std::string end_s   = range.substr(dash + 1);
    r.range_start = start_s.empty() ? 0 : std::stoull(start_s);
    r.range_end   = end_s.empty()   ? 0 : std::stoull(end_s);
    return r;
}

int stream_download(const AccountConfig& account,
                    BlockStore& store,
                    const std::string& folder,
                    const std::string& local_path,
                    const RangeRequest& range,
                    const RetryConfig& retry,
                    std::function<bool(const char*, size_t)> write_cb,
                    uint64_t& out_content_length,
                    uint64_t& out_total_size) {
    auto blocks = store.get_blocks(folder, local_path);
    if (blocks.empty())
        throw std::runtime_error("File not found: " + local_path);

    uint64_t file_size   = blocks[0].file_size;
    uint32_t block_size  = blocks[0].block_size;
    uint32_t total_blks  = blocks[0].total_blocks;
    out_total_size       = file_size;

    uint64_t req_start = range.has_range ? range.range_start : 0;
    uint64_t req_end   = (range.has_range && range.range_end > 0)
        ? range.range_end
        : file_size - 1;
    if (req_end >= file_size) req_end = file_size - 1;

    out_content_length = req_end - req_start + 1;

    uint32_t start_block = static_cast<uint32_t>(req_start / block_size);
    uint64_t byte_skip   = req_start % block_size;
    uint64_t bytes_remaining = out_content_length;

    ImapConn conn = make_conn(account);

    for (uint32_t bi = start_block; bi < total_blks && bytes_remaining > 0; ++bi) {
        // Find the block record for this index
        const BlockRecord* rec = nullptr;
        for (const auto& b : blocks) {
            if (b.block_index == bi + 1) { rec = &b; break; }
        }
        if (!rec) throw std::runtime_error("Missing block " + std::to_string(bi));

        auto raw = imap_fetch_message(conn, folder, rec->mail_uid, retry);
        std::string raw_str(raw.begin(), raw.end());
        auto data = extract_attachment(raw_str);

        const uint8_t* src = data.data();
        size_t src_len     = data.size();

        // Apply byte_skip for the first block
        if (byte_skip > 0) {
            if (byte_skip >= src_len) {
                byte_skip -= src_len;
                continue;
            }
            src     += byte_skip;
            src_len -= static_cast<size_t>(byte_skip);
            byte_skip = 0;
        }

        size_t to_send = static_cast<size_t>((std::min)(static_cast<uint64_t>(src_len), bytes_remaining));
        if (!write_cb(reinterpret_cast<const char*>(src), to_send)) break;
        bytes_remaining -= to_send;
    }

    return range.has_range ? 206 : 200;
}
