#include "block_store.h"
#include <stdexcept>

BlockStore::BlockStore(std::shared_ptr<SQLite::Database> db) : db_(std::move(db)) {}

void BlockStore::upsert(const BlockRecord& r) {
    SQLite::Statement stmt(*db_,
        "INSERT OR REPLACE INTO block_index "
        "(mail_folder, local_path, filename, file_md5, block_md5, "
        " file_size, block_size, block_index, total_blocks, mail_uid, "
        " create_time, owner, content_type) "
        "VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?)");
    stmt.bind(1,  r.mail_folder);
    stmt.bind(2,  r.local_path);
    stmt.bind(3,  r.filename);
    stmt.bind(4,  r.file_md5);
    stmt.bind(5,  r.block_md5);
    stmt.bind(6,  static_cast<int64_t>(r.file_size));
    stmt.bind(7,  static_cast<int>(r.block_size));
    stmt.bind(8,  static_cast<int>(r.block_index));
    stmt.bind(9,  static_cast<int>(r.total_blocks));
    stmt.bind(10, static_cast<int>(r.mail_uid));
    stmt.bind(11, r.create_time);
    stmt.bind(12, r.owner);
    stmt.bind(13, r.content_type);
    stmt.exec();
}

std::vector<BlockRecord> BlockStore::get_blocks(const std::string& folder,
                                                  const std::string& local_path) {
    // One row per block_index: choose the row with the highest mail_uid (latest upload).
    SQLite::Statement stmt(*db_,
        "SELECT id, mail_folder, local_path, filename, file_md5, block_md5, "
        "file_size, block_size, block_index, total_blocks, mail_uid, "
        "create_time, owner, content_type "
        "FROM block_index "
        "WHERE mail_folder=? AND local_path=? "
        "  AND id IN ( "
        "    SELECT MAX(id) FROM block_index "
        "    WHERE mail_folder=? AND local_path=? "
        "    GROUP BY block_index "
        "  ) "
        "ORDER BY block_index ASC");
    stmt.bind(1, folder);
    stmt.bind(2, local_path);
    stmt.bind(3, folder);
    stmt.bind(4, local_path);

    std::vector<BlockRecord> result;
    while (stmt.executeStep()) {
        BlockRecord r;
        r.id           = stmt.getColumn(0).getInt64();
        r.mail_folder  = stmt.getColumn(1).getString();
        r.local_path   = stmt.getColumn(2).getString();
        r.filename     = stmt.getColumn(3).getString();
        r.file_md5     = stmt.getColumn(4).getString();
        r.block_md5    = stmt.getColumn(5).getString();
        r.file_size    = static_cast<uint64_t>(stmt.getColumn(6).getInt64());
        r.block_size   = static_cast<uint32_t>(stmt.getColumn(7).getInt());
        r.block_index  = static_cast<uint32_t>(stmt.getColumn(8).getInt());
        r.total_blocks = static_cast<uint32_t>(stmt.getColumn(9).getInt());
        r.mail_uid     = static_cast<uint32_t>(stmt.getColumn(10).getInt());
        r.create_time  = stmt.getColumn(11).getString();
        r.owner        = stmt.getColumn(12).getString();
        r.content_type = stmt.getColumn(13).getString();
        result.push_back(r);
    }
    return result;
}

std::vector<FileInfo> BlockStore::list_files(const std::string& folder) {
    SQLite::Statement stmt(*db_,
        "SELECT local_path, filename, file_md5, file_size, total_blocks, "
        "MIN(create_time) as create_time, owner "
        "FROM block_index WHERE mail_folder=? "
        "GROUP BY local_path ORDER BY local_path ASC");
    stmt.bind(1, folder);

    std::vector<FileInfo> result;
    while (stmt.executeStep()) {
        FileInfo fi;
        fi.local_path   = stmt.getColumn(0).getString();
        fi.filename     = stmt.getColumn(1).getString();
        fi.file_md5     = stmt.getColumn(2).getString();
        fi.file_size    = static_cast<uint64_t>(stmt.getColumn(3).getInt64());
        fi.total_blocks = static_cast<uint32_t>(stmt.getColumn(4).getInt());
        fi.create_time  = stmt.getColumn(5).getString();
        fi.owner        = stmt.getColumn(6).getString();
        result.push_back(fi);
    }
    return result;
}

bool BlockStore::is_complete(const std::string& folder, const std::string& local_path) {
    SQLite::Statement stmt(*db_,
        "SELECT COUNT(DISTINCT block_index), MAX(total_blocks) FROM block_index "
        "WHERE mail_folder=? AND local_path=?");
    stmt.bind(1, folder);
    stmt.bind(2, local_path);
    if (!stmt.executeStep()) return false;
    int count = stmt.getColumn(0).getInt();
    int total = stmt.getColumn(1).getInt();
    return count > 0 && count == total;
}

void BlockStore::delete_file(const std::string& folder, const std::string& local_path) {
    SQLite::Statement stmt(*db_,
        "DELETE FROM block_index WHERE mail_folder=? AND local_path=?");
    stmt.bind(1, folder);
    stmt.bind(2, local_path);
    stmt.exec();
}

void BlockStore::delete_by_uid(const std::string& folder, uint32_t mail_uid) {
    SQLite::Statement stmt(*db_,
        "DELETE FROM block_index WHERE mail_folder=? AND mail_uid=?");
    stmt.bind(1, folder);
    stmt.bind(2, static_cast<int>(mail_uid));
    stmt.exec();
}

void BlockStore::redirect_uid(const std::string& folder, uint32_t old_uid, uint32_t new_uid) {
    SQLite::Statement stmt(*db_,
        "UPDATE block_index SET mail_uid=? WHERE mail_folder=? AND mail_uid=?");
    stmt.bind(1, static_cast<int>(new_uid));
    stmt.bind(2, folder);
    stmt.bind(3, static_cast<int>(old_uid));
    stmt.exec();
}

std::vector<std::vector<BlockRecord>> BlockStore::find_duplicates(const std::string& folder) {
    // Find (file_md5, block_index) pairs with more than one distinct mail_uid
    // (records already redirected to the same UID are not duplicates)
    SQLite::Statement find_dup(*db_,
        "SELECT file_md5, block_index FROM block_index "
        "WHERE mail_folder=? "
        "GROUP BY file_md5, block_index HAVING COUNT(DISTINCT mail_uid)>1");
    find_dup.bind(1, folder);

    std::vector<std::vector<BlockRecord>> groups;
    while (find_dup.executeStep()) {
        std::string fmd5 = find_dup.getColumn(0).getString();
        int bidx         = find_dup.getColumn(1).getInt();

        // One representative record per distinct mail_uid (earliest id)
        SQLite::Statement get_recs(*db_,
            "SELECT id, mail_folder, local_path, filename, file_md5, block_md5, "
            "file_size, block_size, block_index, total_blocks, mail_uid, "
            "create_time, owner, content_type "
            "FROM block_index "
            "WHERE mail_folder=? AND file_md5=? AND block_index=? "
            "  AND id IN (SELECT MIN(id) FROM block_index "
            "              WHERE mail_folder=? AND file_md5=? AND block_index=? "
            "              GROUP BY mail_uid) "
            "ORDER BY create_time ASC, mail_uid ASC");
        get_recs.bind(1, folder);
        get_recs.bind(2, fmd5);
        get_recs.bind(3, bidx);
        get_recs.bind(4, folder);
        get_recs.bind(5, fmd5);
        get_recs.bind(6, bidx);

        std::vector<BlockRecord> group;
        while (get_recs.executeStep()) {
            BlockRecord r;
            r.id           = get_recs.getColumn(0).getInt64();
            r.mail_folder  = get_recs.getColumn(1).getString();
            r.local_path   = get_recs.getColumn(2).getString();
            r.filename     = get_recs.getColumn(3).getString();
            r.file_md5     = get_recs.getColumn(4).getString();
            r.block_md5    = get_recs.getColumn(5).getString();
            r.file_size    = static_cast<uint64_t>(get_recs.getColumn(6).getInt64());
            r.block_size   = static_cast<uint32_t>(get_recs.getColumn(7).getInt());
            r.block_index  = static_cast<uint32_t>(get_recs.getColumn(8).getInt());
            r.total_blocks = static_cast<uint32_t>(get_recs.getColumn(9).getInt());
            r.mail_uid     = static_cast<uint32_t>(get_recs.getColumn(10).getInt());
            r.create_time  = get_recs.getColumn(11).getString();
            r.owner        = get_recs.getColumn(12).getString();
            r.content_type = get_recs.getColumn(13).getString();
            group.push_back(r);
        }
        if (group.size() >= 2) groups.push_back(group);
    }
    return groups;
}
