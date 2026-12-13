#include "Integrity.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {

const std::array<uint64_t, 80> K = {
    0x428a2f98d728ae22ULL, 0x7137449123ef65cdULL, 0xb5c0fbcfec4d3b2fULL, 0xe9b5dba58189dbbcULL,
    0x3956c25bf348b538ULL, 0x59f111f1b605d019ULL, 0x923f82a4af194f9bULL, 0xab1c5ed5da6d8118ULL,
    0xd807aa98a3030242ULL, 0x12835b0145706fbeULL, 0x243185be4ee4b28cULL, 0x550c7dc3d5ffb4e2ULL,
    0x72be5d74f27b896fULL, 0x80deb1fe3b1696b1ULL, 0x9bdc06a725c71235ULL, 0xc19bf174cf692694ULL,
    0xe49b69c19ef14ad2ULL, 0xefbe4786384f25e3ULL, 0x0fc19dc68b8cd5b5ULL, 0x240ca1cc77ac9c65ULL,
    0x2de92c6f592b0275ULL, 0x4a7484aa6ea6e483ULL, 0x5cb0a9dcbd41fbd4ULL, 0x76f988da831153b5ULL,
    0x983e5152ee66dfabULL, 0xa831c66d2db43210ULL, 0xb00327c898fb213fULL, 0xbf597fc7beef0ee4ULL,
    0xc6e00bf33da88fc2ULL, 0xd5a79147930aa725ULL, 0x06ca6351e003826fULL, 0x142929670a0e6e70ULL,
    0x27b70a8546d22ffcULL, 0x2e1b21385c26c926ULL, 0x4d2c6dfc5ac42aedULL, 0x53380d139d95b3dfULL,
    0x650a73548baf63deULL, 0x766a0abb3c77b2a8ULL, 0x81c2c92e47edaee6ULL, 0x92722c851482353bULL,
    0xa2bfe8a14cf10364ULL, 0xa81a664bbc423001ULL, 0xc24b8b70d0f89791ULL, 0xc76c51a30654be30ULL,
    0xd192e819d6ef5218ULL, 0xd69906245565a910ULL, 0xf40e35855771202aULL, 0x106aa07032bbd1b8ULL,
    0x19a4c116b8d2d0c8ULL, 0x1e376c085141ab53ULL, 0x2748774cdf8eeb99ULL, 0x34b0bcb5e19b48a8ULL,
    0x391c0cb3c5c95a63ULL, 0x4ed8aa4ae3418acbULL, 0x5b9cca4f7763e373ULL, 0x682e6ff3d6b2b8a3ULL,
    0x748f82ee5defb2fcULL, 0x78a5636f43172f60ULL, 0x84c87814a1f0ab72ULL, 0x8cc702081a6439ecULL,
    0x90befffa23631e28ULL, 0xa4506cebde82bde9ULL, 0xbef9a3f7b2c67915ULL, 0xc67178f2e372532bULL,
    0xca273eceea26619cULL, 0xd186b8c721c0c207ULL, 0xeada7dd6cde0eb1eULL, 0xf57d4f7fee6ed178ULL,
    0x06f067aa72176fbaULL, 0x0a637dc5a2c898a6ULL, 0x113f9804bef90daeULL, 0x1b710b35131c471bULL,
    0x28db77f523047d84ULL, 0x32caab7b40c72493ULL, 0x3c9ebe0a15c9bebcULL, 0x431d67c49c100d4cULL,
    0x4cc5d4becb3e42b6ULL, 0x597f299cfc657e2aULL, 0x5fcb6fab3ad6faecULL, 0x6c44198c4a475817ULL};

uint64_t rotr(uint64_t x, int n) { return (x >> n) | (x << (64 - n)); }

// Feed data in any number of pieces with update(), then call finish().
class Sha512 {
public:
    Sha512() : h_{0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL,
                  0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
                  0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL,
                  0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL} {}

    void update(const unsigned char* data, size_t size) {
        totalBytes_ += size;
        while (size > 0) {
            size_t take = std::min(size, block_.size() - used_);
            std::memcpy(block_.data() + used_, data, take);
            used_ += take;
            data += take;
            size -= take;
            if (used_ == block_.size()) {
                processBlock(block_.data());
                used_ = 0;
            }
        }
    }

    std::array<unsigned char, 64> finish() {
        // Padding: a 1 bit, zeros, then the length in bits (128-bit number).
        unsigned __int128 bits = static_cast<unsigned __int128>(totalBytes_) * 8;
        unsigned char pad = 0x80;
        update(&pad, 1);
        unsigned char zero = 0;
        while (used_ != 112) update(&zero, 1);
        unsigned char length[16];
        for (int i = 0; i < 16; ++i) {
            length[i] = static_cast<unsigned char>(bits >> (8 * (15 - i)));
        }
        update(length, 16);

        std::array<unsigned char, 64> out{};
        for (int i = 0; i < 8; ++i) {
            for (int j = 0; j < 8; ++j) {
                out[i * 8 + j] = static_cast<unsigned char>(h_[i] >> (8 * (7 - j)));
            }
        }
        return out;
    }

private:
    void processBlock(const unsigned char* p) {
        uint64_t w[80];
        for (int i = 0; i < 16; ++i) {
            w[i] = 0;
            for (int j = 0; j < 8; ++j) w[i] = (w[i] << 8) | p[i * 8 + j];
        }
        for (int i = 16; i < 80; ++i) {
            uint64_t s0 = rotr(w[i - 15], 1) ^ rotr(w[i - 15], 8) ^ (w[i - 15] >> 7);
            uint64_t s1 = rotr(w[i - 2], 19) ^ rotr(w[i - 2], 61) ^ (w[i - 2] >> 6);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint64_t a = h_[0], b = h_[1], c = h_[2], d = h_[3];
        uint64_t e = h_[4], f = h_[5], g = h_[6], h = h_[7];
        for (int i = 0; i < 80; ++i) {
            uint64_t S1 = rotr(e, 14) ^ rotr(e, 18) ^ rotr(e, 41);
            uint64_t ch = (e & f) ^ (~e & g);
            uint64_t t1 = h + S1 + ch + K[i] + w[i];
            uint64_t S0 = rotr(a, 28) ^ rotr(a, 34) ^ rotr(a, 39);
            uint64_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint64_t t2 = S0 + maj;
            h = g; g = f; f = e; e = d + t1;
            d = c; c = b; b = a; a = t1 + t2;
        }
        h_[0] += a; h_[1] += b; h_[2] += c; h_[3] += d;
        h_[4] += e; h_[5] += f; h_[6] += g; h_[7] += h;
    }

    uint64_t h_[8];
    std::array<unsigned char, 128> block_{};
    size_t used_ = 0;
    uint64_t totalBytes_ = 0;
};

std::string toBase64(const std::array<unsigned char, 64>& bytes) {
    static const char* table =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    size_t i = 0;
    for (; i + 2 < bytes.size(); i += 3) {
        uint32_t v = (bytes[i] << 16) | (bytes[i + 1] << 8) | bytes[i + 2];
        out += table[(v >> 18) & 63];
        out += table[(v >> 12) & 63];
        out += table[(v >> 6) & 63];
        out += table[v & 63];
    }
    // 64 bytes = 21 groups of 3 + 1 leftover byte -> two chars and "==".
    uint32_t v = bytes[i] << 16;
    out += table[(v >> 18) & 63];
    out += table[(v >> 12) & 63];
    out += "==";
    return out;
}

} // namespace

std::string sha512Base64OfText(const std::string& text) {
    Sha512 hash;
    hash.update(reinterpret_cast<const unsigned char*>(text.data()), text.size());
    return toBase64(hash.finish());
}

std::string sha512Base64OfFile(const std::string& filePath) {
    std::ifstream file(filePath, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Could not open file to check it: " + filePath);
    }
    Sha512 hash;
    std::vector<unsigned char> buffer(64 * 1024);
    while (file) {
        file.read(reinterpret_cast<char*>(buffer.data()), buffer.size());
        std::streamsize got = file.gcount();
        if (got > 0) hash.update(buffer.data(), static_cast<size_t>(got));
    }
    if (file.bad()) {
        throw std::runtime_error("Could not read file to check it: " + filePath);
    }
    return toBase64(hash.finish());
}

void verifyIntegrity(const std::string& filePath, const std::string& integrity) {
    // The value can hold several space-separated entries: "algo-base64".
    // We only trust sha512; any sha512 entry that matches is enough.
    std::istringstream entries(integrity);
    std::string entry;
    bool sawSha512 = false;
    std::string actual;

    while (entries >> entry) {
        const std::string prefix = "sha512-";
        if (entry.compare(0, prefix.size(), prefix) != 0) continue;

        sawSha512 = true;
        std::string expected = entry.substr(prefix.size());
        // Entries may end with options like "?foo"; ignore them.
        expected = expected.substr(0, expected.find('?'));

        if (actual.empty()) actual = sha512Base64OfFile(filePath);
        if (actual == expected) return;
    }

    if (!sawSha512) {
        throw std::runtime_error(
            "The registry gave an integrity value with no sha512 hash.");
    }
    throw std::runtime_error(
        "Integrity check failed: the downloaded file does not match the "
        "registry's checksum.");
}