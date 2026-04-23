#include <gtest/gtest.h>
#include "mime/builder.h"
#include "mime/parser.h"
#include <string>
#include <vector>

// ---- Subject parsing ----

TEST(SubjectParse, BasicAscii) {
    std::string filename, content_type;
    uint32_t bi, total;
    parse_subject("report.pdf/application%2Fpdf/2-10", filename, content_type, bi, total);
    EXPECT_EQ(filename,     "report.pdf");
    EXPECT_EQ(content_type, "application%2Fpdf");
    EXPECT_EQ(bi,    2u);
    EXPECT_EQ(total, 10u);
}

TEST(SubjectParse, UrlEncodedFilename) {
    std::string filename, content_type;
    uint32_t bi, total;
    parse_subject("hello%20world.txt/plain/0-1", filename, content_type, bi, total);
    EXPECT_EQ(filename, "hello world.txt");
    EXPECT_EQ(bi, 0u);
    EXPECT_EQ(total, 1u);
}

TEST(SubjectParse, InvalidMissingSlash) {
    std::string f, ct; uint32_t bi, tot;
    EXPECT_THROW(parse_subject("noslash", f, ct, bi, tot), std::invalid_argument);
}

TEST(SubjectParse, InvalidMissingDash) {
    std::string f, ct; uint32_t bi, tot;
    EXPECT_THROW(parse_subject("file/plain/nodash", f, ct, bi, tot), std::invalid_argument);
}

// ---- Email metadata parsing ----

TEST(MetadataParse, RoundTrip) {
    const std::string body =
        "subject:test.bin/plain/0-3\r\n"
        "filemd5:aabbccddeeff00112233445566778899\r\n"
        "blockmd5:11223344556677889900aabbccddeeff\r\n"
        "filesize:12345678\r\n"
        "blocksize:4194304\r\n"
        "createtime:2026-01-01T00:00:00Z\r\n"
        "owner:testuser\r\n"
        "localpath:/tmp/test.bin\r\n"
        "mailfolder:INBOX\r\n";

    auto m = parse_email_metadata(body);
    EXPECT_EQ(m.filename,     "test.bin");
    EXPECT_EQ(m.content_type, "plain");
    EXPECT_EQ(m.block_index,  0u);
    EXPECT_EQ(m.total_blocks, 3u);
    EXPECT_EQ(m.file_md5,    "aabbccddeeff00112233445566778899");
    EXPECT_EQ(m.block_md5,   "11223344556677889900aabbccddeeff");
    EXPECT_EQ(m.file_size,   12345678u);
    EXPECT_EQ(m.block_size,  4194304u);
    EXPECT_EQ(m.owner,       "testuser");
    EXPECT_EQ(m.local_path,  "/tmp/test.bin");
    EXPECT_EQ(m.mail_folder, "INBOX");
}

TEST(MetadataParse, MissingSubjectThrows) {
    const std::string body = "filemd5:abc123\r\n";
    EXPECT_THROW(parse_email_metadata(body), std::invalid_argument);
}

// ---- MIME build + parse roundtrip ----

TEST(MimeBuildParse, AttachmentRoundTrip) {
    // Build a MIME message
    MimeParams p;
    p.from_addr    = "sender@example.com";
    p.to_addr      = "receiver@example.com";
    p.subject      = "data.bin/plain/0-1";
    p.filename     = "data.bin";
    p.metadata_body =
        "subject:data.bin/plain/0-1\r\n"
        "filemd5:deadbeef\r\n"
        "blockmd5:cafebabe\r\n"
        "filesize:5\r\n"
        "blocksize:5\r\n"
        "createtime:2026-01-01T00:00:00Z\r\n"
        "owner:tester\r\n"
        "localpath:/tmp/data.bin\r\n"
        "mailfolder:INBOX\r\n";
    p.block_data = {0x48, 0x65, 0x6c, 0x6c, 0x6f}; // "Hello"

    auto raw = build_mime_message(p);
    std::string raw_str(raw.begin(), raw.end());

    // Extract attachment back
    auto decoded = extract_attachment(raw_str);
    ASSERT_EQ(decoded.size(), 5u);
    EXPECT_EQ(std::string(decoded.begin(), decoded.end()), "Hello");
}

TEST(MimeBuildParse, LargerPayload) {
    MimeParams p;
    p.from_addr = "a@b.com";
    p.to_addr   = "c@d.com";
    p.subject   = "big.bin/plain/0-1";
    p.filename  = "big.bin";
    p.metadata_body = "subject:big.bin/plain/0-1\r\nfilemd5:x\r\nblockmd5:y\r\n"
                      "filesize:1024\r\nblocksize:1024\r\ncreatetime:2026-01-01T00:00:00Z\r\n"
                      "owner:u\r\nlocalpath:/tmp/b\r\nmailfolder:I\r\n";
    // 1 KB of incrementing bytes
    p.block_data.resize(1024);
    for (int i = 0; i < 1024; ++i) p.block_data[i] = static_cast<uint8_t>(i & 0xFF);

    auto raw = build_mime_message(p);
    std::string raw_str(raw.begin(), raw.end());
    auto decoded = extract_attachment(raw_str);

    ASSERT_EQ(decoded.size(), 1024u);
    EXPECT_EQ(decoded, p.block_data);
}

// ---- url_decode ----

TEST(UrlDecode, PlusAsSpace) {
    EXPECT_EQ(url_decode("hello+world"), "hello world");
}

TEST(UrlDecode, PercentEncoded) {
    EXPECT_EQ(url_decode("hello%20world"), "hello world");
}

TEST(UrlDecode, ChinesePath) {
    // %E6%96%87%E4%BB%B6 = UTF-8 for "文件"
    std::string result = url_decode("%E6%96%87%E4%BB%B6");
    EXPECT_EQ(result.size(), 6u); // 3 bytes per Han character × 2
}
