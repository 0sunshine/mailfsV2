#pragma once
#include <string>
#include <vector>
#include <optional>
#include <memory>
#include <SQLiteCpp/SQLiteCpp.h>

struct BlockRecord {
    int64_t     id{0};
    std::string mail_folder;
    std::string local_path;
    std::string filename;
    std::string file_md5;
    std::string block_md5;
    uint64_t    file_size{0};
    uint32_t    block_size{0};
    uint32_t    block_index{0};
    uint32_t    total_blocks{0};
    uint32_t    mail_uid{0};
    std::string create_time;
    std::string owner;
    std::string content_type;
};

struct FileInfo {
    std::string local_path;
    std::string filename;
    std::string file_md5;
    uint64_t    file_size{0};
    uint32_t    total_blocks{0};
    std::string create_time;
    std::string owner;
};

class BlockStore {
public:
    explicit BlockStore(std::shared_ptr<SQLite::Database> db);

    // Insert or replace a block record
    void upsert(const BlockRecord& rec);

    // Get all blocks for a file (by folder + local_path), ordered by block_index
    std::vector<BlockRecord> get_blocks(const std::string& folder,
                                         const std::string& local_path);

    // List unique files in a folder (one FileInfo per unique local_path)
    std::vector<FileInfo> list_files(const std::string& folder);

    // Check if all blocks for a file are present
    bool is_complete(const std::string& folder, const std::string& local_path);

    // Delete all blocks for a file
    void delete_file(const std::string& folder, const std::string& local_path);

    // Delete a specific block by mail_uid
    void delete_by_uid(const std::string& folder, uint32_t mail_uid);

    // Redirect all DB records pointing to old_uid to point to new_uid instead
    void redirect_uid(const std::string& folder, uint32_t old_uid, uint32_t new_uid);

    // Find duplicate blocks: same file_md5 + block_index in same folder
    // Returns groups of duplicates (each group has >= 2 records)
    std::vector<std::vector<BlockRecord>> find_duplicates(const std::string& folder);

private:
    std::shared_ptr<SQLite::Database> db_;
};
