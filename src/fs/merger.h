#pragma once
#include <string>
#include <vector>
#include <cstdint>

// Reassemble blocks into output file and verify the file MD5.
// blocks: ordered list of raw block byte vectors (block_index order)
// expected_md5: hex MD5 of the complete file
// Throws std::runtime_error on MD5 mismatch or write failure.
void merge_blocks(const std::vector<std::vector<uint8_t>>& blocks,
                  const std::string& output_path,
                  const std::string& expected_file_md5);
