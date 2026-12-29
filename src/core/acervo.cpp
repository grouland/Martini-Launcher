#include "acervo.hpp"

#include <algorithm>
#include <cstdlib>
#include <map>
#include "base.hpp"
#include "formatos.hpp"
#include "json.hpp"
#include "texto.hpp"

namespace martini {

const char kGeneroPs3[] = "PlayStation 3", kGeneroDemo[] = "Demonstrações";

namespace {

struct Linha { char aba; std::string genero, nome; };

std::map<std::string, Linha> LerTabela(const std::string &t) {
    std::map<std::string, Linha> r;
    for(std::size_t i = 0; i < t.size();) {
        std::size_t f = t.find('\n', i);
        if(f == std::string::npos) f = t.size();
        const std::string l = Aparar(t.substr(i, f - i));
        i = f + 1;
        const std::size_t a = l.find('\t'), b = a == std::string::npos ? a : l.find('\t', a + 1), c = b == std::string::npos ? b : l.find('\t', b + 1);
        if(c == std::string::npos || !a || l[0] == '#' || b != a + 2) continue;
        std::size_t d = l.find('\t', c + 1);
        if(d == std::string::npos) d = l.size();
        const Linha k = {l[a + 1], l.substr(b + 1, c - b - 1), l.substr(c + 1, d - c - 1)};
        r[l.substr(0, a)] = k;
    }
    return r;
}

bool EhJogo(const ItemLoja &it) { return it.categoria.compare(0, 5, "Jogos") == 0; }

// Séries de clássicos identificadas nas listas do PS3, inclusive quando o nome não diz a plataforma.
bool CodigoDeOutroSistema(const std::string &id) {
    if(id.size() != 9) return false;
    const std::string serie = id.substr(0, 4);
    for(const char *s : {"NPEE", "NPEF", "NPUI", "NPUJ", "NPJI", "NPJJ",
                        "NPEC", "NPED", "NPUC", "NPUD", "NPJC", "NPJD", "NPHC", "NPHD", "NPUF", "NPUZ", "ULUS", "UCUS"}) {
        if(serie == s) return true;
    }
    return false;
}

bool ExcluirPort(const ItemLoja &it, const std::map<std::string, Linha> &t) {
    const auto k = t.find(it.titulo_id.empty() ? "?" + it.nome : it.titulo_id);
    if(k != t.end() && k->second.aba == 'P') return true;
    const std::string categoria = ParaBusca(it.categoria);
    if(categoria == "ports" || categoria == "portados" || categoria == "ports de jogos") return true;
    if(it.etiquetas.find(",port,") != std::string::npos || it.etiquetas.find(",source port,") != std::string::npos) return true;
    const std::string d = " " + ParaBusca(it.descricao) + " ";
    for(const char *s : {" own game data ", " source port ", " port of ", " native port "}) if(d.find(s) != std::string::npos) return true;
    return false;
}

void Classificar(ItemLoja &it) {
    static const char *generos[][2] = {{"racing", "Corrida"}, {"fighting", "Luta"}, {"platform", "Plataforma"}, {"strategy", "Estratégia"}, {"rpg", "RPG"}, {"horror", "Terror"},
        {"puzzle", "Quebra-cabeça"}, {"rhythm", "Música"}, {"music", "Música"}, {"table game", "Tabuleiro"}, {"shooter", "Tiro"}, {"adventure", "Aventura"}, {"action", "Ação"}, {"arcade", "Arcade"}};
    const auto tem = [&it](const std::string &e) { return it.etiquetas.find("," + e + ",") != std::string::npos; };
    it.genero = "Outros";
    for(const auto &g : generos) if(tem(g[0])) { it.genero = g[1]; break; }
}

bool Idioma(const std::string &s) {
    for(const char *i : {"english", "french", "german", "italian", "spanish", "portuguese", "portugese", "brazilian", "russian", "polish", "dutch", "japanese", "korean", "chinese", "uk", "us", "asia", "asian", "european"}) if(s == i) return true;
    return false;
}

// Só o que descreve o arquivo sai. "Remastered", números e subtítulos ficam: são outro jogo.
bool TirarFim(std::string &n, const std::string &fim) {
    if(n.size() <= fim.size() || !TerminaCom(n, fim)) return false;
    n = Aparar(n.substr(0, n.size() - fim.size()));
    while(!n.empty() && (n[n.size() - 1] == '-' || n[n.size() - 1] == ':')) n = Aparar(n.substr(0, n.size() - 1));
    return true;
}

// Letras e números; o que não é do alfabeto latino fica como está, para os nomes japoneses e coreanos.
std::string Chave(const std::string &nome) {
    std::string s = nome, r;
    for(const char *m : {"\xE2\x84\xA2", "\xC2\xAE", "\xC2\xA9", "\xE3\x80\x80", "\xE2\x80\x99", "\xE2\x80\x98", "\xE2\x80\x93", "\xE2\x80\x94"})
        for(std::size_t i; (i = s.find(m)) != std::string::npos;) s.erase(i, std::string(m).size());
    for(char c : ParaBusca(s)) {
        if(c == '&') r += "and";
        else if((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (unsigned char)c >= 0x80) r += c;
    }
    return r;
}

int Preferencia(const ItemLoja &it) {  // a loja americana é a do Brasil, e o nome vem em letras que as fontes têm
    const char r = it.conteudo.empty() ? it.titulo_id.size() == 9 ? it.titulo_id[2] : 'U' : it.conteudo[0];
    return r == 'U' ? 0 : r == 'E' ? 1 : r == 'H' || r == 'A' ? 2 : r == 'J' ? 3 : 4;
}

// O que uma lista de jogos traz e não é jogo.
int TipoPeloNome(const std::string &nome) {
    const std::string n = ParaBusca(nome);
    if(n.compare(0, 9, "firstplay") == 0 || n.compare(0, 4, "qore") == 0) return ItemOutro;  // revistas: dezenas de edições
    for(const char *f : {" soundtrack", " ost", " theme", " avatar", " trailer", " online upgrade", " advanced research addon", " multiplayer pack", " digital treasure map for ps3"}) if(TerminaCom(n, f)) return ItemDlc;
    if(n.find("soundtrack") != std::string::npos || n.find("team ico video") != std::string::npos || n.find("game directors live") != std::string::npos) return ItemDlc;
    if(TerminaCom(Chave(nome), "ps3patch")) return ItemAtualizacao;
    return ItemJogo;
}

struct Grupos {  // conjuntos que se juntam: o código liga nomes diferentes, e o nome liga códigos diferentes
    std::vector<int> pai;
    int Novo() { pai.push_back(int(pai.size())); return int(pai.size()) - 1; }
    int De(int i) { while(pai[i] != i) i = pai[i] = pai[pai[i]]; return i; }
    void Juntar(int a, int b) { a = De(a); b = De(b); if(a != b) pai[std::max(a, b)] = std::min(a, b); }
};

struct Ficha_ { std::string chave, limpo; bool demo, caseiro; int linha; };  // |linha|: na tabela feita à mão
}

std::string NomeLimpo(const std::string &nome, std::string &sistema, bool &demo) {
    std::string n = Aparar(nome);
    demo = false;
    for(bool mudou = true; mudou;) {
        mudou = false;
        const char u = n.empty() ? 0 : n[n.size() - 1];
        const std::size_t a = u == ')' ? n.rfind('(') : u == ']' ? n.rfind('[') : std::string::npos;
        if(a != std::string::npos && a > 0) {
            const std::string d = Aparar(ParaBusca(n.substr(a + 1, n.size() - a - 2)));
            bool tira = true;
            if(d == "psx" || d == "ps1" || d == "ps1 classic") sistema = "PS1";
            else if(d == "ps2" || d == "ps2 classic" || d == "ps2 classics") sistema = "PS2";
            else if(d == "minis" || d == "mini" || d == "psp") sistema = "PSP";
            else if(d == "pc engine" || d == "turbografx-16") sistema = "PCE";
            else if(d.compare(0, 4, "demo") == 0 || d.compare(0, 5, "trial") == 0 || d == "preview" || d == "playable demo") demo = true;
            else if(d.compare(0, 7, "version") == 0 || d.compare(0, 11, "app version") == 0 || d.compare(0, 11, "all-in-one ") == 0) ;
            else if(d == "ps3" || d == "ps3/psp" || d == "playview" || d == "digital" || d == "base game" || d == "install both parts separately" || d == "chinese sub") ;
            else {  // "(FRA)", "(English/Chinese Ver.)", "( EN - DE )": só idiomas e regiões
                std::string p;
                for(std::size_t i = 0; tira && i <= d.size(); ++i) {
                    if(i < d.size() && d[i] >= 'a' && d[i] <= 'z') { p += d[i]; continue; }
                    static const char *siglas[] = {"en", "fr", "de", "es", "it", "pt", "ru", "eng", "fra", "ger", "spa", "ita", "por", "rus", "ver", "version", "anz", "and", "poland", "russia", "england", "france", "italy", "spain"};
                    if(!p.empty() && !Idioma(p) && std::none_of(siglas, siglas + sizeof siglas / sizeof *siglas, [&p](const char *s) { return p == s; })) tira = false;
                    p.clear();
                }
            }
            if(tira) { n = Aparar(n.substr(0, a)); mudou = !n.empty(); if(!mudou) return Aparar(nome); continue; }
        }
        for(const char *f : {" playable demo", " trial version", " demo", " trial", " \xE9\xAB\x94\xE9\xA9\x97\xE7\x89\x88", " \xE4\xBD\x93\xE9\xA8\x93\xE7\x89\x88", " \xEC\xB2\xB4\xED\x97\x98\xED\x8C\x90"}) if(TirarFim(n, f)) { demo = mudou = true; break; }
        if(!mudou) mudou = TirarFim(n, " full game") || TirarFim(n, " playstation 3 the best");
        if(!mudou && TerminaCom(n, " version")) {  // " - French Version"
            const std::string antes = n.substr(0, n.size() - 8);
            const std::size_t e = antes.rfind(' ');
            if(e != std::string::npos && Idioma(ParaBusca(antes.substr(e + 1)))) mudou = TirarFim(n, n.substr(e));
        }
        const std::size_t v = n.rfind(" - v");
        if(!mudou && v != std::string::npos && v + 4 < n.size() && n.find_first_not_of("0123456789.", v + 4) == std::string::npos) { n = Aparar(n.substr(0, v)); mudou = true; }
    }
    return n;
}

bool Oriental(const std::string &s) {
    for(std::size_t i = 0; i + 2 < s.size(); ++i) { const unsigned char c = s[i], d = s[i + 1]; if((c == 0xE3 && d >= 0x81) || (c >= 0xE4 && c <= 0xED)) return true; }
    return false;
}

void FiltrarCatalogoPs3(std::vector<ItemLoja> &itens, const std::string &tabela) {
    const auto t = LerTabela(tabela);
    itens.erase(std::remove_if(itens.begin(), itens.end(), [&t](const ItemLoja &it) {
        if(ExcluirPort(it, t)) return true;
        if(it.pasta) return false;
        std::string sistema = it.sistema;
        bool demo;
        NomeLimpo(it.nome, sistema, demo);
        return (!sistema.empty() && sistema != "PS3") || CodigoDeOutroSistema(it.titulo_id);
    }), itens.end());
}

void MontarAcervo(std::vector<std::vector<ItemLoja> > &listas, const std::string &tabela, const std::string &base, const Classes &classes, Acervo &a) {
    const std::map<std::string, Linha> t = LerTabela(tabela);
    a = Acervo();
    std::vector<Ficha_> f;       // uma por arquivo
    std::map<std::string, int> porUrl;
    for(std::vector<ItemLoja> &l : listas) {
        for(ItemLoja &it : l) {
            if(it.pasta || it.tipo == ItemOutro || ExcluirPort(it, t)) continue;
            const bool extra = it.tipo == ItemDlc || it.tipo == ItemAtualizacao;
            if(!extra && it.tipo != ItemDemo && !it.caseiro && !EhJogo(it)) continue;
            const auto k = t.find(it.titulo_id.empty() ? "?" + it.nome : it.titulo_id);
            if(k != t.end() && k->second.aba == '-') continue;
            const auto c = classes.find(it.titulo_id);
            if(!it.caseiro && k == t.end() && !it.titulo_id.empty() && c != classes.end() && c->second == ClasseApp) continue;  // Netflix, YouTube: aplicativo na lista de jogos
            const auto u = porUrl.find(it.url);
            if(u != porUrl.end()) {  // o mesmo arquivo em duas lojas
                ItemLoja &n = a.arquivos[u->second];
                if(n.descricao.empty()) n.descricao = it.descricao;
                if(n.icone.empty()) n.icone = it.icone;
                if(n.fundo.empty()) n.fundo = it.fundo;
                if(!n.nota) n.nota = it.nota;
                n.downloads = std::max(n.downloads, it.downloads);
                continue;
            }
            if(it.tipo == ItemJogo) it.tipo = TipoPeloNome(it.nome);
            if(it.tipo == ItemOutro) continue;
            Ficha_ x;
            std::string sistema = it.sistema;
            x.limpo = NomeLimpo(it.nome, sistema, x.demo);
            if((!sistema.empty() && sistema != "PS3") || (!it.caseiro && CodigoDeOutroSistema(it.titulo_id))) continue;
            it.sistema = sistema;
            martini::Ficha b;
            if(Oriental(x.limpo) && AcharNaBase(base, it.titulo_id, b) && !b.nome.empty()) {
                bool demo;
                x.limpo = NomeLimpo(b.nome, sistema, demo);
                if(TerminaCom(x.limpo, ", The")) x.limpo = "The " + x.limpo.substr(0, x.limpo.size() - 5);
            }
            if(x.demo && it.tipo == ItemJogo) it.tipo = ItemDemo;
            x.demo = it.tipo == ItemDemo;
            Classificar(it);
            if(k != t.end()) { it.genero = k->second.genero; x.limpo = k->second.nome; }
            // Oficial: tem código de jogo de PS3, ou veio sem código de uma lista de PS3. Quem está na tabela, feita à mão, é caseiro.
            it.caseiro = x.caseiro = it.caseiro || k != t.end() || !(CodigoDeJogo(it.titulo_id) || (it.titulo_id.empty() && it.sistema == "PS3"));
            x.chave = Chave(x.limpo);
            x.linha = k == t.end() ? 0 : 1;
            porUrl[it.url] = int(a.arquivos.size());
            a.arquivos.push_back(ItemLoja());
            std::swap(a.arquivos.back(), it);
            f.push_back(x);
        }
        std::vector<ItemLoja>().swap(l);
    }

    // Um código com muitos nomes não identifica jogo nenhum: é o das revistas, que levavam demonstrações de outros.
    std::map<std::string, std::vector<std::string> > nomesDe;
    for(std::size_t i = 0; i < f.size(); ++i) {
        const ItemLoja &it = a.arquivos[i];
        if(it.titulo_id.empty() || it.tipo == ItemDlc || it.tipo == ItemAtualizacao) continue;
        std::vector<std::string> &n = nomesDe[it.titulo_id];
        if(std::find(n.begin(), n.end(), f[i].chave) == n.end()) n.push_back(f[i].chave);
    }
    Grupos g;
    std::map<std::string, int> porCodigo[2], porNome;
    std::vector<int> grupo(f.size(), -1);
    const auto nomeDe = [&](std::size_t i) {
        return std::string(f[i].caseiro ? "h:" : "o:PS3:") + f[i].chave;
    };
    for(std::size_t i = 0; i < f.size(); ++i) {
        const ItemLoja &it = a.arquivos[i];
        if(it.tipo == ItemDlc || it.tipo == ItemAtualizacao) continue;
        int q = -1;
        const auto liga = [&](std::map<std::string, int> &m, const std::string &k) {
            const auto o = m.find(k);
            if(o != m.end()) { if(q < 0) q = o->second; else g.Juntar(q, o->second); return; }
            if(q < 0) q = g.Novo();
            m[k] = q;
        };
        if(!it.titulo_id.empty() && nomesDe[it.titulo_id].size() <= 5) liga(porCodigo[it.caseiro], it.titulo_id);
        liga(porNome, f[i].chave.empty() ? "u:" + it.url : nomeDe(i));
        grupo[i] = q;
    }
    // Complemento: pelo código do jogo; se ele é o do disco, que a loja não vende, pelo nome que a base dá ao código.
    std::map<std::string, int> doDisco;
    for(std::size_t i = 0; i < f.size(); ++i) {
        const ItemLoja &it = a.arquivos[i];
        if(it.tipo != ItemDlc && it.tipo != ItemAtualizacao) continue;
        const auto codigo = porCodigo[it.caseiro].find(it.titulo_id);
        if(codigo != porCodigo[it.caseiro].end() && !it.titulo_id.empty()) { grupo[i] = codigo->second; continue; }
        if(it.caseiro) continue;
        auto d = doDisco.find(it.titulo_id);
        if(d == doDisco.end()) {
            int q = -1;
            martini::Ficha b;
            std::string sistema;
            bool demo;
            if(AcharNaBase(base, it.titulo_id, b)) { const auto o = porNome.find("o:PS3:" + Chave(NomeLimpo(b.nome, sistema, demo))); if(o != porNome.end()) q = o->second; }
            d = doDisco.insert(std::make_pair(it.titulo_id, q)).first;
        }
        grupo[i] = d->second;
    }

    std::map<int, std::vector<int> > membros;
    for(std::size_t i = 0; i < f.size(); ++i) if(grupo[i] >= 0) membros[g.De(grupo[i])].push_back(int(i));
    std::vector<std::string> ordem;
    for(auto &m : membros) {
        std::vector<int> &v = m.second;
        std::stable_sort(v.begin(), v.end(), [&](int x, int y) {
            const ItemLoja &i = a.arquivos[x], &j = a.arquivos[y];
            if(i.tipo != j.tipo) return i.tipo < j.tipo;
            if(i.tipo > ItemDemo) return i.nome < j.nome;
            if(f[x].linha != f[y].linha) return f[x].linha > f[y].linha;
            if(!i.caseiro && Preferencia(i) != Preferencia(j)) return Preferencia(i) < Preferencia(j);
            return i.data > j.data;
        });
        ItemLoja n = a.arquivos[v[0]];
        const Ficha_ &x = f[v[0]];
        n.nome = x.limpo;
        // Texto e imagem são os da primeira lista que os tem: ela está em português e foi conferida.
        std::vector<int> naOrdem;
        for(int k : v) if(a.arquivos[k].tipo <= ItemDemo) naOrdem.push_back(k);
        std::sort(naOrdem.begin(), naOrdem.end());
        const auto primeiro = [&](std::string ItemLoja::*campo) { for(int k : naOrdem) if(!(a.arquivos[k].*campo).empty()) { n.*campo = a.arquivos[k].*campo; break; } };
        primeiro(&ItemLoja::descricao);
        primeiro(&ItemLoja::icone);
        primeiro(&ItemLoja::fundo);
        std::string outros;
        int capas = 0;
        const auto capa = [&n, &capas](const std::string &s) { if(!s.empty() && n.capas.find(s) == std::string::npos) { n.capas += (n.capas.empty() ? "" : "\n") + s; ++capas; } };
        for(int k : v) {
            const ItemLoja &q = a.arquivos[k];
            if(q.tipo > ItemDemo) break;
            if(k != v[0]) {
                n.nota = std::max(n.nota, q.nota);
                n.downloads = std::max(n.downloads, q.downloads);
                if(q.data > n.data) n.data = q.data;
                if(f[k].chave != x.chave) outros += " " + f[k].limpo;
            }
            // A capa de outra região serve quando a da escolhida não existe mais.
            if(capas < 6) {
                capa(CapaDaLoja(q.conteudo));
                martini::Ficha b;
                if(!q.caseiro && AcharNaBase(base, q.titulo_id, b)) capa(CapasDoCodigo(q.titulo_id));
            }
        }
        if(!n.caseiro) n.genero = n.tipo == ItemDemo ? kGeneroDemo : kGeneroPs3;
        n.busca = ParaBusca(n.nome + outros + " " + n.autor + " " + n.genero + " " + n.descricao);
        ordem.push_back(ParaBusca(n.nome));
        a.jogos.push_back(ItemLoja());
        std::swap(a.jogos.back(), n);
        a.de.push_back(std::vector<int>());
        a.de.back().swap(v);
    }
    // Por nome, uma vez só, aqui na tarefa.
    std::vector<int> q;
    for(std::size_t i = 0; i < ordem.size(); ++i) q.push_back(int(i));
    std::stable_sort(q.begin(), q.end(), [&ordem](int x, int y) { return ordem[x] < ordem[y]; });
    std::vector<ItemLoja> jogos(q.size());
    std::vector<std::vector<int> > de(q.size());
    for(std::size_t i = 0; i < q.size(); ++i) { std::swap(jogos[i], a.jogos[q[i]]); de[i].swap(a.de[q[i]]); }
    a.jogos.swap(jogos);
    a.de.swap(de);
}

std::vector<ItemLoja> ExtrasDoCodigo(const Acervo &a, const std::string &codigo) {
    std::vector<ItemLoja> r;
    if(!codigo.empty()) for(const ItemLoja &it : a.arquivos) if(it.titulo_id == codigo && it.tipo > ItemDemo) r.push_back(it);
    return r;
}

void Ordenar(std::vector<int> &q, const std::vector<ItemLoja> &a, int ordem) {
    std::stable_sort(q.begin(), q.end(), [&a, ordem](int i, int j) {
        const ItemLoja &x = a[i], &y = a[j];
        if(ordem == MelhorNota && x.nota != y.nota) return x.nota > y.nota;
        if(ordem == PiorNota && x.nota != y.nota) return x.nota && (!y.nota || x.nota < y.nota);
        if(ordem <= MaisBaixados && x.downloads != y.downloads) return x.downloads > y.downloads;
        if(ordem == MenosBaixados && x.downloads != y.downloads) return x.downloads && (!y.downloads || x.downloads < y.downloads);
        if(ordem == Novidades && x.data != y.data) return x.data > y.data;
        if(ordem == Menores && x.tamanho != y.tamanho) return x.tamanho && (!y.tamanho || x.tamanho < y.tamanho);
        if(ordem == Maiores && x.tamanho != y.tamanho) return x.tamanho > y.tamanho;
        return i < j;
    });
}

bool CasaBusca(const ItemLoja &it, const std::string &busca) {
    const std::string onde = it.busca.empty() ? ParaBusca(it.nome + " " + it.autor + " " + it.genero + " " + it.descricao) : it.busca, b = ParaBusca(busca);
    for(std::size_t i = 0; i < b.size();) {
        const std::size_t f = std::min(b.size(), b.find(' ', i));
        if(f > i && onde.find(b.substr(i, f - i)) == std::string::npos) return false;
        i = f + 1;
    }
    return true;
}

// --- Ficha da loja oficial ---
std::string EnderecoDaFicha(const std::string &c) {
    if(c.size() != 36 || c[6] != '-' || c.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_") != std::string::npos) return "";
    // A primeira letra é a região de quem publicou, e cada loja só conhece a sua.
    const char *loja = c[0] == 'U' || c[0] == 'I' ? "US/en" : c[0] == 'E' ? "GB/en" : c[0] == 'J' ? "JP/ja" : c[0] == 'H' ? "HK/en" : c[0] == 'K' ? "KR/ko" : 0;
    return loja ? std::string("https://store.playstation.com/store/api/chihiro/00_09_000/container/") + loja + "/19/" + c : "";
}
std::string CapaDaLoja(const std::string &c) { const std::string e = EnderecoDaFicha(c); return e.empty() ? e : e + "/image?w=256&h=256"; }

namespace {
// O texto vem em HTML: as marcas saem, e <br> vira espaço.
std::string SemHtml(const std::string &s) {
    std::string r;
    for(std::size_t i = 0; i < s.size() && r.size() < 1800; ++i) {
        char c = s[i];
        if(c == '<') { const std::size_t f = s.find('>', i); if(f == std::string::npos) break; i = f; c = ' '; }
        else if(c == '&') {
            static const char *e[][2] = {{"&amp;", "&"}, {"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""}, {"&#39;", "'"}, {"&apos;", "'"}, {"&nbsp;", " "}, {"&reg;", "\xC2\xAE"}, {"&trade;", "\xE2\x84\xA2"}};
            bool achou = false;
            for(const auto &x : e) { const std::string n = x[0]; if(s.compare(i, n.size(), n) == 0) { r += x[1]; i += n.size() - 1; achou = true; break; } }
            if(achou) continue;
        }
        if((unsigned char)c < ' ') c = ' ';
        if(c == ' ' && (r.empty() || r[r.size() - 1] == ' ')) continue;
        r += c;
    }
    while(!r.empty() && (unsigned char)r[r.size() - 1] >= 0x80 && r.size() >= 1800) r.erase(r.size() - 1);  // não corta uma letra ao meio
    return Aparar(r);
}
bool DaPlayStation(const std::string &u) { return EhHttp(u) && TerminaCom(ServidorDe(u), ".playstation.net"); }
}

bool LerFichaDaLoja(const std::string &s, FichaDaLoja &f) {
    Json j;
    std::string e;
    f = FichaDaLoja();
    if(!Json::Ler(s, j, e) || !j.EhObjeto()) return false;
    f.descricao = SemHtml(j["long_desc"].Str());
    f.editora = SemHtml(j["provider_name"].Str());
    f.data = j["release_date"].Str().substr(0, 10);
    static const char *generos[][2] = {{"action", "Ação"}, {"adventure", "Aventura"}, {"arcade", "Arcade"}, {"racing", "Corrida"}, {"driving/racing", "Corrida"}, {"fighting", "Luta"}, {"strategy", "Estratégia"}, {"sports", "Esporte"}, {"shooter", "Tiro"},
        {"puzzle", "Quebra-cabeça"}, {"role playing games", "RPG"}, {"role-playing games", "RPG"}, {"role playing game", "RPG"}, {"horror", "Terror"}, {"simulation", "Simulação"}, {"family", "Família"}, {"music/rhythm", "Música"}, {"platformer", "Plataforma"}, {"casual", "Casual"}, {"fitness", "Exercício"}, {"party", "Festa"}};
    for(const Json &g : j["metadata"]["genre"]["values"].Itens()) {
        std::string n = g.Str();
        for(const auto &x : generos) if(ParaBusca(n) == x[0]) { n = x[1]; break; }
        if(!n.empty() && f.generos.size() < 60) f.generos += (f.generos.empty() ? "" : ", ") + n;
    }
    for(const Json &i : j["images"].Itens()) if(i["type"].Num() == 12 && DaPlayStation(i["url"].Str())) f.fundo = i["url"].Str();
    for(const Json &p : j["promomedia"].Itens()) for(const Json &m : p["materials"].Itens()) for(const Json &u : m["urls"].Itens()) {
        const std::uint64_t t = u["type"].Num();  // 25 e 26 são imagens; 28 é vídeo
        const std::string x = u["url"].Str();
        if((t == 25 || t == 26) && DaPlayStation(x) && f.capturas.size() < 10 && std::find(f.capturas.begin(), f.capturas.end(), x) == f.capturas.end()) f.capturas.push_back(x);
    }
    return true;
}

std::string EscreverFicha(const FichaDaLoja &f) {
    Json j = Json::NovoObjeto(), c = Json::NovaLista();
    j.Por("descricao", f.descricao); j.Por("generos", f.generos); j.Por("editora", f.editora); j.Por("data", f.data); j.Por("fundo", f.fundo);
    for(const std::string &x : f.capturas) c.Juntar(x);
    j.Por("capturas", c);
    return j.Escrever();
}
bool LerFicha(const std::string &s, FichaDaLoja &f) {
    Json j;
    std::string e;
    f = FichaDaLoja();
    if(!Json::Ler(s, j, e) || !j.EhObjeto()) return false;
    f.descricao = j["descricao"].Str(); f.generos = j["generos"].Str(); f.editora = j["editora"].Str(); f.data = j["data"].Str(); f.fundo = j["fundo"].Str();
    for(const Json &x : j["capturas"].Itens()) f.capturas.push_back(x.Str());
    return true;
}

// --- Atualizações ---
std::string EnderecoDasAtualizacoes(const std::string &c) {
    return CodigoDeJogo(c) ? "https://a0.ww.np.dl.playstation.net/tpl/np/" + c + "/" + c + "-ver.xml" : "";
}

bool LerAtualizacoes(const std::string &x, const std::string &codigo, std::vector<ItemLoja> &saida) {
    saida.clear();
    if(x.find("titleid=\"" + codigo + "\"") == std::string::npos) return false;
    for(std::size_t i = 0; saida.size() < 40 && (i = x.find("<package ", i)) != std::string::npos;) {
        const std::size_t f = std::min(x.size(), x.find('>', i));
        const std::string l = x.substr(i, f - i);
        i = f;
        const auto campo = [&l](const std::string &n) {
            const std::size_t a = l.find(" " + n + "=\""), b = a == std::string::npos ? a : a + n.size() + 3, c = b == std::string::npos ? b : l.find('"', b);
            return c == std::string::npos ? std::string() : l.substr(b, c - b);
        };
        ItemLoja it;
        it.url = campo("url");
        it.sha1 = Minusculas(campo("sha1sum"));
        it.versao = it.versaoApp = campo("version");
        if(!DaPlayStation(it.url) || it.versao.empty() || it.sha1.size() != 40 || it.sha1.find_first_not_of("0123456789abcdef") != std::string::npos) continue;
        it.arquivo = NomeDoArquivo(it.url);
        if(Extensao(it.arquivo) != "pkg") continue;
        it.tamanho = strtoull(campo("size").c_str(), 0, 10);
        it.nome = "Atualização " + it.versao;
        it.titulo_id = codigo;
        it.tipo = ItemAtualizacao;
        std::string v = campo("ps3_system_ver");  // "03.0000"
        if(v.size() >= 5 && v[2] == '.') it.descricao = "Pede o firmware " + v.substr(v[0] == '0', v[0] == '0' ? 4 : 5) + " ou mais novo";
        saida.push_back(it);
    }
    std::stable_sort(saida.begin(), saida.end(), [](const ItemLoja &a, const ItemLoja &b) { return a.versao < b.versao; });
    return true;
}

}
