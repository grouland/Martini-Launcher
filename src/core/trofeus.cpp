// O formato do TROPUSR.DAT vem do Apollo Save Tool (GPLv3), trophy.h.
#include "trofeus.hpp"

#include <cstdlib>
#include "leitor.hpp"
#include "texto.hpp"

namespace martini {
namespace {

const int kPontos[GrauTotal] = {15, 30, 90, 0};
const std::size_t kMaximo = 256;  // o PS3 aceita 128 por jogo

std::string Desmarcar(const std::string &s) {  // &amp; e companhia
    static const char *de[] = {"&lt;", "&gt;", "&quot;", "&apos;", "&amp;"}, *para = "<>\"'&";
    std::string r;
    for(std::size_t i = 0; i < s.size(); ++i) {
        int k = 5;
        if(s[i] == '&') for(k = 0; k < 5 && s.compare(i, std::char_traits<char>::length(de[k]), de[k]) != 0; ++k) {}
        if(k < 5) { r += para[k]; i += std::char_traits<char>::length(de[k]) - 1; }
        else r += s[i] == '\n' || s[i] == '\r' || s[i] == '\t' ? ' ' : s[i];
    }
    return Aparar(r);
}

// Conteúdo de <nome>...</nome> entre |de| e |ate|.
std::string Campo(const std::string &x, const std::string &nome, std::size_t de, std::size_t ate) {
    const std::string abre = "<" + nome + ">", fecha = "</" + nome + ">";
    const std::size_t a = x.find(abre, de);
    if(a == std::string::npos || a >= ate) return "";
    const std::size_t f = x.find(fecha, a);
    return f == std::string::npos || f > ate ? "" : Desmarcar(x.substr(a + abre.size(), f - a - abre.size()));
}

std::string Atributo(const std::string &marca, const std::string &nome) {
    const std::size_t a = marca.find(" " + nome + "=\"");
    if(a == std::string::npos) return "";
    const std::size_t i = a + nome.size() + 3, f = marca.find('"', i);
    return f == std::string::npos ? "" : marca.substr(i, f - i);
}

}

int Conjunto::Ganhos(int g) const { int n = 0; for(const Trofeu &t : itens) n += t.tem && (g < 0 || t.grau == g); return n; }
int Conjunto::Total(int g) const { int n = 0; for(const Trofeu &t : itens) n += g < 0 || t.grau == g; return n; }
std::uint64_t Conjunto::Ultimo() const { std::uint64_t u = 0; for(const Trofeu &t : itens) if(t.tem && t.quando > u) u = t.quando; return u; }

int Conjunto::Porcento() const {
    int ganho = 0, total = 0;
    for(const Trofeu &t : itens) { total += kPontos[t.grau]; if(t.tem) ganho += kPontos[t.grau]; }
    if(!total) return Ganhos() && Ganhos() == Total() ? 100 : 0;
    // Só é 100% com tudo, e só é 0% sem nada.
    const int p = ganho * 100 / total;
    return p == 0 && ganho ? 1 : p;
}

bool LerListaDeTrofeus(const std::string &x, Conjunto &c) {
    const std::size_t ini = x.find("<trophyconf");
    if(ini == std::string::npos) return false;
    c.itens.clear();
    // O nome do conjunto vem antes dos troféus; os grupos (DLC) têm um <name> próprio, que não interessa.
    std::size_t p = x.find("<trophy ", ini);
    c.nome = Campo(x, "title-name", ini, p == std::string::npos ? x.size() : p);
    if(c.codigo.empty()) c.codigo = Campo(x, "npcommid", ini, x.size());
    while(p != std::string::npos && c.itens.size() < kMaximo) {
        const std::size_t fimMarca = x.find('>', p);
        if(fimMarca == std::string::npos) break;
        const std::string marca = x.substr(p, fimMarca - p);
        std::size_t fim = x.find("</trophy>", fimMarca);
        const std::size_t outro = x.find("<trophy ", fimMarca);
        if(marca[marca.size() - 1] == '/' || fim == std::string::npos || (outro != std::string::npos && fim > outro)) fim = fimMarca;
        Trofeu t;
        t.id = atoi(Atributo(marca, "id").c_str());
        const std::string g = Atributo(marca, "ttype");
        t.grau = g == "P" ? Platina : g == "G" ? Ouro : g == "S" ? Prata : Bronze;
        t.oculto = Atributo(marca, "hidden") == "yes";
        t.nome = Campo(x, "name", fimMarca, fim);
        t.detalhe = Campo(x, "detail", fimMarca, fim);
        c.itens.push_back(t);
        p = outro;
    }
    return !c.itens.empty();
}

bool LerTrofeusGanhos(const std::string &d, Conjunto &c) {
    const char *b = d.data();
    if(d.size() < 48 || Be64(b) != 0x818F54AD00010000ull) return false;
    const std::uint32_t tabelas = Be32(b + 8);
    bool achou = false;
    for(std::uint32_t i = 0; i < tabelas && i < 32 && 48 + (i + 1) * 32 <= d.size(); ++i) {
        const char *r = b + 48 + i * 32;
        if(Be32(r) != 6) continue;  // 6: data e estado de cada troféu
        const std::uint64_t passo = std::uint64_t(Be32(r + 4)) + 16, qtd = Be32(r + 12);
        const std::uint64_t pos = Be64(r + 16);
        if(passo < 48 || passo > 4096 || qtd > kMaximo || pos > d.size() || qtd * passo > d.size() - pos) return false;
        for(std::uint64_t k = 0; k < qtd; ++k) {
            const char *t = b + pos + k * passo + 16;
            const int id = int(Be32(t));
            if(!Be32(t + 4)) continue;
            for(Trofeu &x : c.itens) if(x.id == id) {
                const std::uint64_t s = Be64(t + 16) / 1000000, base = 62135596800ull;  // microssegundos desde o ano 1
                x.tem = true;
                x.quando = s > base ? s - base : 0;
            }
        }
        achou = true;
    }
    return achou;
}

}
