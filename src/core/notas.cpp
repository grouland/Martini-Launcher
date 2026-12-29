#include "notas.hpp"

#include <cstdlib>
#include "texto.hpp"

namespace martini {

std::string ChaveDeNota(const std::string &nome) {
    std::string r;
    int dentro = 0;
    for(char c : ParaBusca(nome)) {
        if(c == '(' || c == '[') ++dentro;
        else if(c == ')' || c == ']') { if(dentro) --dentro; }
        else if(dentro) continue;
        else if(c == '&') r += "and";
        else if((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) r += c;
    }
    return r;
}

void LerNotas(const std::string &s, TabelaDeNotas &t) {
    for(std::size_t i = 0; i < s.size();) {
        std::size_t f = s.find('\n', i);
        if(f == std::string::npos) f = s.size();
        const std::size_t a = s.find('\t', i);
        if(s[i] != '#' && a < f && a > i) {
            const int n = std::atoi(s.c_str() + a + 1);
            if(n > 0 && n <= 100) t[s.substr(i, a - i)] = n;
        }
        i = f + 1;
    }
}

int NotaDe(const TabelaDeNotas &t, const std::string &codigo, const std::string &sistema, const std::string &nome) {
    TabelaDeNotas::const_iterator i = t.find(codigo.empty() ? "?" + nome : codigo);
    if(i == t.end() && !sistema.empty()) i = t.find(sistema + ":" + ChaveDeNota(nome));
    return i == t.end() ? 0 : i->second;
}

}
