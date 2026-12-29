#include "formatos.hpp"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "texto.hpp"

namespace martini {

bool LerSfo(const void *dados, std::size_t n, Sfo &saida) {
    const std::uint8_t *d = (const std::uint8_t *)dados;
    if(n < 20 || std::memcmp(d, "\0PSF", 4) != 0) return false;
    const std::uint32_t chaves = Le32(d + 8), valores = Le32(d + 12), qtd = Le32(d + 16);
    if(qtd > 256 || 20 + std::uint64_t(qtd) * 16 > n) return false;
    for(std::uint32_t i = 0; i < qtd; ++i) {
        const std::uint8_t *e = d + 20 + i * 16;
        const std::uint64_t k = std::uint64_t(chaves) + Le16(e), v = std::uint64_t(valores) + Le32(e + 12);
        const std::uint32_t tam = Le32(e + 4);
        if(k >= n || v > n || tam > n - v) return false;
        const char *nome = (const char *)d + k;
        const std::string chave(nome, strnlen(nome, n - k));
        if(Le16(e + 2) == 0x0404) {
            if(tam < 4) return false;
            char t[16];
            snprintf(t, sizeof t, "%u", (unsigned)Le32(d + v));
            saida[chave] = t;
        } else saida[chave] = std::string((const char *)d + v, strnlen((const char *)d + v, tam));
    }
    return true;
}

namespace {
const std::uint32_t kSetor = 2048;

// Chama |f(nome, pasta, pos, tamanho)| para cada item; f devolve false para parar.
template<class F> bool PercorrerPasta(Leitor &iso, std::uint64_t pos, std::uint32_t tam, F f) {
    std::uint8_t s[kSetor];
    if(tam > 1024 * 1024) return false;  // diretório desse tamanho é imagem corrompida
    for(std::uint32_t o = 0; o < tam; o += kSetor) {
        if(!iso.Ler(pos + o, s, kSetor)) return false;
        for(std::uint32_t i = 0; i + 34 <= kSetor && s[i] >= 34 && i + s[i] <= kSetor; i += s[i]) {
            const std::uint8_t *r = s + i;
            if(33u + r[32] > r[0]) return false;
            std::string nome((const char *)r + 33, r[32]);
            nome = nome.substr(0, nome.find(';'));
            if(!nome.empty() && nome[nome.size() - 1] == '.') nome.erase(nome.size() - 1);
            if(!f(nome, (r[25] & 2) != 0, std::uint64_t(Le32(r + 2)) * kSetor, Le32(r + 10))) return true;
        }
    }
    return true;
}

bool AcharItem(Leitor &iso, const std::string &caminho, bool querPasta, ArquivoIso &saida) {
    std::uint8_t s[kSetor];
    if(!iso.Ler(16 * kSetor, s, kSetor) || std::memcmp(s + 1, "CD001", 5) != 0) return false;
    std::uint64_t pos = std::uint64_t(Le32(s + 156 + 2)) * kSetor;
    std::uint32_t tam = Le32(s + 156 + 10);
    std::size_t de = 0;
    while(de < caminho.size()) {
        std::size_t ate = caminho.find('/', de);
        if(ate == std::string::npos) ate = caminho.size();
        const std::string parte = Minusculas(caminho.substr(de, ate - de));
        const bool pasta = ate != caminho.size() || querPasta;
        bool achou = false;
        std::uint64_t p2 = 0;
        std::uint32_t t2 = 0;
        if(!PercorrerPasta(iso, pos, tam, [&](const std::string &n, bool ehPasta, std::uint64_t p, std::uint32_t t) {
            if(ehPasta != pasta || Minusculas(n) != parte) return true;
            achou = true; p2 = p; t2 = t;
            return false;
        }) || !achou) return false;
        pos = p2; tam = t2;
        de = ate + 1;
    }
    saida.pos = pos;
    saida.tamanho = tam;
    return true;
}
}

bool AcharNaIso(Leitor &iso, const std::string &caminho, ArquivoIso &saida) { return AcharItem(iso, caminho, false, saida); }

bool ListarNaIso(Leitor &iso, const std::string &pasta, std::vector<std::string> &nomes) {
    ArquivoIso d;
    nomes.clear();
    return AcharItem(iso, pasta, true, d) && PercorrerPasta(iso, d.pos, std::uint32_t(d.tamanho), [&](const std::string &n, bool, std::uint64_t, std::uint32_t) {
        if(n.size() > 1) nomes.push_back(n);  // "\0" e "\1" são a própria pasta e a de cima
        return nomes.size() < 1000;
    });
}

bool SetoresCrus::Ler(std::uint64_t pos, void *d, std::size_t n) {
    while(n) {
        const std::size_t dentro = std::size_t(pos % 2048), k = n < 2048 - dentro ? n : 2048 - dentro;
        if(!a_.Ler(pos / 2048 * 2352 + 24 + dentro, d, k)) return false;
        d = (char *)d + k;
        pos += k;
        n -= k;
    }
    return true;
}

bool LerCue(const std::string &texto, std::string &bin, std::vector<Faixa> &faixas) {
    bin.clear();
    faixas.clear();
    bool audio = false, temFaixa = false;
    int arquivos = 0;
    std::uint32_t pregap = 0;
    for(std::size_t i = 0; i < texto.size();) {
        std::size_t f = texto.find_first_of("\r\n", i);
        if(f == std::string::npos) f = texto.size();
        const std::string l = Aparar(texto.substr(i, f - i)), m = Minusculas(l);
        i = f + 1;
        unsigned a, b, c;
        if(ComecaCom(m, "file ")) {
            ++arquivos;
            const auto q = l.find('"'), q2 = l.rfind('"');
            if(bin.empty()) bin = NomeSeguro(q2 > q && q != std::string::npos ? l.substr(q + 1, q2 - q - 1) : l.substr(5, l.rfind(' ') - 5));
        } else if(ComecaCom(m, "track ")) {
            audio = m.find("audio") != std::string::npos;
            temFaixa = true;
        } else if(std::sscanf(m.c_str(), "pregap %u:%u:%u", &a, &b, &c) == 3) {
            pregap += (a * 60 + b) * 75 + c;
        } else if(temFaixa && std::sscanf(m.c_str(), "index 01 %u:%u:%u", &a, &b, &c) == 3) {
            Faixa x = {(a * 60 + b) * 75 + c + pregap, audio};
            if(faixas.size() < 98) faixas.push_back(x);
            temFaixa = false;
        }
    }
    if(faixas.empty()) { Faixa x = {0, false}; faixas.push_back(x); }
    return arquivos <= 1;
}

std::string CartaoDePs1() {
    std::string c(131072, '\0');
    const auto somar = [&c](int quadro) {
        char x = 0;
        for(int i = 0; i < 127; ++i) x ^= c[quadro * 128 + i];
        c[quadro * 128 + 127] = x;
    };
    c[0] = 'M'; c[1] = 'C';
    somar(0);
    for(int q = 1; q < 16; ++q) { c[q * 128] = char(0xA0); c[q * 128 + 8] = c[q * 128 + 9] = char(0xFF); somar(q); }  // blocos livres
    for(int q = 16; q < 36; ++q) { for(int i = 0; i < 4; ++i) c[q * 128 + i] = char(0xFF); c[q * 128 + 8] = c[q * 128 + 9] = char(0xFF); somar(q); }  // sem setor trocado
    for(int i = 0; i < 128; ++i) c[63 * 128 + i] = c[i];
    return c;
}

bool FicaAFicha(const Sfo &velha, const Sfo &nova) {
    const auto v = [](const Sfo &s, const char *k) { const Sfo::const_iterator i = s.find(k); return i == s.end() ? std::string() : i->second; };
    const std::string a = v(velha, "CATEGORY"), b = v(nova, "CATEGORY");
    if(a.empty() || b != "GD") return false;
    return a != "GD" || v(nova, "APP_VER") < v(velha, "APP_VER");  // "01.02": sempre com os zeros
}

int LicencaDoPrograma(const std::string &d, std::string &conteudo) {
    const auto n = [&d](std::size_t p, int bytes) { std::uint64_t v = 0; for(int i = 0; i < bytes; ++i) v = v << 8 | std::uint8_t(d[p + i]); return v; };
    conteudo.clear();
    if(d.size() < 0x68 || d.compare(0, 4, std::string("SCE\0", 4))) return 0;
    const std::uint64_t inicio = n(0x58, 8), tam = n(0x60, 8);
    if(inicio > d.size() || tam > 0x10000) return 0;
    for(std::uint64_t p = inicio; p + 0x50 <= d.size() && p < inicio + tam;) {
        const std::uint64_t t = n(p, 4), k = n(p + 4, 4);
        if(t == 3 && !d.compare(p + 0x10, 4, std::string("NPD\0", 4))) {
            conteudo = d.substr(p + 0x20, 0x30).c_str();
            const std::uint64_t l = n(p + 0x18, 4);
            return l <= 3 ? int(l) : 0;
        }
        if(k < 0x10) break;
        p += k;
    }
    return 0;
}

bool CodigoDeJogo(const std::string &id) {
    if(id.size() != 9) return false;
    const std::string p = id.substr(0, 2);
    if(p != "BL" && p != "BC" && p != "NP" && p != "MR") return false;
    if(!std::isupper((unsigned char)id[2]) || !std::isupper((unsigned char)id[3])) return false;
    for(int i = 4; i < 9; ++i) if(!std::isdigit((unsigned char)id[i])) return false;
    return true;
}

}
