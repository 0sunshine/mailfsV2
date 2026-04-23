#pragma once
#include <string>
#include <nlohmann/json.hpp>
#include "../store/block_store.h"

// Build a hierarchical JSON file tree from the files in a folder.
// Tree is indexed by the directory components of local_path.
nlohmann::json build_file_tree(BlockStore& store, const std::string& folder);
