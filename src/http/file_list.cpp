#include "file_list.h"
#include <sstream>

static nlohmann::json& get_or_create_dir(nlohmann::json& root,
                                          const std::vector<std::string>& parts,
                                          size_t depth) {
    if (depth >= parts.size() - 1) return root;
    const std::string& dir = parts[depth];
    if (!root["children"].contains(dir)) {
        root["children"][dir] = {{"type", "dir"}, {"name", dir}, {"children", nlohmann::json::object()}};
    }
    return get_or_create_dir(root["children"][dir], parts, depth + 1);
}

nlohmann::json build_file_tree(BlockStore& store, const std::string& folder) {
    auto files = store.list_files(folder);

    nlohmann::json tree = {{"type", "root"}, {"children", nlohmann::json::object()}};

    for (const auto& fi : files) {
        // Split local_path by path separators (avoid fs::path to keep UTF-8 intact on Windows)
        std::vector<std::string> parts;
        std::string token;
        for (char c : fi.local_path) {
            if (c == '/' || c == '\\') {
                if (!token.empty()) { parts.push_back(token); token.clear(); }
            } else {
                token += c;
            }
        }
        if (!token.empty()) parts.push_back(token);
        if (parts.empty()) continue;

        nlohmann::json& dir_node = get_or_create_dir(tree, parts, 0);

        std::string leaf = parts.back();
        dir_node["children"][leaf] = {
            {"type",         "file"},
            {"name",         fi.filename},
            {"local_path",   fi.local_path},
            {"file_md5",     fi.file_md5},
            {"file_size",    fi.file_size},
            {"total_blocks", fi.total_blocks},
            {"create_time",  fi.create_time},
            {"owner",        fi.owner}
        };
    }

    return tree;
}
