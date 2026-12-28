#include "base.hpp"

#include <cctype>
#include <vector>
#include "formatos.hpp"
#include "texto.hpp"

namespace martini {

bool AcharNaBase(const std::string &b, const std::string &id, Ficha &f) {
    if(id.size() != 9) return false;
    std::size_t a = 0, z = b.size();
    while(a < z) {
        std::size_t m = a + (z - a) / 2;
        while(m > a && b[m - 1] != '\n') --m;
        std::size_t fim = b.find('\n', m);
        if(fim == std::string::npos) fim = b.size();
        const int c = b.compare(m, 9, id);
        if(c < 0) a = fim + 1;
        else if(c > 0) z = m;
        else {
            std::string *campos[] = {&f.nome, &f.estudio, &f.editora, &f.ano, &f.generos, &f.jogadores, &f.idade};
            std::size_t p = m + 10;
            for(std::string *s : campos) {
                s->clear();
                if(p > fim) continue;
                std::size_t t = b.find('\t', p);
                if(t == std::string::npos || t > fim) t = fim;
                *s = b.substr(p, t - p);
                p = t + 1;
            }
            return true;
        }
    }
    return false;
}

std::string ResumoDaFicha(const Ficha &f) {
    std::string r;
    const auto por = [&r](const std::string &s) { if(!s.empty()) r += (r.empty() ? "" : "   ") + s; };
    por(f.generos);
    por(f.ano);
    por(f.estudio.empty() ? f.editora : f.estudio);
    if(!f.jogadores.empty()) por(f.jogadores == "1" ? "1 jogador" : "Até " + f.jogadores + " jogadores");
    return r;
}

std::string CapasDoCodigo(const std::string &id) {
    if(id.size() == 10 && id[4] == '-') return "https://raw.githubusercontent.com/xlenore/psx-covers/main/covers/default/" + id + ".jpg";
    if(!CodigoDeJogo(id)) return "";
    // A região do código diz em que pasta a capa costuma estar.
    const char r = id[2];
    const std::vector<std::string> ordem = r == 'E' ? std::vector<std::string>{"EN", "US"} : r == 'J' ? std::vector<std::string>{"JA", "EN"} :
        r == 'K' ? std::vector<std::string>{"KO", "ZH", "JA"} : r == 'A' || r == 'H' ? std::vector<std::string>{"ZH", "JA", "EN"} : std::vector<std::string>{"US", "EN"};
    std::string s;
    // coverM tem 350x408 e cover, 160x184; nem todo jogo tem a maior.
    for(const std::string &p : ordem) for(const char *t : {"coverM/", "cover/"}) s += (s.empty() ? "" : "\n") + (std::string("https://art.gametdb.com/ps3/") + t + p + "/" + id + ".jpg");
    return s;
}

std::string SerieDePs1(const std::string &cnf) {
    const std::string m = Minusculas(cnf);
    const std::size_t i = m.find("cdrom:");
    if(i == std::string::npos) return "";
    std::string r;
    for(std::size_t k = i + 6; k < m.size() && m[k] != ';' && (unsigned char)m[k] > ' '; ++k) {
        if(m[k] == '\\' || m[k] == '/') { r.clear(); continue; }
        if(std::isalnum((unsigned char)m[k])) r += char(std::toupper((unsigned char)m[k]));
    }
    if(r.size() != 9) return "";
    for(int k = 0; k < 9; ++k) if(k < 4 ? !std::isalpha((unsigned char)r[k]) : !std::isdigit((unsigned char)r[k])) return "";
    return r.substr(0, 4) + "-" + r.substr(4);
}

}
