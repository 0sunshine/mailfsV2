#pragma once
// Portable MD5 and Base64 — no external dependencies
#include <string>
#include <vector>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <sstream>

// ── MD5 ──────────────────────────────────────────────────────────────────────
// Public-domain MD5 implementation (based on RSA Data Security reference code)

namespace crypto_detail {

struct MD5Context {
    uint32_t state[4];
    uint32_t count[2];
    uint8_t  buf[64];
};

inline uint32_t F(uint32_t x, uint32_t y, uint32_t z) { return (x & y) | (~x & z); }
inline uint32_t G(uint32_t x, uint32_t y, uint32_t z) { return (x & z) | (y & ~z); }
inline uint32_t H(uint32_t x, uint32_t y, uint32_t z) { return x ^ y ^ z; }
inline uint32_t I(uint32_t x, uint32_t y, uint32_t z) { return y ^ (x | ~z); }
inline uint32_t ROL(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }

static const uint32_t T[64] = {
    0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,
    0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,
    0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,
    0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
    0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,
    0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
    0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,
    0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391
};

inline void md5_transform(uint32_t state[4], const uint8_t block[64]) {
    uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
    uint32_t x[16];
    for (int i = 0; i < 16; ++i) {
        x[i] = (uint32_t)block[i*4]       | ((uint32_t)block[i*4+1] << 8) |
                ((uint32_t)block[i*4+2] << 16) | ((uint32_t)block[i*4+3] << 24);
    }
#define STEP(fn,a,b,c,d,k,s,i) a = b + ROL(a + fn(b,c,d) + x[k] + T[i-1], s)
    // Round 1
    STEP(F,a,b,c,d, 0, 7, 1); STEP(F,d,a,b,c, 1,12, 2); STEP(F,c,d,a,b, 2,17, 3); STEP(F,b,c,d,a, 3,22, 4);
    STEP(F,a,b,c,d, 4, 7, 5); STEP(F,d,a,b,c, 5,12, 6); STEP(F,c,d,a,b, 6,17, 7); STEP(F,b,c,d,a, 7,22, 8);
    STEP(F,a,b,c,d, 8, 7, 9); STEP(F,d,a,b,c, 9,12,10); STEP(F,c,d,a,b,10,17,11); STEP(F,b,c,d,a,11,22,12);
    STEP(F,a,b,c,d,12, 7,13); STEP(F,d,a,b,c,13,12,14); STEP(F,c,d,a,b,14,17,15); STEP(F,b,c,d,a,15,22,16);
    // Round 2
    STEP(G,a,b,c,d, 1, 5,17); STEP(G,d,a,b,c, 6, 9,18); STEP(G,c,d,a,b,11,14,19); STEP(G,b,c,d,a, 0,20,20);
    STEP(G,a,b,c,d, 5, 5,21); STEP(G,d,a,b,c,10, 9,22); STEP(G,c,d,a,b,15,14,23); STEP(G,b,c,d,a, 4,20,24);
    STEP(G,a,b,c,d, 9, 5,25); STEP(G,d,a,b,c,14, 9,26); STEP(G,c,d,a,b, 3,14,27); STEP(G,b,c,d,a, 8,20,28);
    STEP(G,a,b,c,d,13, 5,29); STEP(G,d,a,b,c, 2, 9,30); STEP(G,c,d,a,b, 7,14,31); STEP(G,b,c,d,a,12,20,32);
    // Round 3
    STEP(H,a,b,c,d, 5, 4,33); STEP(H,d,a,b,c, 8,11,34); STEP(H,c,d,a,b,11,16,35); STEP(H,b,c,d,a,14,23,36);
    STEP(H,a,b,c,d, 1, 4,37); STEP(H,d,a,b,c, 4,11,38); STEP(H,c,d,a,b, 7,16,39); STEP(H,b,c,d,a,10,23,40);
    STEP(H,a,b,c,d,13, 4,41); STEP(H,d,a,b,c, 0,11,42); STEP(H,c,d,a,b, 3,16,43); STEP(H,b,c,d,a, 6,23,44);
    STEP(H,a,b,c,d, 9, 4,45); STEP(H,d,a,b,c,12,11,46); STEP(H,c,d,a,b,15,16,47); STEP(H,b,c,d,a, 2,23,48);
    // Round 4
    STEP(I,a,b,c,d, 0, 6,49); STEP(I,d,a,b,c, 7,10,50); STEP(I,c,d,a,b,14,15,51); STEP(I,b,c,d,a, 5,21,52);
    STEP(I,a,b,c,d,12, 6,53); STEP(I,d,a,b,c, 3,10,54); STEP(I,c,d,a,b,10,15,55); STEP(I,b,c,d,a, 1,21,56);
    STEP(I,a,b,c,d, 8, 6,57); STEP(I,d,a,b,c,15,10,58); STEP(I,c,d,a,b, 6,15,59); STEP(I,b,c,d,a,13,21,60);
    STEP(I,a,b,c,d, 4, 6,61); STEP(I,d,a,b,c,11,10,62); STEP(I,c,d,a,b, 2,15,63); STEP(I,b,c,d,a, 9,21,64);
#undef STEP
    state[0] += a; state[1] += b; state[2] += c; state[3] += d;
}

inline void md5_init(MD5Context& ctx) {
    ctx.state[0] = 0x67452301; ctx.state[1] = 0xefcdab89;
    ctx.state[2] = 0x98badcfe; ctx.state[3] = 0x10325476;
    ctx.count[0] = ctx.count[1] = 0;
}

inline void md5_update(MD5Context& ctx, const uint8_t* data, size_t len) {
    size_t idx = (ctx.count[0] >> 3) & 0x3f;
    ctx.count[0] += (uint32_t)(len << 3);
    if (ctx.count[0] < (uint32_t)(len << 3)) ++ctx.count[1];
    ctx.count[1] += (uint32_t)(len >> 29);
    size_t part = 64 - idx;
    size_t i = 0;
    if (len >= part) {
        std::memcpy(ctx.buf + idx, data, part);
        md5_transform(ctx.state, ctx.buf);
        for (i = part; i + 63 < len; i += 64)
            md5_transform(ctx.state, data + i);
        idx = 0;
    }
    std::memcpy(ctx.buf + idx, data + i, len - i);
}

inline void md5_final(MD5Context& ctx, uint8_t digest[16]) {
    static const uint8_t padding[64] = {0x80};
    uint8_t bits[8];
    for (int i = 0; i < 4; ++i) {
        bits[i]   = (uint8_t)(ctx.count[0] >> (i*8));
        bits[i+4] = (uint8_t)(ctx.count[1] >> (i*8));
    }
    size_t idx = (ctx.count[0] >> 3) & 0x3f;
    size_t pad = (idx < 56) ? (56 - idx) : (120 - idx);
    md5_update(ctx, padding, pad);
    md5_update(ctx, bits, 8);
    for (int i = 0; i < 4; ++i) {
        digest[i*4]   = (uint8_t)(ctx.state[i]);
        digest[i*4+1] = (uint8_t)(ctx.state[i] >> 8);
        digest[i*4+2] = (uint8_t)(ctx.state[i] >> 16);
        digest[i*4+3] = (uint8_t)(ctx.state[i] >> 24);
    }
}

} // namespace crypto_detail

// ── Public API ────────────────────────────────────────────────────────────────

inline std::string md5_hex(const uint8_t* data, size_t len) {
    crypto_detail::MD5Context ctx;
    crypto_detail::md5_init(ctx);
    crypto_detail::md5_update(ctx, data, len);
    uint8_t digest[16];
    crypto_detail::md5_final(ctx, digest);
    std::ostringstream ss;
    for (int i = 0; i < 16; ++i)
        ss << std::hex << std::setfill('0') << std::setw(2) << (int)digest[i];
    return ss.str();
}

// ── Base64 ────────────────────────────────────────────────────────────────────

static const char B64_TABLE[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

inline std::string base64_encode(const uint8_t* data, size_t len) {
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (size_t i = 0; i < len; i += 3) {
        uint32_t b = (uint32_t)data[i] << 16;
        if (i + 1 < len) b |= (uint32_t)data[i+1] << 8;
        if (i + 2 < len) b |= (uint32_t)data[i+2];
        out += B64_TABLE[(b >> 18) & 0x3f];
        out += B64_TABLE[(b >> 12) & 0x3f];
        out += (i + 1 < len) ? B64_TABLE[(b >> 6) & 0x3f] : '=';
        out += (i + 2 < len) ? B64_TABLE[b & 0x3f] : '=';
    }
    return out;
}

// Wrap at 76 chars (MIME requirement)
inline std::string base64_encode_wrapped(const uint8_t* data, size_t len) {
    std::string b64 = base64_encode(data, len);
    std::string out;
    for (size_t i = 0; i < b64.size(); i += 76) {
        out += b64.substr(i, 76);
        out += "\r\n";
    }
    return out;
}

// ── XOR obfuscation ───────────────────────────────────────────────────────────
// Lightweight reversible obfuscation for metadata fields (filename, local_path).
// NOT cryptographically secure — intended to avoid plaintext filenames in emails.

static const uint8_t OBFS_KEY[] = {
    0x4d,0x61,0x69,0x6c,0x46,0x53,0x58,0x4f,
    0x52,0x4b,0x65,0x79,0x31,0x32,0x33,0x34   // "MailFSXORKey1234"
};

inline std::string xor_encrypt(const std::string& text) {
    if (text.empty()) return text;
    static const char HEX[] = "0123456789abcdef";
    std::string out;
    out.reserve(text.size() * 2);
    for (size_t i = 0; i < text.size(); ++i) {
        uint8_t b = static_cast<uint8_t>(text[i]) ^ OBFS_KEY[i % sizeof(OBFS_KEY)];
        out += HEX[b >> 4];
        out += HEX[b & 0xf];
    }
    return out;
}

inline std::string xor_decrypt(const std::string& hex) {
    if (hex.empty()) return hex;
    // If the input is not a pure hex string it was encrypted with a different key;
    // return the raw value so the caller can still display something.
    for (char c : hex) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
            return hex;
    }
    auto nibble = [](char c) -> uint8_t {
        if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - '0');
        if (c >= 'a' && c <= 'f') return static_cast<uint8_t>(c - 'a' + 10);
        return static_cast<uint8_t>(c - 'A' + 10);
    };
    std::string out;
    out.reserve(hex.size() / 2);
    for (size_t i = 0; i + 1 < hex.size(); i += 2) {
        uint8_t b = static_cast<uint8_t>((nibble(hex[i]) << 4) | nibble(hex[i + 1]));
        b ^= OBFS_KEY[(i / 2) % sizeof(OBFS_KEY)];
        out += static_cast<char>(b);
    }
    // Validate UTF-8; if invalid, return original hex (encrypted with a different key)
    for (size_t i = 0; i < out.size(); ) {
        unsigned char c = static_cast<unsigned char>(out[i]);
        int extra = 0;
        if      (c < 0x80) { ++i; continue; }
        else if (c < 0xC2) return hex;
        else if (c < 0xE0) extra = 1;
        else if (c < 0xF0) extra = 2;
        else if (c < 0xF8) extra = 3;
        else return hex;
        if (i + extra >= out.size()) return hex;
        for (int j = 1; j <= extra; ++j) {
            if ((static_cast<unsigned char>(out[i + j]) & 0xC0) != 0x80) return hex;
        }
        i += 1 + extra;
    }
    return out;
}

// Returns true when the last path segment of a folder starts with '.'
// e.g. "OtherFiles/.private" → true,  "OtherFiles/videos" → false
inline bool is_encrypted_folder(const std::string& folder) {
    auto pos = folder.rfind('/');
    const std::string& last = (pos == std::string::npos) ? folder : folder.substr(pos + 1);
    return !last.empty() && last[0] == '.';
}

inline std::vector<uint8_t> base64_decode(const std::string& in) {
    static const int8_t DECODE[256] = {
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,
        52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-2,-1,-1,
        -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,
        15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
        -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,
        41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1
    };
    std::vector<uint8_t> out;
    out.reserve(in.size() * 3 / 4);
    uint32_t buf = 0; int bits = 0;
    for (unsigned char c : in) {
        int8_t v = DECODE[c];
        if (v < 0) { if (v == -2) break; continue; } // '=' or whitespace
        buf = (buf << 6) | v; bits += 6;
        if (bits >= 8) { bits -= 8; out.push_back((uint8_t)(buf >> bits)); }
    }
    return out;
}
