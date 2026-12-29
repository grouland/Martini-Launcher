#include "zip.hpp"

#include <algorithm>
#include <cstring>
#include <zlib.h>

namespace martini {

bool LerZip(Leitor &a, std::vector<ItemZip> &itens) {
    itens.clear();
    const std::uint64_t t = a.Tamanho();
    if(t < 22) return false;
    // O fim do índice está nos últimos 64 KB, antes de um comentário opcional.
    std::string f(std::size_t(std::min<std::uint64_t>(t, 65557)), '\0');
    if(!a.Ler(t - f.size(), &f[0], f.size())) return false;
    std::size_t p = f.size() - 22;
    while(std::memcmp(&f[p], "PK\5\6", 4)) if(!p--) return false;
    const std::uint32_t n = Le16(&f[p + 10]), tam = Le32(&f[p + 12]), pos = Le32(&f[p + 16]);
    if(!n || tam > (4u << 20) || std::uint64_t(pos) + tam > t) return false;
    std::string d(tam, '\0');
    if(!a.Ler(pos, &d[0], tam)) return false;
    std::size_t q = 0;
    for(std::uint32_t i = 0; i < n; ++i) {
        if(q + 46 > d.size() || std::memcmp(&d[q], "PK\1\2", 4)) return false;
        const std::size_t ln = Le16(&d[q + 28]), le = Le16(&d[q + 30]), lc = Le16(&d[q + 32]);
        if(q + 46 + ln + le + lc > d.size()) return false;
        ItemZip x;
        x.nome = d.substr(q + 46, ln);
        x.metodo = Le16(&d[q + 10]);
        x.crc = Le32(&d[q + 16]);
        x.comprimido = Le32(&d[q + 20]);
        x.tamanho = Le32(&d[q + 24]);
        x.pos = Le32(&d[q + 42]);
        const bool cifrado = Le16(&d[q + 8]) & 1;
        if(!x.nome.empty() && x.nome[x.nome.size() - 1] != '/' && !cifrado && (x.metodo == 0 || x.metodo == 8)) itens.push_back(x);
        q += 46 + ln + le + lc;
    }
    return !itens.empty();
}

bool ExtrairDoZip(Leitor &a, const ItemZip &i, const std::function<bool(const void *, std::size_t)> &gravar) {
    std::uint8_t c[30];
    if(!a.Ler(i.pos, c, 30) || std::memcmp(c, "PK\3\4", 4)) return false;
    std::uint64_t pos = i.pos + 30 + Le16(c + 26) + Le16(c + 28), falta = i.comprimido, feito = 0;
    if(pos + falta > a.Tamanho()) return false;
    const std::size_t kEntrada = 64 * 1024, kSaida = 256 * 1024;
    std::string e(kEntrada, '\0'), s(kSaida, '\0');
    std::uint32_t crc = std::uint32_t(crc32(0, 0, 0));
    const auto sair = [&](std::size_t n) {
        feito += n;
        crc = std::uint32_t(crc32(crc, (const Bytef *)&s[0], uInt(n)));
        return feito <= i.tamanho && (n == 0 || gravar(&s[0], n));
    };
    if(i.metodo == 0) {
        while(falta) {
            const std::size_t n = std::size_t(std::min<std::uint64_t>(falta, kSaida));
            if(!a.Ler(pos, &s[0], n) || !sair(n)) return false;
            pos += n; falta -= n;
        }
        return feito == i.tamanho && crc == i.crc;
    }
    z_stream z;
    std::memset(&z, 0, sizeof z);
    if(inflateInit2(&z, -15) != Z_OK) return false;
    int r = Z_OK;
    bool ok = true;
    while(ok && r != Z_STREAM_END) {
        if(!z.avail_in) {
            const std::size_t n = std::size_t(std::min<std::uint64_t>(falta, kEntrada));
            if(!n || !a.Ler(pos, &e[0], n)) { ok = false; break; }
            pos += n; falta -= n;
            z.next_in = (Bytef *)&e[0];
            z.avail_in = uInt(n);
        }
        z.next_out = (Bytef *)&s[0];
        z.avail_out = uInt(kSaida);
        r = inflate(&z, Z_NO_FLUSH);
        ok = (r == Z_OK || r == Z_STREAM_END) && sair(kSaida - z.avail_out);
    }
    inflateEnd(&z);
    return ok && feito == i.tamanho && crc == i.crc;
}

}
