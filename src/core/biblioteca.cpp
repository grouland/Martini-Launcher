#include "biblioteca.hpp"

#include <algorithm>
#include <cstdio>
#include "formatos.hpp"
#include "json.hpp"
#include "texto.hpp"

namespace martini {

const char *NomeDoFiltro(int f) {
    static const char *n[] = {"Todos", "Favoritos", "PlayStation 3", "PlayStation 2", "PlayStation", "PSP", "Homebrews", "Aplicativos"};
    return f >= 0 && f < FiltroTotal ? n[f] : "";
}

const char *NomeDoTipo(const Jogo &j) {
    if(j.Caseiro()) return j.classe == ClasseApp ? "Aplicativo" : "Homebrew";
    switch(j.tipo) {
        case TipoApp: break;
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

const char *SistemaDe(const Jogo &j) {
    static const char *n[] = {"PS3", "PS2", "PS1", "PSP", "HOMEBREW", "APP"};
    return n[AbaAutomatica(j) - FiltroPs3];
}

void LerClasses(const std::string &t, Classes &c) {
    c.clear();
    for(std::size_t i = 0; i < t.size();) {
        std::size_t f = t.find('\n', i);
        if(f == std::string::npos) f = t.size();
        const std::size_t p = t.find('\t', i);
        if(t[i] != '#' && p != std::string::npos && p > i && p + 1 < f && (t[p + 1] == 'J' || t[p + 1] == 'A')) c[t.substr(i, p - i)] = t[p + 1] == 'J' ? ClasseHomebrew : ClasseApp;
        i = f + 1;
    }
}

void DarClasse(Jogo &j, const Classes &c) {
    if(j.tipo != TipoApp && j.tipo != TipoPs3Hd) return;
    const Classes::const_iterator i = c.find(j.id);
    if(i != c.end()) j.classe = i->second;
}

int AbaAutomatica(const Jogo &j) {
    if(j.Caseiro()) return j.classe == ClasseApp ? FiltroApps : FiltroHomebrews;
    switch(j.tipo) {
        case TipoPs1: case TipoPs1Hd: return FiltroPs1;
        case TipoPs2Hd: return FiltroPs2;
        case TipoPspHd: return FiltroPsp;
        default: return FiltroPs3;
    }
}

// --- Organização ---
int Organizacao::AbaDe(const Jogo &j) const { const auto i = onde.find(j.Chave()); return i == onde.end() ? AbaAutomatica(j) : i->second; }
void Organizacao::Mover(const Jogo &j, int aba) { if(aba == AbaAutomatica(j)) onde.erase(j.Chave()); else onde[j.Chave()] = aba; }

bool Organizacao::NomeServe(const std::string &nome, int menos) const {
    const std::string n = ParaBusca(Aparar(nome));
    if(n.empty() || n == "colecoes") return false;
    for(int f = 0; f < FiltroTotal; ++f) if(n == ParaBusca(NomeDoFiltro(f))) return false;
    for(const Aba &a : abas) if(a.id != menos && n == ParaBusca(a.nome)) return false;
    for(const Colecao &c : colecoes) if(c.id != menos && n == ParaBusca(c.nome)) return false;
    return true;
}

namespace {
template<class T> int Proximo(const std::vector<T> &v, int primeiro) {
    int n = primeiro;
    for(const T &x : v) if(x.id >= n) n = x.id + 1;
    return n;
}
template<class T> typename std::vector<T>::iterator Achar(std::vector<T> &v, int id) { return std::find_if(v.begin(), v.end(), [id](const T &x) { return x.id == id; }); }
void PorNomes(std::vector<Organizacao::Colecao> &v) {
    std::stable_sort(v.begin(), v.end(), [](const Organizacao::Colecao &a, const Organizacao::Colecao &b) { return ParaBusca(a.nome) < ParaBusca(b.nome); });
}
}

int Organizacao::CriarAba(const std::string &nome) {
    if(!NomeServe(nome) || int(abas.size()) >= kMaxAbas) return 0;
    const Aba a = {Proximo(abas, kPrimeiraAba), Aparar(nome)};
    if(!EhAbaCriada(a.id)) return 0;
    abas.push_back(a);
    return a.id;
}
int Organizacao::CriarColecao(const std::string &nome) {
    if(!NomeServe(nome) || int(colecoes.size()) >= kMaxColecoes) return 0;
    Colecao c;
    c.id = Proximo(colecoes, kPrimeiraColecao);
    c.nome = Aparar(nome);
    colecoes.push_back(c);
    PorNomes(colecoes);
    return c.id;
}
bool Organizacao::Renomear(int id, const std::string &nome) {
    if(!NomeServe(nome, id)) return false;
    const auto a = Achar(abas, id);
    if(a != abas.end()) { a->nome = Aparar(nome); return true; }
    Colecao *c = AcharColecao(id);
    if(!c) return false;
    c->nome = Aparar(nome);
    PorNomes(colecoes);
    return true;
}
void Organizacao::Apagar(int id) {
    const auto a = Achar(abas, id);
    if(a != abas.end()) {
        abas.erase(a);
        for(auto i = onde.begin(); i != onde.end();) if(i->second == id) onde.erase(i++); else ++i;
    }
    const auto c = Achar(colecoes, id);
    if(c != colecoes.end()) colecoes.erase(c);
}
void Organizacao::Deslocar(int aba, int passo) {
    const auto a = Achar(abas, aba);
    if(a == abas.end()) return;
    const int de = int(a - abas.begin()), para = de + passo;
    if(para >= 0 && para < int(abas.size())) std::swap(abas[de], abas[para]);
}
Organizacao::Colecao *Organizacao::AcharColecao(int id) { const auto c = Achar(colecoes, id); return c == colecoes.end() ? 0 : &*c; }
const Organizacao::Colecao *Organizacao::AcharColecao(int id) const { return const_cast<Organizacao *>(this)->AcharColecao(id); }
std::string Organizacao::NomeDe(int f) const {
    if(f < FiltroTotal) return NomeDoFiltro(f);
    for(const Aba &a : abas) if(a.id == f) return a.nome;
    const Colecao *c = AcharColecao(f);
    return c ? c->nome : "";
}

namespace {
// Nas abas do Martini vai o nome, e não o número: a ordem delas pode mudar de uma versão para outra.
const char *const kCodigos[] = {"", "", "ps3", "ps2", "ps1", "psp", "homebrews", "aplicativos"};
}

std::string EscreverOrganizacao(const Organizacao &o) {
    Json r = Json::NovoObjeto(), abas = Json::NovaLista(), colecoes = Json::NovaLista(), onde = Json::NovoObjeto();
    for(const Organizacao::Aba &a : o.abas) {
        Json j = Json::NovoObjeto();
        j.Por("id", Json::DeNumero(a.id)); j.Por("nome", a.nome);
        abas.Juntar(j);
    }
    for(const auto &x : o.onde) onde.Por(x.first, x.second < FiltroTotal ? Json(kCodigos[x.second]) : Json::DeNumero(x.second));
    for(const Organizacao::Colecao &c : o.colecoes) {
        Json j = Json::NovoObjeto(), l = Json::NovaLista();
        for(const std::string &k : c.jogos) l.Juntar(k);
        j.Por("id", Json::DeNumero(c.id)); j.Por("nome", c.nome); j.Por("jogos", l);
        colecoes.Juntar(j);
    }
    r.Por("abas", abas); r.Por("onde", onde); r.Por("colecoes", colecoes);
    return r.Escrever();
}

void LerOrganizacao(const std::string &texto, Organizacao &o) {
    Json j;
    std::string erro;
    o = Organizacao();
    if(!Json::Ler(texto, j, erro)) return;
    for(const Json &x : j["abas"].Itens()) {
        const std::uint64_t id = x["id"].Num();
        const std::string nome = x["nome"].Str();
        if(id >= std::uint64_t(kPrimeiraAba) && id < std::uint64_t(kPrimeiraColecao) && int(o.abas.size()) < kMaxAbas && o.NomeServe(nome) && o.NomeDe(int(id)).empty()) o.abas.push_back(Organizacao::Aba{int(id), Aparar(nome)});
    }
    for(const Json &x : j["colecoes"].Itens()) {
        const std::uint64_t id = x["id"].Num();
        Organizacao::Colecao c;
        c.nome = Aparar(x["nome"].Str());
        if(id < std::uint64_t(kPrimeiraColecao) || id > 1000000 || int(o.colecoes.size()) >= kMaxColecoes || !o.NomeServe(c.nome) || o.AcharColecao(int(id))) continue;
        c.id = int(id);
        for(const Json &k : x["jogos"].Itens()) if(!k.Str().empty()) c.jogos.insert(k.Str());
        o.colecoes.push_back(c);
    }
    PorNomes(o.colecoes);
    for(const auto &x : j["onde"].Campos()) {
        int f = 0;
        if(x.second.EhTexto()) { for(int k = FiltroPs3; k < FiltroTotal; ++k) if(x.second.Str() == kCodigos[k]) f = k; }
        else { const std::uint64_t n = x.second.Num(); if(n >= std::uint64_t(kPrimeiraAba) && n < std::uint64_t(kPrimeiraColecao) && !o.NomeDe(int(n)).empty()) f = int(n); }
        if(f && !x.first.empty()) o.onde[x.first] = f;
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

bool Passa(const Jogo &j, const Usos &u, const Organizacao &o, int f) {
    if(f == FiltroTodos) return true;
    if(f == FiltroFavoritos) { const Usos::const_iterator i = u.find(j.Chave()); return i != u.end() && i->second.favorito; }
    if(EhColecao(f)) { const Organizacao::Colecao *c = o.AcharColecao(f); return c && c->jogos.count(j.Chave()); }
    return o.AbaDe(j) == f;
}

std::vector<int> Selecionar(const std::vector<Jogo> &jogos, const Usos &u, const Organizacao &o, int filtro, const std::string &busca, bool recentes) {
    struct Chave { std::string nome; std::uint64_t ultima; int i; };
    std::vector<Chave> v;
    const std::string b = ParaBusca(Aparar(busca));
    for(std::size_t i = 0; i < jogos.size(); ++i) {
        if(!Passa(jogos[i], u, o, filtro)) continue;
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

void TitulosNoBanco(const std::string &d, const std::set<std::string> &codigos, std::set<std::string> &achados) {
    for(std::size_t p = d.find('\0', 9); p != std::string::npos; p = d.find('\0', p + 1)) {
        if(d[p - 1] < '0' || d[p - 9] < '0') continue;  // quase todos os zeros param aqui, sem criar texto
        const auto i = codigos.find(d.substr(p - 9, 9));
        if(i != codigos.end()) achados.insert(*i);
    }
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
