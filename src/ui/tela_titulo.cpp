// Página de um título (capa, banner, informações, tempo de jogo, troféus e, na loja, versões, complementos e
// atualizações) e a aba Troféus.
#include "telas.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "../core/formatos.hpp"
#include "../core/texto.hpp"
#include "../ps3/console.hpp"

namespace martini {
namespace {

enum { PgFechada, PgJogo, PgLoja, PgConjunto };
enum Secao { SeVisao, SeVersoes, SeExtras, SeAtual, SeTotal };  // da página de um jogo da loja
const char *const kSecoesDaLoja[] = {"Visão geral", "Versões", "Complementos", "Atualizações"};
const int kCapturas = 4;
struct Pagina_ {
    Pagina_() : tipo(PgFechada), temTrofeus(false), junto(false), filtro(0), foco(0), rola(0), fichaEm(0), secao(SeVisao), ampliada(-1), quer(false), visto(0), ficha(PedidoSemDados), oficiais(PedidoSemDados) {}
    int tipo;
    Jogo jogo;
    ItemLoja item;
    Conjunto trofeus;
    bool temTrofeus, junto;  // junto: instala sem internet
    std::string aqui;        // versão instalada do item da loja, revista a cada quadro
    std::string codigo, versao, nome;
    int filtro, foco;        // filtro dos troféus: 0 todos, 1 conquistados, 2 faltam
    float rola;
    u64 fichaEm;             // última procura do PARAM.SFO do pacote remoto
    // Só na página da loja. |foco| -1 é o botão principal; daí em diante, uma captura ou uma linha da lista.
    int secao, ampliada;     // ampliada: captura em tela cheia
    bool quer;               // manda ler o acervo, se ele ainda não foi lido
    const Acervo *visto;     // o acervo em que já procurou
    std::vector<ItemLoja> listas[SeTotal];
    EstadoPedido ficha, oficiais;
    FichaDaLoja dados;
};
Pagina_ p;

int g_foco = 0;
float g_rola = 0;

std::vector<int> Visiveis() {
    std::vector<int> r;
    if(p.temTrofeus) for(std::size_t i = 0; i < p.trofeus.itens.size(); ++i) if(!p.filtro || p.trofeus.itens[i].tem == (p.filtro == 1)) r.push_back(int(i));
    return r;
}

void Abrir_(int tipo) {
    p.tipo = tipo;
    p.filtro = 0;
    p.foco = tipo == PgLoja ? -1 : 0;
    p.rola = 0;
    p.fichaEm = 0;
    Escurecer();
}

// Capas e informações que só existem dentro do pacote chegam depois, junto com a capa.
void VerFichaDoPacote() {
    if(p.tipo != PgLoja || !p.nome.empty() || Milis() - p.fichaEm < 1000) return;
    p.fichaEm = Milis();
    std::string d;
    Sfo s;
    if(!LerArquivo(FichaGuardada(p.item.url), d, 64 * 1024) || !LerSfo(d.data(), d.size(), s)) return;
    p.nome = Aparar(s["TITLE"]);
    for(char &c : p.nome) if(c == '\n') c = ' ';
    if(p.nome.empty()) p.nome = p.item.nome;
    if(p.codigo.empty()) p.codigo = s["TITLE_ID"];
    if(p.versao.empty()) p.versao = s["APP_VER"].empty() ? s["VERSION"] : s["APP_VER"];
}

std::string Data(u64 s) {
    if(!s) return "";
    // Dias desde 1970 para o calendário, no fuso do console.
    const s64 dias = s64(s + MinutosDoFuso() * 60) / 86400 + 719468;
    const s64 era = dias / 146097, d = dias - era * 146097, a = (d - d / 1460 + d / 36524 - d / 146096) / 365, dd = d - (365 * a + a / 4 - a / 100), m = (5 * dd + 2) / 153;
    char t[16];
    snprintf(t, sizeof t, "%02d/%02d/%04d", int(dd - (153 * m + 2) / 5 + 1), int(m < 10 ? m + 3 : m - 9), int(a + era * 400 + (m >= 10)));
    return t;
}

// Bolinha com a cor do troféu e a contagem, para cada grau. Devolve o x do fim.
float Graus(const Conjunto &c, float x, float y, float alfa) {
    for(int g = Platina; g >= Bronze; --g) {
        if(!c.Total(g)) continue;
        char t[16];
        snprintf(t, sizeof t, "%d/%d", c.Ganhos(g), c.Total(g));
        RetRedondo(x, y + 5, 12, 12, 6, ComAlfa(kGraus[g], alfa));
        x += 18 + Texto(FPequena, x + 18, y, t, ComAlfa(kTexto2, alfa)) + 18;
    }
    return x;
}

void Cartao(float x, float y, float w, const std::string &rotulo, const std::string &valor) {
    Vidro(x, y, w, 74, 14);
    Texto(FPequena, x + 16, y + 10, rotulo, kTexto2, w - 28);
    Texto(FBotao, x + 16, y + 36, valor, kTexto, w - 28);
}

const Transferencia *NaFilaDe(const std::vector<Transferencia> &f, const std::string &url) {
    for(const Transferencia &t : f) if(t.item.url == url && t.estado <= Instalando) return &t;
    return 0;
}

// --- Página de um jogo da loja ---
std::string Regiao(const std::string &id) {
    if(!CodigoDeJogo(id)) return "";
    switch(id[2]) { case 'E': return "Europa"; case 'U': return "Estados Unidos"; case 'J': return "Japão"; case 'K': return "Coreia"; case 'A': case 'H': return "Ásia"; default: return ""; }
}
std::string Juntas(const std::vector<std::string> &v) { std::string r; for(const std::string &s : v) if(!s.empty()) r += (r.empty() ? "" : "   ") + s; return r; }
std::string VersaoDe(const ItemLoja &it) { return !it.versaoApp.empty() ? it.versaoApp : it.versao; }
// O que distingue um arquivo dos outros do mesmo jogo.
std::string DetalheDe(const ItemLoja &it, bool curto = false) {
    const std::string v = VersaoDe(it);
    return Juntas({Regiao(it.titulo_id), it.titulo_id, v.empty() ? "" : "Versão " + v, it.tamanho ? TamanhoLegivel(it.tamanho) : "", curto ? "" : it.loja, curto || it.tipo != ItemAtualizacao ? "" : it.descricao});
}
u64 Soma(const std::vector<ItemLoja> &v) { u64 t = 0; for(const ItemLoja &i : v) t += i.tamanho; return t; }
// O item aberto é um complemento ou uma atualização, e não o jogo: o botão principal é dele.
bool Avulso() { return !p.item.url.empty() && (p.item.tipo == ItemDlc || p.item.tipo == ItemAtualizacao); }
// O que "Baixar todos" leva: só os do mesmo código do jogo, porque os de outra região vão para outra pasta e não servem nele, e só as
// atualizações que faltam. Se nenhum é deste código, só vale quando todos são de um código só.
std::vector<int> Lote(int s) {
    std::vector<int> r;
    if(s != SeExtras && s != SeAtual) return r;
    const std::vector<ItemLoja> &l = p.listas[s];
    const bool tem = std::any_of(l.begin(), l.end(), [](const ItemLoja &i) { return i.titulo_id == p.codigo; });
    if(!tem && std::any_of(l.begin(), l.end(), [&l](const ItemLoja &i) { return i.titulo_id != l[0].titulo_id; })) return r;
    const std::string aqui = s == SeAtual ? VersaoAqui(p.codigo) : "";
    for(std::size_t i = 0; i < l.size(); ++i) if((!tem || l[i].titulo_id == p.codigo) && (aqui.empty() || aqui == "?" || VersaoDe(l[i]) > aqui)) r.push_back(int(i));
    return r;
}
bool TemTodos(int s) { return Lote(s).size() > 1; }
int Capturas() { return std::min(kCapturas, int(p.dados.capturas.size())); }
int Focaveis() { return p.secao == SeVisao ? Capturas() : int(p.listas[p.secao].size()) + TemTodos(p.secao); }
bool Existe_(int s) { return s == SeVisao || p.listas[s].size() > (s == SeVersoes ? 1 : 0) || (s == SeAtual && p.oficiais == PedidoEmCurso); }

void Separar(const std::vector<ItemLoja> &arquivos) {
    for(std::vector<ItemLoja> &l : p.listas) l.clear();
    for(const ItemLoja &i : arquivos) p.listas[i.tipo == ItemDlc ? SeExtras : i.tipo == ItemAtualizacao ? SeAtual : SeVersoes].push_back(i);
    if(p.listas[SeVersoes].empty() && !p.item.url.empty()) p.listas[SeVersoes].push_back(p.item);
    p.ficha = p.oficiais = PedidoEmCurso;
}
// O código que está no console: o jogo pode ter sido instalado pela versão de outra região.
void AcharNoConsole() {
    p.aqui = VersaoAqui(p.item.titulo_id);
    p.codigo = p.item.titulo_id;
    if(p.item.caseiro || JogoPeloCodigo(p.codigo)) return;
    for(const ItemLoja &i : p.listas[SeVersoes]) if(i.tipo == ItemJogo && JogoPeloCodigo(i.titulo_id)) { p.codigo = i.titulo_id; p.aqui = VersaoAqui(i.titulo_id); return; }
}
const Jogo *DoConsole() { return Avulso() ? 0 : JogoPeloCodigo(p.codigo); }

// Chamado a cada quadro: traz o que faltava do acervo, a ficha da loja oficial e as atualizações.
void Completar() {
    const Acervo *a = AcervoAtual(p.quer);
    if(a && a != p.visto) {
        p.visto = a;
        if(p.listas[SeVersoes].size() < 2 && p.listas[SeExtras].empty() && p.listas[SeAtual].empty()) {
            int achou = -1;
            for(std::size_t i = 0; achou < 0 && i < a->jogos.size(); ++i) for(int k : a->de[i]) {
                const ItemLoja &f = a->arquivos[k];
                if(p.item.url.empty() ? !f.titulo_id.empty() && f.titulo_id == p.item.titulo_id : f.url == p.item.url) { achou = int(i); break; }
            }
            std::vector<ItemLoja> l;
            if(achou >= 0) {
                for(int k : a->de[achou]) l.push_back(a->arquivos[k]);
                const std::string nome = p.item.nome, id = p.item.titulo_id;
                const bool doConsole = p.item.url.empty();
                if(doConsole) p.item = a->jogos[achou]; else { p.item.capas = a->jogos[achou].capas; if(p.item.conteudo.empty()) p.item.conteudo = a->jogos[achou].conteudo; }
                if(doConsole) { p.item.nome = nome; p.item.titulo_id = id; }
            } else l = ExtrasDoCodigo(*a, p.item.titulo_id);
            if(!l.empty()) Separar(l);
        }
    }
    AcharNoConsole();
    if(p.ficha == PedidoEmCurso) {
        std::string c = p.item.conteudo;
        int n = !c.empty();
        for(const ItemLoja &i : p.listas[SeVersoes]) if(!i.conteudo.empty() && n < 4 && c.find(i.conteudo) == std::string::npos) { c += (c.empty() ? "" : "\n") + i.conteudo; ++n; }
        p.ficha = PedirFicha(c, p.dados);
    }
    if(p.oficiais == PedidoEmCurso) {
        std::vector<ItemLoja> v;
        p.oficiais = p.item.caseiro ? PedidoSemDados : PedirAtualizacoes(p.codigo, v);
        if(p.oficiais == PedidoPronto) {
            for(ItemLoja &i : v) i.nome = p.item.nome + ", atualização " + i.versao;
            // As da lista oficial, que vêm conferidas, no lugar das iguais das outras lojas. Depois, da mais antiga para a mais nova.
            for(const ItemLoja &i : p.listas[SeAtual]) if(std::none_of(v.begin(), v.end(), [&i](const ItemLoja &o) { return o.arquivo == i.arquivo || (o.titulo_id == i.titulo_id && VersaoDe(o) == VersaoDe(i)); })) v.push_back(i);
            std::stable_sort(v.begin(), v.end(), [](const ItemLoja &a, const ItemLoja &b) { return VersaoDe(a) < VersaoDe(b); });
            p.listas[SeAtual].swap(v);
        }
    }
    if(!Existe_(p.secao)) { p.secao = SeVisao; p.foco = -1; }
    p.foco = std::min(p.foco, Focaveis() - 1);
}

void PorTodos(const std::vector<ItemLoja> &v) {
    int n = 0;
    std::string erro, e;
    // Na ordem da lista: uma atualização pode depender da anterior.
    for(const ItemLoja &i : v) if(Enfileirar(i, e)) ++n; else erro = e;
    char t[48];
    snprintf(t, sizeof t, n == 1 ? "%d arquivo na fila" : "%d arquivos na fila", n);
    if(n) Recado(t); else Recado(erro, true);
}
const std::size_t kNoLote = 100;  // a fila é desenhada inteira a cada quadro
void BaixarTodos() {
    const std::vector<Transferencia> fila = Fila();
    std::vector<ItemLoja> v;
    std::size_t faltam = 0;
    for(int k : Lote(p.secao)) {
        const ItemLoja &i = p.listas[p.secao][k];
        if(std::any_of(fila.begin(), fila.end(), [&i](const Transferencia &t) { return t.item.url == i.url && t.estado <= Concluido; })) continue;
        ++faltam;
        if(v.size() < kNoLote) v.push_back(i);
    }
    if(v.empty()) { Recado("Todos já estão na fila"); return; }
    std::string texto = Soma(v) ? "São " + TamanhoLegivel(Soma(v)) + ". Eles entram na fila de Downloads." : "Eles entram na fila de Downloads.";
    if(faltam > v.size()) texto += " Dos " + Numeral(faltam) + " que faltam, vão os " + Numeral(v.size()) + " primeiros; depois, repita para os outros.";
    std::vector<Opcao> op;
    op.push_back(Opcao{"Baixar", [v]() { PorTodos(v); }, false});
    op.push_back(Opcao{"Agora não", std::function<void()>(), false});
    AbrirMenu("Baixar " + Numeral(v.size()) + (v.size() == 1 ? " arquivo?" : " arquivos?"), texto, op);
}
void EscolherVersao() {
    std::vector<Opcao> op;
    for(const ItemLoja &i : p.listas[SeVersoes]) op.push_back(Opcao{(i.tipo == ItemDemo ? "Demonstração   " : "") + DetalheDe(i, true), [i]() { PedirDownload(i); }, false});
    AbrirMenu("Escolha a versão", "Para jogar com os seus saves e complementos, use a versão da mesma região deles.", op);
}
void AcaoPrincipal() {
    const Jogo *j = DoConsole();
    if(j) Abrir(Jogo(*j));
    else if(Avulso()) PedirDownload(ItemLoja(p.item));
    else if(p.listas[SeVersoes].size() > 1) EscolherVersao();
    else if(!p.item.url.empty()) PedirDownload(p.item);
}
void AcaoDaLinha() {
    const std::vector<ItemLoja> &l = p.listas[p.secao];
    const int i = p.foco - TemTodos(p.secao);
    if(i < 0) BaixarTodos(); else if(i < int(l.size())) PedirDownload(ItemLoja(l[i]));
}

void OpcoesDoItem() {
    const ItemLoja it = p.item;
    std::vector<Opcao> op;
    if(p.listas[SeVersoes].size() > 1) op.push_back(Opcao{"Baixar outra versão", EscolherVersao, false});
    else if(!it.url.empty()) op.push_back(Opcao{Extensao(it.arquivo) == "pkg" ? "Baixar e instalar de novo" : "Baixar de novo", [it]() { PedirDownload(it); }, false});
    op.push_back(Opcao{"Fechar", std::function<void()>(), false});
    AbrirMenu(it.nome, p.aqui.empty() ? "" : "Você tem a versão " + p.aqui + ".", op);
}

void DesenharTrofeusDaPagina(float dt, float y) {
    const Conjunto &c = p.trofeus;
    char t[48];
    float x = kMargem + Texto(FMedia, kMargem, y, "Troféus", kTexto) + 18;
    snprintf(t, sizeof t, "%d%%", c.Porcento());
    x += Texto(FMedia, x, y, t, kOliva) + 22;
    x = Graus(c, x, y + 5, 1) + 10;
    static const char *filtros[] = {"Todos", "Conquistados", "Faltam"};
    float fx = 1280 - kMargem;
    for(int i = 2; i >= 0; --i) {
        const float w = LarguraTexto(FPequena, filtros[i]) + 28;
        fx -= w;
        if(i == p.filtro) Vidro(fx, y, w, 32, 16, 1);
        Texto(FPequena, fx + 14, y + 4, filtros[i], i == p.filtro ? kTexto : kTexto2);
        fx -= 6;
    }
    Barra(kMargem, y + 44, 1280 - 2 * kMargem, c.Porcento() / 100.0f, kOliva);

    const std::vector<int> v = Visiveis();
    const float topo = y + 64, passo = 80, larg = 573;
    if(v.empty()) { Texto(FCorpo, kMargem, topo + 14, p.filtro == 1 ? "Nenhum conquistado ainda." : "Todos conquistados.", kTexto2); return; }
    const int linhas = (int(v.size()) + 1) / 2;
    p.rola = Aproximar(p.rola, std::max(0.0f, std::min((p.foco / 2 - 1) * passo, linhas * passo - (650 - topo))), dt, 15);
    for(std::size_t k = 0; k < v.size(); ++k) {
        const Trofeu &q = c.itens[v[k]];
        const float px = kMargem + (k % 2) * (larg + 14), py = topo + (k / 2) * passo - p.rola;
        if(py < topo - passo || py > 720) continue;
        const float a = py < topo ? std::max(0.0f, 1 - (topo - py) / 40) : 1;
        const bool f = int(k) == p.foco, segredo = q.oculto && !q.tem;
        LinhaDeVidro(px, py, larg, 72, 14, f, a);
        snprintf(t, sizeof t, "/TROP%03d.PNG", q.id);
        Capa *arte = segredo ? 0 : PedirCapa(c.pasta + t);
        if(arte && arte->pronta) Imagem(arte->arte, px + 11, py + 11, 50, 50, ComAlfa(kTexto, a * (q.tem ? 1 : 0.3f)));
        else RetRedondo(px + 11, py + 11, 50, 50, 6, ComAlfa(kVidroForte, a));
        RetRedondo(px + 74, py + 17, 12, 12, 6, ComAlfa(kGraus[q.grau], a));
        const std::string quando = q.tem ? (q.quando ? Data(q.quando) : "Conquistado") : "";
        const float wq = quando.empty() ? 0 : LarguraTexto(FPequena, quando) + 12;
        if(wq > 0) Texto(FPequena, px + larg - 4 - wq, py + 11, quando, ComAlfa(kOliva, a));
        Texto(FCorpo, px + 94, py + 9, segredo ? "Troféu oculto" : q.nome.empty() ? "Sem nome" : q.nome, ComAlfa(q.tem ? kTexto : kTexto2, a), larg - 110 - wq);
        Texto(FPequena, px + 74, py + 40, segredo ? "Continue jogando para descobrir." : q.detalhe, ComAlfa(q.tem ? kTexto2 : kTexto3, a), larg - 88);
    }
}

}

// --- O que as outras telas usam ---
const Jogo *JogoPeloCodigo(const std::string &id) {
    if(!id.empty()) for(const Jogo &j : g.jogos) if(j.id == id) return &j;
    return 0;
}
std::string VersaoAqui(const std::string &id) {
    if(id == MARTINI_ID) return MARTINI_VERSAO;
    if(!id.empty()) for(const Jogo &j : g.jogos) if(j.id == id && j.Instalado()) return j.versao.empty() ? "?" : j.versao;
    return "";
}
const Conjunto *TrofeusDe(const Jogo &j) {
    if(!j.trofeus.empty()) for(const Conjunto &c : g.trofeus) if(c.codigo == j.trofeus) return &c;
    return 0;
}
Uso UsoDe(const Jogo &j) { const Usos::const_iterator i = g_usos.find(j.Chave()); return i == g_usos.end() ? Uso() : i->second; }
std::string ResumoDe(const std::string &id) { Ficha f; return FichaDoCodigo(id, f) ? ResumoDaFicha(f) : ""; }

Arte CapaDe(const Jogo &j) {
    // A caixa do jogo preenche o quadrado; até ela chegar, ou sem ela, vale o ícone que já está no console.
    std::string s;
    const auto por = [&s](const std::string &l) { if(!l.empty()) s += (s.empty() ? "" : "\n") + l; };
    const std::string caixas = CapasDoCodigo(j.id);
    for(std::size_t i = 0; i < caixas.size();) {
        const std::size_t f = std::min(caixas.size(), caixas.find('\n', i));
        por("melhor:" + caixas.substr(i, f - i));
        i = f + 1;
    }
    por(j.icone);
    const Conjunto *c = TrofeusDe(j);
    if(c) por(c->pasta + "/ICON0.PNG");
    return Arte(s, j.iconePos, j.iconeTam);
}
Arte FundoDe(const Jogo &j) { return Arte(j.fundo, j.fundoPos, j.fundoTam); }

namespace {
bool TemImagemDentro(const ItemLoja &it) { const std::string x = Extensao(it.arquivo); return EhHttp(it.url) && (x == "pkg" || x == "iso"); }
}
Arte CapaDe(const ItemLoja &it) {
    if(it.pasta) return Arte(it.icone, 0, 0);
    const Jogo *j = JogoPeloCodigo(it.titulo_id);
    Arte a = j ? CapaDe(*j) : Arte();
    const auto por = [&a](const std::string &s) { if(!s.empty()) a.fonte += (a.fonte.empty() ? "" : "\n") + s; };
    // Se um lugar falha, vale o seguinte: os das listas, os da loja oficial, os do código, e o ícone de dentro do pacote.
    if(!it.capas.empty()) por(it.capas);
    else { por(it.icone); por(CapaDaLoja(it.conteudo)); if(!j) por(CapasDoCodigo(it.titulo_id)); }
    if(TemImagemDentro(it)) por("icone:" + it.url);
    return a;
}
Arte FundoDe(const ItemLoja &it) {
    const Jogo *j = JogoPeloCodigo(it.titulo_id);
    if(j && !j->fundo.empty()) return FundoDe(*j);
    std::string s = it.fundo;
    if(TemImagemDentro(it)) s += (s.empty() ? "" : "\n") + ("fundo:" + it.url);
    return Arte(s, 0, 0);
}
Capa *Pedir(const Arte &a) { return PedirCapa(a.fonte, a.pos, a.tam); }

void CenaComBanner(const std::string &chave, const Arte &capa, const Arte &fundo, void (*sombra)(), float dt) {
    static std::string atual;
    static float parado = 0, troca = 1;
    if(chave != atual) { atual = chave; parado = troca = 0; }
    parado += dt;
    troca = Aproximar(troca, 1, dt, 6);
    // Embaixo, a própria capa ampliada e fora de foco: é o banner de quem não tem um.
    Capa *c = Pedir(capa);
    // Só depois de parar no título: passar correndo pela fileira não lê fundos à toa.
    float o = 0;
    const Textura *t = parado > 0.35f && !fundo.fonte.empty() ? PedirFundo(fundo.fonte, fundo.pos, fundo.tam, o) : 0;
    const u32 halo = c && c->pronta ? ComAlfa(kTexto, 0.55f * c->entrada * (0.4f + 0.6f * troca)) : 0, banner = t ? ComAlfa(kTexto, o) : 0;
    // Só refaz a cena quando muda algo que aparece: parada, ela é uma imagem pronta.
    u32 estado = 5381;
    for(char q : chave) estado = estado * 33 + (unsigned char)q;
    for(const u32 v : {halo & 0xFF, banner & 0xFF, halo ? c->halo.rsx : 0, banner ? t->rsx : 0}) estado = (estado ^ v) * 16777619u;
    if(!ComecarCena(true, estado)) return;
    if((banner & 0xFF) < 0xFF) {
        LuzesDeFundo(0);
        if(halo) Imagem(c->halo, -80, -60, 1440, 840, halo);
    }
    if(banner) Imagem(*t, 0, 0, 1280, 720, banner);
    sombra();
    TerminarCena();
}

// --- Página ---
namespace {
Arte CapaDaPagina() { return p.tipo == PgJogo ? CapaDe(p.jogo) : p.tipo == PgLoja ? CapaDe(p.item) : Arte(p.trofeus.pasta + "/ICON0.PNG", 0, 0); }
}
void AbrirTitulo(const Jogo &j) {
    p = Pagina_();
    p.jogo = j;
    p.nome = j.nome;
    p.codigo = j.id;
    p.versao = j.versao;
    const Conjunto *c = TrofeusDe(j);
    if(c) { p.trofeus = *c; p.temTrofeus = true; }
    Abrir_(PgJogo);
}
void AbrirTitulo(const ItemLoja &it, const std::vector<ItemLoja> &arquivos) {
    p = Pagina_();
    p.item = it;
    p.codigo = it.titulo_id;
    p.versao = it.versao;
    p.aqui = VersaoAqui(p.codigo);
    p.junto = VemJunto(it);
    Separar(arquivos);
    Abrir_(PgLoja);
}
void AbrirExtras(const Jogo &j) {
    ItemLoja it;
    Ficha f;  // o nome do arquivo pode ser só o código
    it.nome = j.nome == j.id && FichaDoCodigo(j.id, f) && !f.nome.empty() ? f.nome : j.nome;
    it.titulo_id = j.id;
    AbrirTitulo(it);
    p.quer = true;
    p.secao = SeAtual;
}
void AbrirTitulo(const Conjunto &c) {
    for(const Jogo &j : g.jogos) if(j.trofeus == c.codigo) { AbrirTitulo(Jogo(j)); return; }
    p = Pagina_();
    p.trofeus = c;
    p.temTrofeus = true;
    p.nome = c.nome;
    Abrir_(PgConjunto);
}
bool TituloAberto() { return p.tipo != PgFechada; }

u32 PosicaoDoTitulo() { return Juntar(Juntar(Juntar(p.tipo, p.filtro), p.foco), Juntar(p.secao, p.ampliada)); }
u32 PosicaoDosTrofeus() { return g_foco; }
namespace {
void TratarPaginaDaLoja(u32 b) {
    const int n = Focaveis();
    if(p.ampliada >= 0) {
        if((b & BEsq) && p.ampliada > 0) p.foco = --p.ampliada;
        if((b & BDir) && p.ampliada + 1 < Capturas()) p.foco = ++p.ampliada;
        if(b & (BO | BX)) p.ampliada = -1;
        return;
    }
    if(b & BO) { p.tipo = PgFechada; Escurecer(); return; }
    if(b & (BL1 | BR1)) {
        int s = p.secao;
        do s += b & BR1 ? 1 : -1; while(s > SeVisao && s < SeTotal && !Existe_(s));
        if(s < 0 || s >= SeTotal || s == p.secao) return;
        p.secao = s;
        p.foco = -1;
        p.rola = 0;
        if(s != SeVisao && Focaveis()) p.foco = 0;
        return;
    }
    const bool galeria = p.secao == SeVisao;
    if(p.foco < 0) { if((b & BBaixo) && n) p.foco = 0; }
    else {
        if(galeria && (b & BEsq) && p.foco % 2) --p.foco;
        if(galeria && (b & BDir) && !(p.foco % 2) && p.foco + 1 < n) ++p.foco;
        if(b & BCima) p.foco = galeria && p.foco > 1 ? p.foco - 2 : galeria ? -1 : p.foco - 1;
        else if(b & BBaixo) p.foco = galeria ? (p.foco + 2 < n ? p.foco + 2 : p.foco) : std::min(n - 1, p.foco + 1);
    }
    if(b & BX) { if(p.foco < 0) AcaoPrincipal(); else if(galeria) p.ampliada = p.foco; else AcaoDaLinha(); }
    else if((b & BTriangulo) && DoConsole()) OpcoesDoItem();
}
}
void TratarTitulo(u32 b) {
    if(p.tipo == PgLoja) { TratarPaginaDaLoja(b); return; }
    const int n = int(Visiveis().size());
    if(b & BO) { p.tipo = PgFechada; Escurecer(); return; }
    if((b & (BL1 | BR1)) && p.temTrofeus) { p.filtro = (p.filtro + (b & BR1 ? 1 : 2)) % 3; p.foco = 0; p.rola = 0; return; }
    if((b & BEsq) && p.foco % 2) --p.foco;
    if((b & BDir) && !(p.foco % 2) && p.foco + 1 < n) ++p.foco;
    if((b & BCima) && p.foco > 1) p.foco -= 2;
    if((b & BBaixo) && p.foco / 2 < (n - 1) / 2) p.foco = std::min(n - 1, p.foco + 2);
    if(p.tipo == PgJogo) {
        const Jogo j = p.jogo;
        if(b & BX) Abrir(j);
        else if(b & BTriangulo) OpcoesDoJogo(j);
        else if(b & BQuadrado) Favoritar(j);
    }
}

namespace {
Arte FundoDaLoja() {
    const Jogo *j = JogoPeloCodigo(p.codigo);
    if(j && !j->fundo.empty()) return FundoDe(*j);
    if(p.ficha == PedidoEmCurso) return Arte();  // espera um instante: a imagem dela é a melhor
    Arte a = FundoDe(p.item);
    if(!p.dados.fundo.empty()) a.fonte = p.dados.fundo + (a.fonte.empty() ? "" : "\n") + a.fonte;
    if(!p.dados.capturas.empty()) a.fonte += (a.fonte.empty() ? "" : "\n") + p.dados.capturas[0];
    return a;
}

void DesenharSecoes(float y) {
    float x = kMargem;
    for(int s = 0; s < SeTotal; ++s) {
        if(!Existe_(s)) continue;
        const std::size_t n = p.listas[s].size();
        const std::string t = kSecoesDaLoja[s] + (s != SeVisao && n ? "  " + Numeral(n) : std::string());
        const float w = LarguraTexto(FCorpo, t) + 34;
        if(s == p.secao) RetRedondo(x, y, w, 38, 19, kTexto); else Vidro(x, y, w, 38, 19);
        Texto(FCorpo, x + 17, y + (38 - AlturaLinha(FCorpo)) / 2, t, s == p.secao ? kEscuro : 0xFFFFFFD0);
        x += w + 8;
    }
}

void DesenharLista(const std::vector<Transferencia> &fila, float topo, float dt) {
    const std::vector<ItemLoja> &l = p.listas[p.secao];
    const int extra = TemTodos(p.secao), n = int(l.size()) + extra;
    const float passo = 74, larg = 1280 - 2 * kMargem;
    if(!n) { if(p.oficiais == PedidoEmCurso) Girador(640, topo + 110, g.tempo); return; }
    p.rola = Aproximar(p.rola, std::max(0.0f, std::min((p.foco - 2) * passo, n * passo - (640 - topo))), dt, 15);
    for(int k = 0; k < n; ++k) {
        const float y = topo + k * passo - p.rola;
        if(y < topo - passo || y > 720) continue;
        const float a = y < topo ? std::max(0.0f, 1 - (topo - y) / 40) : 1;
        LinhaDeVidro(kMargem, y, larg, 66, 14, k == p.foco, a);
        std::string nome, sub, fim;
        u32 cor = kTexto2;
        if(k < extra) {
            nome = p.secao == SeAtual ? "Baixar todas, na ordem certa" : "Baixar todos";
            u64 soma = 0;
            const std::vector<int> lote = Lote(p.secao);
            for(int q : lote) soma += l[q].tamanho;
            sub = Numeral(lote.size()) + " arquivos" + (soma ? "   " + TamanhoLegivel(soma) : "");
        } else {
            const ItemLoja &i = l[k - extra];
            nome = i.nome;
            sub = DetalheDe(i);
            if(i.tipo == ItemDemo) sub = "Demonstração   " + sub;
            const Transferencia *t = NaFilaDe(fila, i.url);
            const std::string aqui = i.tipo == ItemJogo || i.tipo == ItemDemo ? VersaoAqui(i.titulo_id) : "", tem = i.tipo == ItemAtualizacao ? VersaoAqui(p.codigo) : "";
            if(t) { fim = t->estado == NaFila ? "Na fila" : t->estado == Baixando ? "Baixando" : "Instalando"; if(t->estado != NaFila && t->total) fim += " " + Numeral((unsigned long)(t->feito * 100 / t->total)) + "%"; cor = kOliva; }
            else if(!aqui.empty() || (!tem.empty() && tem != "?" && !i.versao.empty() && tem >= i.versao)) { fim = i.tipo == ItemAtualizacao ? "Instalada" : "Instalado"; cor = kOliva; }
        }
        const float wf = fim.empty() ? 0 : LarguraTexto(FPequena, fim) + 20;
        Texto(FCorpo, kMargem + 22, y + 8, nome, ComAlfa(kTexto, a), larg - 44 - wf);
        Texto(FPequena, kMargem + 22, y + 36, sub, ComAlfa(kTexto2, a), larg - 44 - wf);
        if(wf > 0) Texto(FPequena, kMargem + larg - 2 - wf, y + 22, fim, ComAlfa(cor, a));
    }
}

void DesenharGaleria(float x, float y) {
    const float w = 240, h = 135, vao = 14;
    if(p.ficha == PedidoEmCurso) { Girador(x + w + vao / 2, y + 120, g.tempo); return; }
    for(int i = 0; i < Capturas(); ++i) {
        const float px = x + (i % 2) * (w + vao), py = y + (i / 2) * (h + vao);
        Capa *c = PedirMini(p.dados.capturas[i]);
        const float v = c && c->pronta ? c->entrada : 0;
        if(v < 1) Vidro(px, py, w, h, 12, 0, 1 - v);
        if(v > 0) Imagem(c->arte, px, py, w, h, ComAlfa(kTexto, v));
        if(i == p.foco && g_focoAceso) Foco(px - 4, py - 4, w + 8, h + 8, 16, g_relogio);
    }
}

void DesenharAmpliada() {
    Ret(0, 0, 1280, 720, 0x04060CF4);
    const std::string &url = p.dados.capturas[p.ampliada];
    float o = 0;
    const Textura *t = PedirFundo(url, 0, 0, o);
    Capa *c = o < 1 ? PedirMini(url) : 0;
    const float w = 1088, h = 612, x = (1280 - w) / 2, y = 34;
    if(c && c->pronta) Imagem(c->arte, x, y, w, h);
    if(t) Imagem(*t, x, y, w, h, ComAlfa(kTexto, o));
    Texto(FPequena, kMargem, 673, p.item.nome + "   " + Numeral(p.ampliada + 1) + " de " + Numeral(Capturas()), kTexto2, 700);
    Dicas({{BO, "Voltar"}});
}
}

void CenaDoTitulo(float dt) {
    const bool loja = p.tipo == PgLoja, jogo = p.tipo == PgJogo;
    CenaComBanner("titulo" + (loja ? p.item.titulo_id + p.item.url : jogo ? p.jogo.Chave() : p.trofeus.codigo), CapaDaPagina(), jogo ? FundoDe(p.jogo) : loja ? FundoDaLoja() : Arte(), []() {
        RetGradV(0, 0, 1280, 300, 0x04060CBC, 0x04060CA8);
        RetGradV(0, 300, 1280, 420, 0x04060CA8, 0x04060CF0);
    }, dt);
}

void DesenharTitulo(float dt) {
    VerFichaDoPacote();
    // Desinstalado, ou o pendrive saiu: a página não tem mais o que abrir.
    if(p.tipo == PgJogo && std::none_of(g.jogos.begin(), g.jogos.end(), [](const Jogo &j) { return j.caminho == p.jogo.caminho; })) { p.tipo = PgFechada; Escurecer(); return; }
    if(p.tipo == PgLoja) Completar();
    if(p.ampliada >= Capturas()) p.ampliada = -1;
    if(p.ampliada >= 0) { DesenharAmpliada(); return; }
    const bool loja = p.tipo == PgLoja, jogo = p.tipo == PgJogo;
    const Arte capa = CapaDaPagina();
    const std::string nome = loja ? p.item.nome : p.nome;
    DesenharCapa(Pedir(capa), kMargem, 48, 150, 150, nome, 0);
    const float x = 236, larg = 1280 - kMargem - x;
    Texto(FTitulo, x, 42, nome, kTexto, larg);
    Ficha f;
    const bool ficha = FichaDoCodigo(p.codigo, f);
    std::string sub;
    const auto por = [&sub](const std::string &s) { if(!s.empty()) sub += (sub.empty() ? "" : "   ") + s; };
    por(jogo ? NomeDoTipo(p.jogo) : loja ? (p.item.genero.empty() ? p.item.categoria : p.item.genero) : "Troféus deste usuário");
    por(p.codigo);
    if(jogo && UsoDe(p.jogo).favorito) por("Favorito");
    Texto(FCorpo, x, 88, sub, kTexto2, larg);
    // Sem dados do jogo na base, a segunda linha diz onde ele está ou de onde vem.
    const std::string daLoja = loja ? Juntas({p.dados.generos, p.dados.editora}) : "";
    const std::string resumo = !daLoja.empty() ? daLoja : ficha ? ResumoDaFicha(f) : jogo ? p.jogo.caminho : loja ? (!p.item.autor.empty() ? "Por " + p.item.autor : p.item.url.empty() ? p.item.loja : ServidorDe(p.item.url)) : "O jogo não está neste console.";
    Texto(FCorpo, x, 114, resumo, kTexto2, larg);

    const std::vector<Transferencia> fila = Fila();
    const Transferencia *t = loja ? NaFilaDe(fila, p.item.url) : 0;
    if(jogo || (loja && (DoConsole() || !p.item.url.empty()))) {
        const bool abre = jogo || DoConsole();
        std::string acao = abre ? "Abrir" : p.junto ? "Instalar" : !Avulso() && p.listas[SeVersoes].size() > 1 ? "Escolher versão" : Extensao(p.item.arquivo) == "pkg" || (Extensao(p.item.arquivo) == "zip" && !DiscoEmZip(p.item) && !p.item.titulo_id.empty()) ? "Baixar e instalar" : "Baixar";
        if(t && !abre) {
            char v[40];
            acao = t->estado == NaFila ? "Na fila" : t->estado == Baixando ? "Baixando" : "Instalando";
            if(t->estado != NaFila && t->total) { snprintf(v, sizeof v, " %d%%", int(t->feito * 100 / t->total)); acao += v; }
        }
        const float w = LarguraTexto(FBotao, acao) + 90;
        if(loja && p.foco < 0) Foco(x - 4, 146, w + 8, 56, 28, g_relogio);
        RetRedondo(x, 150, w, 48, 24, t && !abre ? kOliva : kTexto);
        DesenharBotao(BX, x + 26, 161, 26, 0x2A3144FF);
        Texto(FBotao, x + 62, 150 + (48 - AlturaLinha(FBotao)) / 2, acao, kEscuro);
        const int n = jogo ? p.jogo.nota : p.item.nota;
        if(n || (jogo && !p.jogo.Caseiro()) || (loja && !p.item.genero.empty())) {
            const float we = Etiqueta(x + w + 20, 162, n, 1, 24);
            // Homebrew com nota só pode ser um portado: a tabela o acha pelo código.
            if(n && (loja ? p.item.portado : p.jogo.Caseiro())) Texto(FPequena, x + w + 34 + we, 162, "Nota do jogo original", kTexto2);
        }
    }

    std::vector<std::pair<std::string, std::string> > c;
    const auto cartao = [&c](const std::string &r, const std::string &v) { c.push_back(std::make_pair(r, v)); };
    if(jogo) {
        const Uso u = UsoDe(p.jogo);
        char v[24];
        snprintf(v, sizeof v, u.vezes == 1 ? "%u vez" : "%u vezes", (unsigned)u.vezes);
        cartao("Tempo de jogo", TempoDeJogo(u.segundos));
        cartao("Última vez", QuandoLegivel(u.ultima, Agora()));
        cartao("Aberto", v);
        cartao("Versão", p.versao.empty() ? "Não informada" : p.versao);
        cartao(p.jogo.tamanho ? "Tamanho" : ficha && !f.idade.empty() ? "Classificação" : "Tipo", p.jogo.tamanho ? TamanhoLegivel(p.jogo.tamanho) : ficha && !f.idade.empty() ? f.idade + " anos" : NomeDoTipo(p.jogo));
    } else if(loja) {
        std::string e = Extensao(p.item.arquivo);
        for(char &q : e) if(q >= 'a' && q <= 'z') q -= 32;
        cartao("Versão", p.versao.empty() ? "Não informada" : p.versao);
        cartao("Tamanho", p.item.tamanho ? TamanhoLegivel(p.item.tamanho) : "Não informado");
        cartao(Avulso() ? "Jogo no console" : "No console", !p.aqui.empty() ? "Versão " + p.aqui : DoConsole() ? "Em disco" : "Não instalado");
        const std::string data = DataCurta(p.dados.data.empty() ? p.item.data : p.dados.data);
        if(!data.empty() || !e.empty()) cartao(data.empty() ? "Formato" : "Lançamento", data.empty() ? e : data);
        if(!p.item.loja.empty() || !p.item.url.empty()) cartao("Origem", !p.item.loja.empty() ? p.item.loja : ServidorDe(p.item.url));
    } else {
        char v[32];
        snprintf(v, sizeof v, "%d de %d", p.trofeus.Ganhos(), p.trofeus.Total());
        cartao("Conquistados", v);
        cartao("Último troféu", QuandoLegivel(p.trofeus.Ultimo(), Agora()) == "Nunca aberto" ? "Nenhum" : QuandoLegivel(p.trofeus.Ultimo(), Agora()));
    }
    if(loja) DesenharSecoes(216);
    if(!loja || p.secao == SeVisao) for(std::size_t i = 0; i < c.size(); ++i) Cartao(kMargem + i * 235, loja ? 268 : 218, 220, c[i].first, c[i].second);

    if(p.temTrofeus) DesenharTrofeusDaPagina(dt, 316);
    else if(loja && p.secao != SeVisao) DesenharLista(fila, 272, dt);
    else {
        std::string titulo, texto;
        if(loja) {
            // O texto divide a largura com as capturas; sem elas, usa a tela toda.
            const bool galeria = p.ficha == PedidoEmCurso || Capturas();
            if(galeria) DesenharGaleria(1280 - kMargem - 494, 358);
            texto = p.item.descricao.empty() ? p.dados.descricao : p.item.descricao;
            if(texto.empty() && p.ficha == PedidoEmCurso) texto = "Buscando a descrição e as imagens.";
            if(texto.empty() && ficha) texto = f.nome + (f.editora.empty() ? "." : ", publicado por " + f.editora + (f.editora[f.editora.size() - 1] == '.' ? "" : "."));
            if(!p.nome.empty() && p.nome != p.item.nome) texto = "Instala como " + p.nome + ". " + texto;
            if(p.quer && p.item.url.empty() && !Existe_(SeExtras) && !Existe_(SeAtual)) texto = std::string(!p.visto ? "Procurando nas lojas." : p.oficiais == PedidoFalhou ? "Não consegui consultar as atualizações oficiais. Confira a internet." : "Este jogo não tem atualização oficial, e nenhuma loja ligada tem complementos dele.") + " " + texto;
            if(texto.empty()) texto = p.item.arquivo.empty() ? "Nenhuma loja tem uma descrição deste jogo." : "A loja não mandou uma descrição. O arquivo é " + p.item.arquivo + ".";
            Paragrafo(FCorpo, kMargem, 356, galeria ? 630 : 1160, 10, texto, kTexto2);
        } else {
            titulo = "Troféus";
            texto = p.jogo.trofeus.empty() ? (p.jogo.tipo == TipoPs1 || p.jogo.tipo >= TipoPs1Hd ? "Jogos de PS1, PS2 e PSP não têm troféus." : "Este título não tem troféus.") : "Os troféus aparecem aqui depois da primeira vez que você jogar.";
        }
        if(!loja) { Texto(FMedia, kMargem, 316, titulo, kTexto); Paragrafo(FCorpo, kMargem, 356, 1100, 8, texto, kTexto2); }
    }
    Rodape();
    if(jogo) Texto(FPequena, kMargem, 673, ficha ? p.jogo.caminho : "", kTexto3, 420);
    std::vector<Dica> d;
    if(p.temTrofeus) d.insert(d.end(), {{BL1, ""}, {BR1, "Filtro"}});
    if(jogo) d.insert(d.end(), {{BQuadrado, "Favorito"}, {BTriangulo, "Opções"}});
    if(loja) {
        if(p.foco >= 0) d.push_back(Dica{BX, p.secao == SeVisao ? "Ampliar" : "Baixar"});
        if(Existe_(SeVersoes) || Existe_(SeExtras) || Existe_(SeAtual)) d.insert(d.end(), {{BL1, ""}, {BR1, "Seção"}});
        if(DoConsole()) d.push_back(Dica{BTriangulo, "Opções"});
    }
    d.push_back(Dica{BO, "Voltar"});
    Dicas(d);
}

// --- Aba Troféus ---
void TratarTrofeus(u32 b) {
    const int n = int(g.trofeus.size());
    if(b & BCima) { if(g_foco > 0) --g_foco; else SubirAoTopo(); }
    if((b & BBaixo) && g_foco + 1 < n) ++g_foco;
    if(b & BL1) g_foco = std::max(0, g_foco - 4);
    if(b & BR1) g_foco = std::max(0, std::min(n - 1, g_foco + 4));
    if((b & BX) && g_foco < n) AbrirTitulo(Conjunto(g.trofeus[g_foco]));
}

void DesenharTrofeus(float dt) {
    const std::vector<Conjunto> &v = g.trofeus;
    const int n = int(v.size());
    g_foco = std::min(g_foco, std::max(0, n - 1));
    if(!n) {
        if(!g.carregou) Girador(640, 330, g.tempo);
        else Vazio("Nenhum troféu ainda", "Os troféus de cada jogo aparecem aqui\ndepois da primeira vez que você jogar.", 640, 290);
    }
    const float gy = 160, passo = 104, gw = 1280 - 2 * kMargem;
    g_rola = Aproximar(g_rola, std::max(0.0f, std::min((g_foco - 2) * passo, n * passo - 470)), dt, 15);
    int ganhos[GrauTotal] = {0, 0, 0, 0};
    for(int k = 0; k < n; ++k) {
        const Conjunto &c = v[k];
        for(int i = 0; i < GrauTotal; ++i) ganhos[i] += c.Ganhos(i);
        const float y = gy + k * passo - g_rola;
        if(y < 0 || y > 720) continue;
        const float a = y < gy ? std::max(0.0f, 1 - (gy - y) / 60) : 1;
        LinhaDeVidro(kMargem, y, gw, 94, 14, k == g_foco, a);
        Miniatura(PedirCapa(c.pasta + "/ICON0.PNG"), c.nome, "", kMargem + 14, y + 13, 68, 68, a);
        char t[8];
        snprintf(t, sizeof t, "%d%%", c.Porcento());
        const float w = LarguraTexto(FMedia, t);
        Texto(FMedia, kMargem + gw - 22 - w, y + 12, t, ComAlfa(c.Porcento() == 100 ? kOliva : kTexto, a));
        Texto(FCorpo, kMargem + 102, y + 12, c.nome, ComAlfa(kTexto, a), gw - 216);
        Graus(c, kMargem + 102, y + 44, a);
        const std::string u = c.Ultimo() ? QuandoLegivel(c.Ultimo(), Agora()) : "Nenhum conquistado";
        Texto(FPequena, kMargem + gw - 22 - LarguraTexto(FPequena, u), y + 44, u, ComAlfa(kTexto2, a));
        if(a > 0.9f) Barra(kMargem + 102, y + 76, gw - 124, c.Porcento() / 100.0f, kOliva);
    }
    float x = kMargem + Texto(FTitulo, kMargem, 92, "Troféus", kTexto) + 28;
    if(n) for(int i = Platina; i >= Bronze; --i) {
        char t[12];
        snprintf(t, sizeof t, "%d", ganhos[i]);
        RetRedondo(x, 111, 14, 14, 7, kGraus[i]);
        x += 22 + Texto(FCorpo, x + 22, 104, t, kTexto2) + 22;
    }
    Rodape();
    if(n) Dicas({{BX, "Ver troféus"}});
}

}
