#include "cripto.hpp"

#include <cstring>
#include "leitor.hpp"

namespace martini {
namespace {

struct Tabelas {
    std::uint8_t s[256];
    std::uint32_t t[4][256];
    Tabelas() {
        std::uint8_t p = 1, q = 1;
        do {  // p percorre o corpo; q é o inverso de p
            p = std::uint8_t(p ^ (p << 1) ^ (p & 0x80 ? 0x1B : 0));
            q ^= q << 1; q ^= q << 2; q ^= q << 4;
            if(q & 0x80) q ^= 0x09;
            const std::uint8_t x = std::uint8_t(q ^ Rot8(q, 1) ^ Rot8(q, 2) ^ Rot8(q, 3) ^ Rot8(q, 4) ^ 0x63);
            s[p] = x;
        } while(p != 1);
        s[0] = 0x63;
        for(int i = 0; i < 256; ++i) {
            const std::uint32_t x = s[i], x2 = (x << 1 ^ (x & 0x80 ? 0x11B : 0)) & 0xFF;
            const std::uint32_t v = x2 << 24 | x << 16 | x << 8 | (x2 ^ x);
            for(int k = 0; k < 4; ++k) t[k][i] = k ? (v >> (8 * k) | v << (32 - 8 * k)) : v;
        }
    }
    static std::uint8_t Rot8(std::uint8_t v, int n) { return std::uint8_t(v << n | v >> (8 - n)); }
};
const Tabelas T;

inline std::uint32_t Rol(std::uint32_t v, int n) { return v << n | v >> (32 - n); }
inline std::uint32_t Ror(std::uint32_t v, int n) { return v >> n | v << (32 - n); }
inline void Gravar(std::uint32_t v, std::uint8_t *p) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
inline std::uint32_t Sub(std::uint32_t v) {
    return std::uint32_t(T.s[v >> 24]) << 24 | T.s[v >> 16 & 255] << 16 | T.s[v >> 8 & 255] << 8 | T.s[v & 255];
}

}

Aes128::Aes128(const std::uint8_t chave[16]) {
    std::uint32_t rc = 1;
    for(int i = 0; i < 4; ++i) rk_[i] = Be32(chave + 4 * i);
    for(int i = 4; i < 44; ++i) {
        std::uint32_t v = rk_[i - 1];
        if(i % 4 == 0) { v = Sub(Rol(v, 8)) ^ rc << 24; rc = rc << 1 ^ (rc & 0x80 ? 0x11B : 0); }
        rk_[i] = rk_[i - 4] ^ v;
    }
}

void Aes128::Cifrar(const std::uint8_t e[16], std::uint8_t saida[16]) const {
    std::uint32_t a = Be32(e) ^ rk_[0], b = Be32(e + 4) ^ rk_[1], c = Be32(e + 8) ^ rk_[2], d = Be32(e + 12) ^ rk_[3];
    for(int r = 1; r < 10; ++r) {
        const std::uint32_t *k = rk_ + 4 * r;
#define COL(w, x, y, z, n) (T.t[0][w >> 24] ^ T.t[1][x >> 16 & 255] ^ T.t[2][y >> 8 & 255] ^ T.t[3][z & 255] ^ k[n])
        const std::uint32_t a2 = COL(a, b, c, d, 0), b2 = COL(b, c, d, a, 1), c2 = COL(c, d, a, b, 2), d2 = COL(d, a, b, c, 3);
#undef COL
        a = a2; b = b2; c = c2; d = d2;
    }
#define FIM(w, x, y, z, n) ((std::uint32_t(T.s[w >> 24]) << 24 | T.s[x >> 16 & 255] << 16 | T.s[y >> 8 & 255] << 8 | T.s[z & 255]) ^ rk_[40 + n])
    Gravar(FIM(a, b, c, d, 0), saida); Gravar(FIM(b, c, d, a, 1), saida + 4);
    Gravar(FIM(c, d, a, b, 2), saida + 8); Gravar(FIM(d, a, b, c, 3), saida + 12);
#undef FIM
}

SomaSha1::SomaSha1() : nresto_(0), total_(0) {
    static const std::uint32_t i[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    std::memcpy(h_, i, sizeof h_);
}

void SomaSha1::Bloco(const std::uint8_t *p) {
    std::uint32_t w[80];
    for(int i = 0; i < 16; ++i) w[i] = Be32(p + i * 4);
    for(int i = 16; i < 80; ++i) w[i] = Rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    std::uint32_t a = h_[0], b = h_[1], c = h_[2], d = h_[3], e = h_[4];
    for(int i = 0; i < 80; ++i) {
        std::uint32_t f, k;
        if(i < 20) { f = (b & c) | (~b & d); k = 0x5A827999; }
        else if(i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1; }
        else if(i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
        else { f = b ^ c ^ d; k = 0xCA62C1D6; }
        const std::uint32_t t = Rol(a, 5) + f + e + k + w[i];
        e = d; d = c; c = Rol(b, 30); b = a; a = t;
    }
    h_[0] += a; h_[1] += b; h_[2] += c; h_[3] += d; h_[4] += e;
}

void SomaSha1::Juntar(const void *dados, std::size_t n) {
    const std::uint8_t *p = (const std::uint8_t *)dados;
    total_ += n;
    while(n) {
        if(!nresto_ && n >= 64) { Bloco(p); p += 64; n -= 64; continue; }
        const std::size_t k = n < 64 - nresto_ ? n : 64 - nresto_;
        std::memcpy(resto_ + nresto_, p, k);
        nresto_ += k; p += k; n -= k;
        if(nresto_ == 64) { Bloco(resto_); nresto_ = 0; }
    }
}

void SomaSha1::Fechar(std::uint8_t saida[20]) {
    const std::uint64_t bits = total_ * 8;
    const std::uint8_t um = 0x80, zero = 0;
    Juntar(&um, 1);
    while(nresto_ != 56) Juntar(&zero, 1);
    std::uint8_t t[8];
    Gravar(std::uint32_t(bits >> 32), t);
    Gravar(std::uint32_t(bits), t + 4);
    Juntar(t, 8);
    for(int i = 0; i < 5; ++i) Gravar(h_[i], saida + 4 * i);
}

std::string SomaSha1::Fechar() {
    std::uint8_t s[20];
    Fechar(s);
    std::string r;
    for(std::uint8_t b : s) { r += "0123456789abcdef"[b >> 4]; r += "0123456789abcdef"[b & 15]; }
    return r;
}

void Sha1(const void *dados, std::size_t n, std::uint8_t saida[20]) { SomaSha1 s; s.Juntar(dados, n); s.Fechar(saida); }

namespace {
const std::uint32_t K256[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
}

Sha256::Sha256() : nresto_(0), total_(0) {
    static const std::uint32_t i[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    std::memcpy(h_, i, sizeof h_);
}

void Sha256::Bloco(const std::uint8_t *p) {
    std::uint32_t w[64], v[8];
    for(int i = 0; i < 16; ++i) w[i] = Be32(p + 4 * i);
    for(int i = 16; i < 64; ++i) {
        const std::uint32_t a = w[i - 15], b = w[i - 2];
        w[i] = w[i - 16] + (Ror(a, 7) ^ Ror(a, 18) ^ a >> 3) + w[i - 7] + (Ror(b, 17) ^ Ror(b, 19) ^ b >> 10);
    }
    std::memcpy(v, h_, sizeof v);
    for(int i = 0; i < 64; ++i) {
        const std::uint32_t t1 = v[7] + (Ror(v[4], 6) ^ Ror(v[4], 11) ^ Ror(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K256[i] + w[i];
        const std::uint32_t t2 = (Ror(v[0], 2) ^ Ror(v[0], 13) ^ Ror(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        v[7] = v[6]; v[6] = v[5]; v[5] = v[4]; v[4] = v[3] + t1; v[3] = v[2]; v[2] = v[1]; v[1] = v[0]; v[0] = t1 + t2;
    }
    for(int i = 0; i < 8; ++i) h_[i] += v[i];
}

void Sha256::Juntar(const void *dados, std::size_t n) {
    const std::uint8_t *p = (const std::uint8_t *)dados;
    total_ += n;
    if(nresto_) {
        const std::size_t f = n < 64 - nresto_ ? n : 64 - nresto_;
        std::memcpy(resto_ + nresto_, p, f);
        nresto_ += f; p += f; n -= f;
        if(nresto_ < 64) return;
        Bloco(resto_);
        nresto_ = 0;
    }
    for(; n >= 64; p += 64, n -= 64) Bloco(p);
    std::memcpy(resto_, p, n);
    nresto_ = n;
}

std::string Sha256::Fechar() {
    const std::uint64_t bits = total_ * 8;
    std::uint8_t f[72] = {0x80};
    const std::size_t n = (nresto_ < 56 ? 56 : 120) - nresto_;
    Gravar(std::uint32_t(bits >> 32), f + n);
    Gravar(std::uint32_t(bits), f + n + 4);
    Juntar(f, n + 8);
    static const char hex[] = "0123456789abcdef";
    std::string r;
    for(int i = 0; i < 8; ++i) for(int s = 28; s >= 0; s -= 4) r += hex[h_[i] >> s & 15];
    return r;
}

}
