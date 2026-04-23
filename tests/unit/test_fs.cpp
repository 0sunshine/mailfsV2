#include <gtest/gtest.h>
#include "fs/splitter.h"
#include "fs/merger.h"
#include <filesystem>
#include <fstream>
#include <vector>
#include <cstdlib>

namespace fs = std::filesystem;

// Write bytes to a temp file, return its path
static fs::path write_temp(const std::vector<uint8_t>& data, const std::string& name) {
    fs::path p = fs::temp_directory_path() / name;
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    f.write(reinterpret_cast<const char*>(data.data()), data.size());
    return p;
}

// ---- split_file ----

TEST(Splitter, SingleBlockFile) {
    std::vector<uint8_t> data(100, 0xAB);
    auto path = write_temp(data, "mailfs_unit_single.bin");

    std::vector<BlockInfo> blocks;
    auto fhi = split_file(path.string(), 512,
                          [&](BlockInfo&& b){ blocks.push_back(std::move(b)); });

    EXPECT_EQ(blocks.size(), 1u);
    EXPECT_EQ(blocks[0].block_index,  0u);
    EXPECT_EQ(blocks[0].total_blocks, 1u);
    EXPECT_EQ(blocks[0].block_size,   100u);
    EXPECT_EQ(blocks[0].data,         data);
    EXPECT_EQ(fhi.file_size,          100u);
    EXPECT_EQ(fhi.total_blocks,       1u);
    EXPECT_EQ(fhi.file_md5,           blocks[0].block_md5); // single block: same hash

    fs::remove(path);
}

TEST(Splitter, MultiBlockFile) {
    // 500 bytes split into 200-byte chunks → 3 blocks (200, 200, 100)
    std::vector<uint8_t> data(500);
    for (size_t i = 0; i < data.size(); ++i) data[i] = static_cast<uint8_t>(i & 0xFF);
    auto path = write_temp(data, "mailfs_unit_multi.bin");

    std::vector<BlockInfo> blocks;
    auto fhi = split_file(path.string(), 200,
                          [&](BlockInfo&& b){ blocks.push_back(std::move(b)); });

    ASSERT_EQ(blocks.size(), 3u);
    EXPECT_EQ(blocks[0].block_size, 200u);
    EXPECT_EQ(blocks[1].block_size, 200u);
    EXPECT_EQ(blocks[2].block_size, 100u);
    EXPECT_EQ(fhi.total_blocks, 3u);
    EXPECT_EQ(fhi.file_size,    500u);

    // Verify block contents
    for (size_t i = 0; i < 3; ++i) {
        uint32_t off = static_cast<uint32_t>(i) * 200;
        uint32_t sz  = blocks[i].block_size;
        std::vector<uint8_t> expected(data.begin() + off, data.begin() + off + sz);
        EXPECT_EQ(blocks[i].data, expected) << "block " << i << " data mismatch";
    }

    fs::remove(path);
}

TEST(Splitter, DefaultChunkSize) {
    // chunk_size=0 should use DEFAULT_BLOCK_SIZE
    std::vector<uint8_t> data(10, 0x42);
    auto path = write_temp(data, "mailfs_unit_default.bin");

    std::vector<BlockInfo> blocks;
    auto fhi = split_file(path.string(), 0,
                          [&](BlockInfo&& b){ blocks.push_back(std::move(b)); });

    EXPECT_EQ(fhi.chunk_size, DEFAULT_BLOCK_SIZE);
    EXPECT_EQ(blocks.size(), 1u);

    fs::remove(path);
}

TEST(Splitter, EmptyFile) {
    auto path = write_temp({}, "mailfs_unit_empty.bin");

    std::vector<BlockInfo> blocks;
    auto fhi = split_file(path.string(), 512,
                          [&](BlockInfo&& b){ blocks.push_back(std::move(b)); });

    // Empty file: 1 block of size 0
    EXPECT_EQ(fhi.file_size, 0u);
    EXPECT_EQ(blocks.size(), 1u);
    EXPECT_EQ(blocks[0].block_size, 0u);

    fs::remove(path);
}

TEST(Splitter, BlockMD5Correct) {
    std::vector<uint8_t> data = {0x48, 0x65, 0x6c, 0x6c, 0x6f}; // "Hello"
    auto path = write_temp(data, "mailfs_unit_md5.bin");

    std::vector<BlockInfo> blocks;
    split_file(path.string(), 512,
               [&](BlockInfo&& b){ blocks.push_back(std::move(b)); });

    // MD5("Hello") = 8b1a9953c4611296a827abf8c47804d7
    EXPECT_EQ(blocks[0].block_md5, "8b1a9953c4611296a827abf8c47804d7");

    fs::remove(path);
}

// ---- merge_blocks ----

TEST(Merger, RoundTrip) {
    std::vector<uint8_t> data(500);
    for (size_t i = 0; i < data.size(); ++i) data[i] = static_cast<uint8_t>(i & 0xFF);
    auto src_path = write_temp(data, "mailfs_unit_merge_src.bin");
    fs::path dst_path = fs::temp_directory_path() / "mailfs_unit_merge_dst.bin";

    // Split
    std::vector<std::vector<uint8_t>> block_datas;
    auto fhi = split_file(src_path.string(), 200,
                          [&](BlockInfo&& b){ block_datas.push_back(std::move(b.data)); });

    // Merge
    merge_blocks(block_datas, dst_path.string(), fhi.file_md5);

    // Verify output (scope the ifstream so it's closed before remove)
    {
        std::ifstream out_f(dst_path, std::ios::binary);
        std::vector<uint8_t> result(
            (std::istreambuf_iterator<char>(out_f)),
            std::istreambuf_iterator<char>());
        EXPECT_EQ(result, data);
    }

    fs::remove(src_path);
    fs::remove(dst_path);
}

TEST(Merger, MD5MismatchThrows) {
    std::vector<std::vector<uint8_t>> blocks = {{0x01, 0x02}};
    fs::path dst = fs::temp_directory_path() / "mailfs_unit_bad_merge.bin";
    EXPECT_THROW(
        merge_blocks(blocks, dst.string(), "00000000000000000000000000000000"),
        std::runtime_error);
    fs::remove(dst);
}
