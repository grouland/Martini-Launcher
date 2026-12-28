#include "pkg.hpp"

#include <cstring>
#include "texto.hpp"

namespace martini {
namespace {

const std::uint8_t kChave[16] = {0x2E, 0x7B, 0x71, 0xD7, 0xC9, 0xC9, 0xA1, 0x4E, 0xA3, 0x22, 0x1F, 0x18, 0x88, 0x28, 0xB8, 0xF8};
const std::size_t kBloco = 256 * 1024;

// O nome vem de fora e vira caminho em /dev_hdd0/game: não pode sair da pasta.
bool NomeValido(const std::string &n) {
    if(n.empty() || n[0] == '/' || n.find('\\') != std::string::npos || n.find('\0') != std::string::npos) return false;
    for(std::size_t i = 0; i <= n.size();) {
        std::size_t f = n.find('/', i);
        if(f == std::string::npos) f = n.size();
        const std::string p = n.substr(i, f - i);
        if(p == ".." || p == "." || (p.empty() && f != n.size())) return false;
        i = f + 1;
    }
    return true;
}

}

void Pkg::Decifrar(std::uint64_t pos, std::uint8_t *d, std::size_t n) const {
    std::uint64_t bloco = pos / 16;
    if(final_) {
        static const Aes128 aes(kChave);
        std::uint8_t c[16], k[16];
        std::memcpy(c, riv_, 16);
        std::uint64_t baixo = Be64(riv_ + 8), alto = Be64(riv_);
        const std::uint64_t soma = baixo + bloco;
        if(soma < baixo) ++alto;
        baixo = soma;
        for(std::size_t i = 0; i < n; i += 16) {
            for(int b = 0; b < 8; ++b) { c[b] = std::uint8_t(alto >> (56 - 8 * b)); c[8 + b] = std::uint8_t(baixo >> (56 - 8 * b)); }
            aes.Cifrar(c, k);
            for(std::size_t b = 0; b < 16 && i + b < n; ++b) d[i + b] ^= k[b];
            if(++baixo == 0) ++alto;
        }
        return;
    }
    std::uint8_t c[64], k[20];
    std::memset(c, 0, sizeof c);
    std::memcpy(c, resumo_, 8); std::memcpy(c + 8, resumo_, 8);
    std::memcpy(c + 16, resumo_ + 8, 8); std::memcpy(c + 24, resumo_ + 8, 8);
    for(std::size_t i = 0; i < n; i += 16, ++bloco) {
        for(int b = 0; b < 8; ++b) c[56 + b] = std::uint8_t(bloco >> (56 - 8 * b));
        Sha1(c, 64, k);
        for(std::size_t b = 0; b < 16 && i + b < n; ++b) d[i + b] ^= k[b];
    }
}

bool Pkg::Abrir(Leitor &a, std::string &erro) {
    std::uint8_t h[128];
    itens_.clear();
    if(!a.Ler(0, h, sizeof h) || std::memcmp(h, "\x7FPKG", 4) != 0) { erro = "O arquivo não é um pacote PKG."; return false; }
    final_ = (h[4] & 0x80) != 0;
    tipo_ = Be16(h + 6);
    const std::uint32_t metaPos = Be32(h + 8), metaQtd = Be32(h + 12), qtd = Be32(h + 20);
    tamanho_ = Be64(h + 24);
    dados_ = Be64(h + 32);
    const std::uint64_t tamDados = Be64(h + 40);
    id_.assign((const char *)h + 48, strnlen((const char *)h + 48, 36));
    std::memcpy(resumo_, h + 96, 16);
    std::memcpy(riv_, h + 112, 16);
    if(tipo_ != 1) { erro = "Este pacote não é de PS3."; return false; }
    if(a.Tamanho() < tamanho_ || dados_ > tamanho_ || tamDados > tamanho_ - dados_) { erro = "O pacote está incompleto."; return false; }
    if(qtd == 0 || qtd > 100000 || std::uint64_t(qtd) * 32 > tamDados) { erro = "O índice do pacote está corrompido."; return false; }
    const std::string t = Titulo();
    if(t.size() != 9) { erro = "O pacote não tem código de título."; return false; }
    for(char c : t) if(!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) { erro = "O código de título do pacote é inválido."; return false; }

    conteudo_ = 0;
    std::uint64_t p = metaPos;
    for(std::uint32_t i = 0; i < metaQtd && i < 32; ++i) {
        std::uint8_t m[12];
        if(!a.Ler(p, m, sizeof m)) break;
        const std::uint32_t n = Be32(m + 4);
        if(Be32(m) == 2 && n >= 4) conteudo_ = Be32(m + 8);
        p += 8 + std::uint64_t(n);
    }

    std::vector<std::uint8_t> tab(std::size_t(qtd) * 32);
    if(!a.Ler(dados_, &tab[0], tab.size())) { erro = "Não consegui ler o índice do pacote."; return false; }
    Decifrar(0, &tab[0], tab.size());
    itens_.reserve(qtd);
    std::size_t nomes = 0;
    for(std::uint32_t i = 0; i < qtd; ++i) {
        const std::uint8_t *e = &tab[i * 32];
        const std::uint32_t npos = Be32(e), ntam = Be32(e + 4), tipo = Be32(e + 24);
        ItemPkg it;
        it.pos = Be64(e + 8);
        it.tamanho = Be64(e + 16);
        it.pasta = (tipo & 0xFF) == 4;
        if((tipo >> 24 & 0x10) != 0) { erro = "O pacote traz conteúdo de PSP, que ainda não é instalado."; return false; }
        if(ntam == 0 || ntam > 512 || npos % 16 != 0 || npos > tamDados || ntam > tamDados - npos ||
           it.pos % 16 != 0 || it.pos > tamDados || it.tamanho > tamDados - it.pos) { erro = "O índice do pacote está corrompido."; return false; }
        if((nomes += ntam) > 8 * 1024 * 1024) { erro = "O índice do pacote está corrompido."; return false; }
        std::vector<std::uint8_t> nome(ntam);
        if(!a.Ler(dados_ + npos, &nome[0], ntam)) { erro = "Não consegui ler o índice do pacote."; return false; }
        Decifrar(npos, &nome[0], ntam);
        it.nome.assign((const char *)&nome[0], strnlen((const char *)&nome[0], ntam));
        if(!NomeValido(it.nome)) { erro = "O pacote tem um nome de arquivo inválido."; return false; }
        itens_.push_back(it);
    }
    return true;
}

bool Pkg::LerItem(Leitor &a, std::size_t i, std::string &s) const {
    if(i >= itens_.size() || itens_[i].pasta || !itens_[i].tamanho || itens_[i].tamanho > 16 * 1024 * 1024) return false;
    s.resize(std::size_t(itens_[i].tamanho));
    if(!a.Ler(dados_ + itens_[i].pos, &s[0], s.size())) return false;
    Decifrar(itens_[i].pos, (std::uint8_t *)&s[0], s.size());
    return true;
}

std::uint64_t Pkg::TamanhoDosDados() const {
    std::uint64_t t = 0;
    for(const ItemPkg &i : itens_) if(!i.pasta) t += i.tamanho;
    return t;
}

bool Pkg::Extrair(Leitor &a, DestinoPkg &d, std::string &erro) {
    std::vector<std::uint8_t> buf(kBloco);
    const std::uint64_t total = TamanhoDosDados();
    std::uint64_t feito = 0;
    for(int passo = 0; passo < 2; ++passo) for(const ItemPkg &i : itens_) {
        if((Minusculas(i.nome) == "param.sfo") != (passo == 1)) continue;
        if(i.pasta) { if(!d.Pasta(i.nome)) { erro = "Não consegui criar a pasta " + i.nome + "."; return false; } continue; }
        if(!d.Abrir(i.nome, i.tamanho)) { erro = "Não consegui criar " + i.nome + "."; return false; }
        for(std::uint64_t o = 0; o < i.tamanho;) {
            const std::size_t n = std::size_t(i.tamanho - o < kBloco ? i.tamanho - o : kBloco);
            const char *falha = 0;
            if(!a.Ler(dados_ + i.pos + o, &buf[0], n)) falha = "Falha ao ler o pacote.";
            else {
                Decifrar(i.pos + o, &buf[0], n);
                if(!d.Gravar(&buf[0], n)) falha = "Falha ao gravar. Confira o espaço livre.";
                else if(!d.Progresso(feito + n, total)) falha = "Instalação cancelada.";
            }
            if(falha) { erro = falha; d.Fechar(); return false; }
            o += n;
            feito += n;
        }
        if(!d.Fechar()) { erro = "Falha ao gravar " + i.nome + "."; return false; }
    }
    return true;
}

}
