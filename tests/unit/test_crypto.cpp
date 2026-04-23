#include <gtest/gtest.h>
#include "crypto/crypto.h"
#include <cstring>

// ---- MD5 ----

TEST(MD5, EmptyString) {
    const uint8_t* data = reinterpret_cast<const uint8_t*>("");
    EXPECT_EQ(md5_hex(data, 0), "d41d8cd98f00b204e9800998ecf8427e");
}

TEST(MD5, ABC) {
    const std::string s = "abc";
    EXPECT_EQ(md5_hex(reinterpret_cast<const uint8_t*>(s.data()), s.size()),
              "900150983cd24fb0d6963f7d28e17f72");
}

TEST(MD5, QuickBrownFox) {
    const std::string s = "The quick brown fox jumps over the lazy dog";
    EXPECT_EQ(md5_hex(reinterpret_cast<const uint8_t*>(s.data()), s.size()),
              "9e107d9d372bb6826bd81d3542a419d6");
}

TEST(MD5, 64ByteBoundary) {
    // Exactly 64 bytes (one MD5 block) to test block boundary handling
    std::string s(64, 'a');
    auto h = md5_hex(reinterpret_cast<const uint8_t*>(s.data()), s.size());
    EXPECT_EQ(h.size(), 32u);
    EXPECT_NE(h, "d41d8cd98f00b204e9800998ecf8427e"); // not empty hash
}

TEST(MD5, IncrementalMatchesSingle) {
    const std::string a = "hello ";
    const std::string b = "world";
    const std::string ab = a + b;

    // Compute in one shot
    std::string expected = md5_hex(
        reinterpret_cast<const uint8_t*>(ab.data()), ab.size());

    // Compute incrementally
    crypto_detail::MD5Context ctx;
    crypto_detail::md5_init(ctx);
    crypto_detail::md5_update(ctx,
        reinterpret_cast<const uint8_t*>(a.data()), a.size());
    crypto_detail::md5_update(ctx,
        reinterpret_cast<const uint8_t*>(b.data()), b.size());
    uint8_t digest[16];
    crypto_detail::md5_final(ctx, digest);
    std::ostringstream ss;
    for (int i = 0; i < 16; ++i)
        ss << std::hex << std::setfill('0') << std::setw(2) << (int)digest[i];

    EXPECT_EQ(ss.str(), expected);
}

// ---- Base64 ----

TEST(Base64, EncodeEmpty) {
    EXPECT_EQ(base64_encode(nullptr, 0), "");
}

TEST(Base64, EncodeSingleByte) {
    uint8_t d[] = {0x00};
    EXPECT_EQ(base64_encode(d, 1), "AA==");
}

TEST(Base64, EncodeMan) {
    // "Man" -> "TWFu"
    const std::string s = "Man";
    EXPECT_EQ(base64_encode(reinterpret_cast<const uint8_t*>(s.data()), s.size()), "TWFu");
}

TEST(Base64, EncodeMa) {
    const std::string s = "Ma";
    EXPECT_EQ(base64_encode(reinterpret_cast<const uint8_t*>(s.data()), s.size()), "TWE=");
}

TEST(Base64, EncodeM) {
    const std::string s = "M";
    EXPECT_EQ(base64_encode(reinterpret_cast<const uint8_t*>(s.data()), s.size()), "TQ==");
}

TEST(Base64, RoundTrip) {
    std::vector<uint8_t> original;
    for (int i = 0; i < 256; ++i) original.push_back(static_cast<uint8_t>(i));

    std::string encoded = base64_encode(original.data(), original.size());
    auto decoded = base64_decode(encoded);

    ASSERT_EQ(decoded.size(), original.size());
    EXPECT_EQ(decoded, original);
}

TEST(Base64, DecodeWithWhitespace) {
    // base64_decode should skip whitespace
    std::string b64 = "TQ\r\n==";
    auto decoded = base64_decode(b64);
    ASSERT_EQ(decoded.size(), 1u);
    EXPECT_EQ(decoded[0], 'M');
}

TEST(Base64, WrappedEncoding) {
    std::vector<uint8_t> data(200, 0xAB);
    std::string wrapped = base64_encode_wrapped(data.data(), data.size());
    // Every line except possibly last should be 76 chars + \r\n
    auto pos = wrapped.find("\r\n");
    ASSERT_NE(pos, std::string::npos);
    EXPECT_EQ(pos, 76u);

    // Decode stripped version should roundtrip
    std::string stripped = wrapped;
    stripped.erase(
        std::remove_if(stripped.begin(), stripped.end(),
                       [](char c){ return c == '\r' || c == '\n'; }),
        stripped.end());
    auto decoded = base64_decode(stripped);
    EXPECT_EQ(decoded, data);
}
