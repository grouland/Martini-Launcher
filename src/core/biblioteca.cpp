#include "biblioteca.hpp"

#include <algorithm>
#include <cstdio>
#include "formatos.hpp"
#include "json.hpp"
#include "texto.hpp"

namespace martini {

const char *NomeDoFiltro(int f) {
    static const char *n[] = {"Todos", "Favoritos", "PlayStation 3", "PlayStation 2", "PlayStation", "PSP", "Aplicativos"};
    return f >= 0 && f < FiltroTotal ? n[f] : "";
}

const char *NomeDoTipo(Tipo t) {
    switch(t) {
        case TipoApp: return "Aplicativo";
        case TipoPs3Hd: return "PS3 instalado";
        case TipoPs3Iso: return "PS3 em ISO";
        case TipoPs3Pasta: return "PS3 em pasta";
        case TipoPs1: return "PS1";
        case TipoPs1Hd: return "PS1 instalado";
        case TipoPs2Hd: return "PS2 instalado";
        case TipoPspHd: return "PSP instalado";
    }
    return "";
}

const char *SistemaDoTipo(Tipo t) {
    switch(t) {
        case TipoApp: return "APP";
        case TipoPs1: case TipoPs1Hd: return "PS1";
        case TipoPs2Hd: return "PS2";
        case TipoPspHd: return "PSP";
        default: return "PS3";
    }
}

bool TipoDaCategoria(const std::string &c, const std::string &id, Tipo &t) {
    if(c == "GD" || c == "SD" || c == "2D") return false;
    if(c == "1P" || c == "PE") t = TipoPs1Hd;
    else if(c == "2P" || c == "2G") t = TipoPs2Hd;
    else if(c == "MN" || c == "PP" || c == "PC") t = TipoPspHd;
    else t = CodigoDeJogo(id) ? TipoPs3Hd : TipoApp;
    return true;
}

bool Passa(const Jogo &j, const Usos &u, int f) {
    switch(f) {
        case FiltroFavoritos: { const Usos::const_iterator i = u.find(j.Chave()); return i != u.end() && i->second.favorito; }
        case FiltroPs3: return j.tipo == TipoPs3Hd || j.tipo == TipoPs3Iso || j.tipo == TipoPs3Pasta;
        case FiltroPs2: return j.tipo == TipoPs2Hd;
        case FiltroPs1: return j.tipo == TipoPs1 || j.tipo == TipoPs1Hd;
        case FiltroPsp: return j.tipo == TipoPspHd;
        case FiltroApps: return j.tipo == TipoApp;
    }
    return true;
}

std::vector<int> Selecionar(const std::vector<Jogo> &jogos, const Usos &u, int filtro, const std::string &busca, bool recentes) {
    struct Chave { std::string nome; std::uint64_t ultima; int i; };
    std::vector<Chave> v;
    const std::string b = ParaBusca(Aparar(busca));
    for(std::size_t i = 0; i < jogos.size(); ++i) {
        if(!Passa(jogos[i], u, filtro)) continue;
        Chave c;
        c.nome = ParaBusca(jogos[i].nome);
        if(!b.empty() && c.nome.find(b) == std::string::npos && Minusculas(jogos[i].id).find(b) == std::string::npos) continue;
        const Usos::const_iterator x = u.find(jogos[i].Chave());
        c.ultima = recentes && x != u.end() ? x->second.ultima : 0;
        c.i = int(i);
        v.push_back(c);
    }
    std::stable_sort(v.begin(), v.end(), [](const Chave &a, const Chave &b) { return a.ultima != b.ultima ? a.ultima > b.ultima : a.nome < b.nome; });
    std::vector<int> r;
    for(const Chave &c : v) r.push_back(c.i);
    return r;
}

std::string EscreverUsos(const Usos &u) {
    Json r = Json::NovoObjeto();
    for(const auto &x : u) {
        Json j = Json::NovoObjeto();
        j.Por("vezes", Json::DeNumero(x.second.vezes));
        j.Por("ultima", Json::DeNumero(double(x.second.ultima)));
        if(x.second.segundos) j.Por("segundos", Json::DeNumero(double(x.second.segundos)));
        j.Por("favorito", Json::DeLogico(x.second.favorito));
        r.Por(x.first, j);
    }
    return r.Escrever();
}

void LerUsos(const std::string &texto, Usos &u) {
    Json j;
    std::string erro;
    u.clear();
    if(!Json::Ler(texto, j, erro)) return;
    for(const auto &x : j.Campos()) {
        Uso n;
        n.vezes = std::uint32_t(x.second["vezes"].Num());
        n.ultima = x.second["ultima"].Num();
        n.segundos = x.second["segundos"].Num();
        n.favorito = x.second["favorito"].Log();
        u[x.first] = n;
    }
}

std::string TempoDeJogo(std::uint64_t s) {
    char t[40];
    if(s < 60) return s ? "Menos de 1 min" : "Ainda não jogado";
    const unsigned h = unsigned(s / 3600), m = unsigned(s / 60 % 60);
    if(!h) snprintf(t, sizeof t, "%u min", m);
    else if(h < 100 && m) snprintf(t, sizeof t, "%u h %u min", h, m);
    else snprintf(t, sizeof t, "%u h", h);
    return t;
}

std::string QuandoLegivel(std::uint64_t q, std::uint64_t agora) {
    if(q == 0) return "Nunca aberto";
    const std::uint64_t s = agora > q ? agora - q : 0;
    char t[40];
    if(s < 3600) return "Há pouco";
    if(s < 86400) { snprintf(t, sizeof t, "Há %u h", (unsigned)(s / 3600)); return t; }
    const unsigned d = unsigned(s / 86400);
    if(d == 1) return "Há 1 dia";
    if(d < 60) snprintf(t, sizeof t, "Há %u dias", d);
    else snprintf(t, sizeof t, "Há %u meses", d / 30);
    return t;
}

}
