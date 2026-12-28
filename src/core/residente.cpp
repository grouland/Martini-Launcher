#include "residente.hpp"

#include <cstdlib>
#include "texto.hpp"

namespace martini {
namespace {
// Chama |f| com cada linha, sem o fim de linha.
template<class F> void PorLinha(const std::string &t, F f) {
    for(std::size_t i = 0; i < t.size();) {
        std::size_t e = t.find('\n', i);
        if(e == std::string::npos) e = t.size();
        std::string l = t.substr(i, e - i);
        while(!l.empty() && l[l.size() - 1] == '\r') l.erase(l.size() - 1);
        f(l);
        i = e + 1;
    }
}
}

std::string EditarPlugins(const std::string &t, const std::string &linha, bool por, int &outras) {
    std::string r;
    outras = 0;
    PorLinha(t, [&](const std::string &l) {
        const std::string s = Aparar(l);
        if(s == linha) return;
        if(!s.empty() && s[0] == '/') ++outras;
        r += l + "\n";
    });
    if(por) r += linha + "\n";
    return r;
}

bool TemPlugin(const std::string &t, const std::string &linha) {
    bool tem = false;
    PorLinha(t, [&](const std::string &l) { tem = tem || Aparar(l) == linha; });
    return tem;
}

int SomarSessoes(const std::string &t, Usos &u) {
    int n = 0;
    PorLinha(t, [&](const std::string &l) {
        const std::size_t b = l.rfind('\t'), a = b == std::string::npos || !b ? b : l.rfind('\t', b - 1);
        if(a == std::string::npos || a == 0) return;
        const std::string jogo = l.substr(0, a);
        const std::uint64_t inicio = strtoull(l.c_str() + a + 1, 0, 10), seg = strtoull(l.c_str() + b + 1, 0, 10);
        if((jogo[0] != '/' && !ComecaCom(jogo, "id:")) || seg == 0 || seg > 30 * 86400) return;  // linha estragada
        Uso &x = u[jogo];
        x.segundos += seg;
        if(jogo[0] != '/') ++x.vezes;  // o que o Martini abre, ele mesmo conta
        if(inicio > x.ultima) x.ultima = inicio;
        ++n;
    });
    return n;
}

bool LigarSessoes(const std::vector<Jogo> &jogos, Usos &u) {
    bool mudou = false;
    for(Usos::iterator i = u.lower_bound("id:"); i != u.end() && ComecaCom(i->first, "id:");) {
        const Jogo *alvo = 0;
        for(const Jogo &j : jogos) if(!alvo && j.id == i->first.substr(3)) alvo = &j;
        if(!alvo) { ++i; continue; }
        const Uso v = i->second;
        u.erase(i++);
        Uso &x = u[alvo->Chave()];
        x.segundos += v.segundos;
        x.vezes += v.vezes;
        if(v.ultima > x.ultima) x.ultima = v.ultima;
        mudou = true;
    }
    return mudou;
}

}
