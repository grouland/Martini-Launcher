// Telas Jogos e Portados: os jogos de todas as lojas ligadas, com destaque, prateleiras, sistemas, ordem, filtros e busca.
#include "telas.hpp"

#include <algorithm>
#include <cstdio>
#include <map>
#include "../core/texto.hpp"

namespace martini {
namespace {

enum { SecVitrine, SecTodos, SecGenero };  // de SecGenero em diante, uma pílula por grupo: os aparelhos, os homebrews e os gêneros deles
const char kHomebrews[] = "Homebrews";     // só em Jogos: os Portados são todos homebrews
bool DoGrupo(const ItemLoja &it, const std::string &grupo) { return grupo.empty() || (grupo == kHomebrews ? it.caseiro : it.genero == grupo); }
int Peso(const std::string &grupo) {
    const char *ordem[] = {kGeneroPs3, kGeneroPs2, kGeneroPs1, kGeneroPsp, kGeneroPce, kHomebrews};
    for(int i = 0; i < 6; ++i) if(grupo == ordem[i]) return i;
    return grupo == kGeneroDemo ? 8 : 7;
}
enum { QualquerTamanho, AteDez, AteCinquenta, MaisDeCinquenta, TamanhoTotal };
const char *const kTamanhos[] = {"Qualquer tamanho", "Até 10 MB", "De 10 a 50 MB", "Mais de 50 MB"};
const char *const kOrdens[] = {"Melhor avaliados", "Pior avaliados", "Mais baixados", "Menos baixados", "Mais recentes", "Menores primeiro", "Maiores primeiro", "Por nome"};
const int kColunas = 7, kNaPrateleira = 16, kDestaques = 6;
const float kLado = 148, kPassoX = (1280 - 2 * kMargem - kLado) / (kColunas - 1), kPassoY = 240, kTopo = 206;

struct Prateleira { std::string nome; int ordem; std::vector<int> itens; };
struct Vista {
    Vista() : lado(true), soNovos(false), secao(0), foco(0), linha(0), destaque(0), ordem(MelhorNota), tamanho(QualquerTamanho), total(0), rola(0), corre(0) {}
    bool lado, soNovos;           // o controle está nas pílulas; só o que não está no console
    int secao, foco, linha, destaque, ordem, tamanho, total;  // linha 0 é a dos destaques; |destaque| 0 é o grande
    float rola, corre;            // da lista e das pílulas
    std::string busca;
    std::vector<std::pair<std::string, int> > generos;
    std::vector<int> grade, todos, destaques;
    std::vector<Prateleira> prateleiras;
    std::vector<int> coluna;      // o foco de cada prateleira
    std::vector<float> desliza;
};
Vista g_vistas[2];                // Jogos e Portados
AcervoLido g_acervo;
EstadoDoAcervo g_estado;

const std::vector<ItemLoja> &Jogos() { static const std::vector<ItemLoja> nada; return g_acervo ? g_acervo->jogos : nada; }
Vista &V() { return g_vistas[g.aba == AbaPortados]; }
int Secoes(const Vista &v) { return SecGenero + int(v.generos.size()); }
std::string NomeDaSecao(const Vista &v, int s) { return s == SecVitrine ? "Descobrir" : s == SecTodos ? "Todos" : v.generos[s - SecGenero].first; }
bool NaVitrine(const Vista &v) { return v.secao == SecVitrine && v.busca.empty(); }
int Linhas(const Vista &v) { return int(v.prateleiras.size()) + 1; }

bool Cabe(const Vista &v, const ItemLoja &it) {
    const std::uint64_t mb = it.tamanho >> 20;
    if(v.tamanho != QualquerTamanho && !it.tamanho) return false;
    if((v.tamanho == AteDez && mb >= 10) || (v.tamanho == AteCinquenta && (mb < 10 || mb >= 50)) || (v.tamanho == MaisDeCinquenta && mb < 50)) return false;
    return !v.soNovos || VersaoAqui(it.titulo_id).empty();
}

// Só a lista da seção aberta: trocar de pílula não refaz o resto.
void MontarGrade(Vista &v) {
    const std::vector<ItemLoja> &a = Jogos();
    const std::string genero = v.secao >= SecGenero ? NomeDaSecao(v, v.secao) : "";
    v.grade.clear();
    if(!NaVitrine(v)) {
        for(int i : v.todos) if(v.busca.empty() ? DoGrupo(a[i], genero) : CasaBusca(a[i], v.busca)) v.grade.push_back(i);
        Ordenar(v.grade, a, v.ordem);
    }
    v.foco = std::max(0, std::min(v.foco, int(v.grade.size()) - 1));
    if(NaVitrine(v) ? v.destaques.empty() : v.grade.empty()) v.lado = true;
}

void Montar(int qual) {
    Vista &v = g_vistas[qual];
    const std::vector<ItemLoja> &a = Jogos();
    const std::string genero = v.secao >= SecGenero && v.secao < Secoes(v) ? NomeDaSecao(v, v.secao) : "";
    std::map<std::string, int> conta;
    v.todos.clear();
    for(std::size_t i = 0; i < a.size(); ++i) {
        const ItemLoja &it = a[i];
        if(it.portado != (qual == 1)) continue;
        const bool cabe = Cabe(v, it);
        if(qual == 0 && it.caseiro) conta[kHomebrews] += cabe;
        conta[it.genero] += cabe;  // o gênero continua na lista mesmo que o filtro o esvazie: as pílulas não pulam
        if(cabe) v.todos.push_back(int(i));
    }
    v.total = int(v.todos.size());
    v.generos.assign(conta.begin(), conta.end());
    std::sort(v.generos.begin(), v.generos.end(), [](const std::pair<std::string, int> &x, const std::pair<std::string, int> &y) { return Peso(x.first) != Peso(y.first) ? Peso(x.first) < Peso(y.first) : ParaBusca(x.first) < ParaBusca(y.first); });
    if(v.secao >= SecGenero) { v.secao = SecVitrine; for(std::size_t i = 0; i < v.generos.size(); ++i) if(v.generos[i].first == genero) v.secao = SecGenero + int(i); }

    v.prateleiras.clear();
    const auto por = [&](const std::string &nome, int ordem, const std::function<bool(const ItemLoja &)> &serve) {
        Prateleira p;
        p.nome = nome;
        p.ordem = ordem;
        for(int i : v.todos) if(serve(a[i])) p.itens.push_back(i);
        if(p.itens.size() < 3) return;
        Ordenar(p.itens, a, ordem);
        if(p.itens.size() > std::size_t(kNaPrateleira)) p.itens.resize(kNaPrateleira);
        v.prateleiras.push_back(p);
    };
    por("Melhor avaliados", MelhorNota, [](const ItemLoja &i) { return i.nota > 0; });
    por("Mais baixados", MaisBaixados, [](const ItemLoja &i) { return i.downloads > 0; });
    por("Novidades", Novidades, [](const ItemLoja &i) { return !i.data.empty(); });
    if(qual == 0) for(const char *s : {kGeneroPs2, kGeneroPs1, kHomebrews}) por(s == kHomebrews ? "Homebrews" : std::string("Clássicos de ") + s, MelhorNota, [s](const ItemLoja &i) { return DoGrupo(i, s) && (i.caseiro || i.nota > 0); });
    por("Baixam num instante: até 5 MB", MaisBaixados, [](const ItemLoja &i) { return i.tamanho && i.tamanho <= 5u << 20; });
    por("Pior avaliados", PiorNota, [](const ItemLoja &i) { return i.nota > 0; });
    por("Menos baixados", MenosBaixados, [](const ItemLoja &i) { return i.downloads > 0; });

    // O destaque muda a cada dia, entre os 60 de melhor nota.
    std::vector<int> bons;
    for(int i : v.todos) if(a[i].nota > 0) bons.push_back(i);
    if(bons.size() < std::size_t(kDestaques)) bons = v.todos;
    Ordenar(bons, a, MelhorNota);
    if(bons.size() > 60) bons.resize(60);
    v.destaques.clear();
    for(int i = 0; i < kDestaques && i < int(bons.size()); ++i) v.destaques.push_back(bons[(Agora() / 86400 * 7 + i * 11) % bons.size()]);
    std::sort(v.destaques.begin(), v.destaques.end());
    v.destaques.erase(std::unique(v.destaques.begin(), v.destaques.end()), v.destaques.end());
    if(!v.destaques.empty()) std::rotate(v.destaques.begin(), v.destaques.begin() + Agora() / 86400 % v.destaques.size(), v.destaques.end());

    v.destaque = std::max(0, std::min(v.destaque, int(v.destaques.size()) - 1));
    v.coluna.resize(v.prateleiras.size(), 0);
    v.desliza.resize(v.prateleiras.size(), 0);
    for(std::size_t i = 0; i < v.coluna.size(); ++i) v.coluna[i] = std::min(v.coluna[i], int(v.prateleiras[i].itens.size()) - 1);
    v.linha = std::max(0, std::min(v.linha, Linhas(v) - 1));
    MontarGrade(v);
}

void MudarSecao(Vista &v, int s) { v.secao = s; v.busca.clear(); v.foco = v.linha = v.destaque = 0; v.rola = 0; MontarGrade(v); }
// Ordenar ou filtrar na vitrine leva à lista inteira: é lá que a escolha aparece.
void VerLista(Vista &v) {
    if(NaVitrine(v)) v.secao = SecTodos;
    v.foco = 0;
    v.rola = 0;
    v.lado = false;
    Montar(g.aba == AbaPortados);
}

int IndiceEmFoco(const Vista &v) {
    if(v.lado) return -1;
    if(!NaVitrine(v)) return v.foco < int(v.grade.size()) ? v.grade[v.foco] : -1;
    if(v.linha == 0) return v.destaque < int(v.destaques.size()) ? v.destaques[v.destaque] : -1;
    return v.prateleiras[v.linha - 1].itens[v.coluna[v.linha - 1]];
}

void EscolherOrdem() {
    std::vector<Opcao> op;
    for(int i = 0; i < OrdemTotal; ++i) op.push_back(Opcao{kOrdens[i], [i]() { Vista &v = V(); v.ordem = i; VerLista(v); }, false});
    AbrirMenu("Ordenar", g.aba == AbaPortados ? "A nota é a do jogo original no Metacritic. Quem não tem vai para o fim." : "A nota é a do Metacritic, que não avalia a maioria dos jogos caseiros. Sem nota, valem os downloads.", op, V().ordem);
}
void EscolherFiltro() {
    std::vector<Opcao> op;
    const Vista &v = V();
    for(int i = 0; i < TamanhoTotal; ++i) op.push_back(Opcao{kTamanhos[i], [i]() { Vista &q = V(); q.tamanho = i; VerLista(q); }, false});
    op.push_back(Opcao{v.soNovos ? "Mostrar também os instalados" : "Esconder os instalados", []() { Vista &q = V(); q.soNovos = !q.soNovos; VerLista(q); }, false});
    AbrirMenu("Filtrar", "", op, v.tamanho);
}

std::string Milhar(std::uint32_t n) {
    char t[24];
    if(n >= 1000) snprintf(t, sizeof t, "%u.%03u", unsigned(n / 1000), unsigned(n % 1000)); else snprintf(t, sizeof t, "%u", unsigned(n));
    return t;
}

// O que interessa debaixo da capa depende da ordem escolhida.
std::string Legenda(const ItemLoja &it, int ordem) {
    const std::string tamanho = it.tamanho ? TamanhoLegivel(it.tamanho) : "";
    if(ordem == Novidades && !it.data.empty()) return DataCurta(it.data);
    if((ordem == MaisBaixados || ordem == MenosBaixados) && it.downloads) return Milhar(it.downloads) + (it.downloads == 1 ? " download" : " downloads");
    return tamanho.empty() ? it.genero : tamanho;
}
// O que acontece com o item agora, ou "" se nada.
std::string Situacao(const ItemLoja &it, const std::vector<Transferencia> &fila) {
    for(const Transferencia &t : fila) if(t.item.url == it.url && t.estado <= Instalando) return t.estado == NaFila ? "Na fila" : t.estado == Baixando ? "Baixando" : "Instalando";
    return VersaoAqui(it.titulo_id).empty() ? "" : "Instalado";
}

void Peca(const ItemLoja &it, const std::vector<Transferencia> &fila, float x, float y, bool foco, float a, int ordem) {
    DesenharCapa(Pedir(CapaDe(it)), x, y, kLado, kLado, it.nome, foco ? 1 : 0, a);
    Texto(FPequena, x + 2, y + kLado + 8, it.nome, ComAlfa(foco ? kTexto : 0xFFFFFFD0, a), kLado - 4);
    const std::string s = Situacao(it, fila);
    Texto(FMini, x + 2, y + kLado + 31, s.empty() ? Legenda(it, ordem) : s, ComAlfa(s.empty() ? kTexto3 : kOliva, a), kLado - 4);
    Etiqueta(x + 2, y + kLado + 52, it.nota, a);
}

// A ficha do destaque grande, que traz a imagem larga e o texto.
struct Vitrine { Vitrine() : estado(PedidoSemDados) {} std::string de; EstadoPedido estado; FichaDaLoja ficha; };
const Vitrine &DoDestaque(const ItemLoja &it) {
    static Vitrine d;
    if(d.de != it.url) { d = Vitrine(); d.de = it.url; d.estado = PedidoEmCurso; }
    if(d.estado == PedidoEmCurso) d.estado = PedirFicha(it.conteudo, d.ficha);
    return d;
}

void Destaque(const ItemLoja &it, const std::vector<Transferencia> &fila, float y, bool foco, float a) {
    const Vitrine &d = DoDestaque(it);
    std::string fonte;
    if(d.estado != PedidoEmCurso) {
        const auto por = [&fonte](const std::string &s) { if(!s.empty()) fonte += (fonte.empty() ? "" : "\n") + s; };
        por(it.fundo);
        por(d.ficha.fundo);
        if(!d.ficha.capturas.empty()) por(d.ficha.capturas[0]);
        por(FundoDe(it).fonte);
    }
    Capa *c = PedirFaixa(fonte);
    const float v = c && c->pronta ? c->entrada : 0;
    float x = kMargem + 30, larg = kFaixaL - 330;
    if(v < 1) {
        Vidro(kMargem, y, kFaixaL, kFaixaA, 24, 0, a * (1 - v));
        // Sem imagem larga, a capa ocupa o lado direito do quadro.
        DesenharCapa(Pedir(CapaDe(it)), kMargem + kFaixaL - 262, y + 29, 232, 232, it.nome, 0, a * (1 - v));
    }
    if(v > 0) { Imagem(c->arte, kMargem, y, kFaixaL, kFaixaA, ComAlfa(kTexto, v * a)); larg = kFaixaL - 200; }
    if(foco && g_focoAceso) Foco(kMargem - 4, y - 4, kFaixaL + 8, kFaixaA + 8, 28, g_relogio, a);
    const std::string s = Situacao(it, fila), texto = it.descricao.empty() ? d.ficha.descricao : it.descricao;
    Texto(FPequena, x, y + 96, "Destaque do dia", ComAlfa(kOliva, a), larg);
    Texto(FTitulo, x, y + 120, it.nome, ComAlfa(kTexto, a), larg);
    const float we = Etiqueta(x, y + 172, it.nota, a, 22);
    Texto(FPequena, x + we + 12, y + 171, it.genero + (it.tamanho ? "   " + TamanhoLegivel(it.tamanho) : "") + (s.empty() ? "" : "   " + s), ComAlfa(kTexto2, a), larg - we - 12);
    Paragrafo(FPequena, x, y + 206, std::min(larg, 460.0f), 3, texto, ComAlfa(kTexto2, a));
}

void DesenharVitrine(Vista &v, const std::vector<Transferencia> &fila, float dt) {
    const std::vector<ItemLoja> &a = Jogos();
    const float alto = kFaixaA + 34, passo = 284, fim = alto + v.prateleiras.size() * passo;
    const float alvo = v.linha == 0 || v.lado ? 0 : alto + (v.linha - 1) * passo - 30;
    v.rola = Aproximar(v.rola, std::max(0.0f, std::min(alvo, fim - 420)), dt, 14);
    const auto alfa = [](float y) { return y < kTopo ? std::max(0.0f, 1 - (kTopo - y) / 90) : 1; };
    const float yd = kTopo - v.rola, ad = alfa(yd);
    if(ad > 0.01f && !v.destaques.empty()) {
        const bool daqui = !v.lado && v.linha == 0;
        Destaque(a[v.destaques[0]], fila, yd, daqui && v.destaque == 0, ad);
        const float x = kMargem + kFaixaL + 16, w = 1280 - kMargem - x, h = 50, p = (kFaixaA - h) / 4.0f;
        for(int i = 1; i < int(v.destaques.size()); ++i) {
            const ItemLoja &it = a[v.destaques[i]];
            const float y = yd + (i - 1) * p;
            LinhaDeVidro(x, y, w, h, 14, daqui && v.destaque == i, ad);
            DesenharCapa(Pedir(CapaDe(it)), x + 6, y + 6, h - 12, h - 12, "", 0, ad);
            Texto(FPequena, x + h + 6, y + 4, it.nome, ComAlfa(kTexto, ad), w - h - 20);
            const std::string s = Situacao(it, fila);
            Texto(FMini, x + h + 6, y + 27, s.empty() ? it.genero : s, ComAlfa(s.empty() ? kTexto3 : kOliva, ad), w - h - 130);
            Etiqueta(x + w - 109, y + 26, it.nota, ad);
        }
    }
    for(std::size_t p = 0; p < v.prateleiras.size(); ++p) {
        const Prateleira &q = v.prateleiras[p];
        const float y = kTopo + alto + p * passo - v.rola, ay = alfa(y);
        if(y > 720 || ay < 0.01f) continue;
        const bool daqui = !v.lado && int(p) == v.linha - 1;
        Texto(FBotao, kMargem, y, q.nome, ComAlfa(daqui ? kTexto : kTexto2, ay));
        // O foco fica até a sexta peça; daí em diante, é a prateleira que anda.
        v.desliza[p] = Aproximar(v.desliza[p], std::max(0.0f, std::min((v.coluna[p] - 5) * kPassoX, (int(q.itens.size()) - kColunas) * kPassoX)), dt, 15);
        for(std::size_t k = 0; k < q.itens.size(); ++k) {
            const float x = kMargem + k * kPassoX - v.desliza[p];
            if(x > 1280 || x < -kLado) continue;
            const float ax = x < kMargem - 1 ? std::max(0.0f, 1 - (kMargem - x) / 90) : 1;
            if(ay * ax > 0.01f) Peca(a[q.itens[k]], fila, x, y + 36, daqui && int(k) == v.coluna[p], ay * ax, q.ordem);
        }
    }
}

void DesenharGrade(Vista &v, const std::vector<Transferencia> &fila, float dt) {
    const std::vector<ItemLoja> &a = Jogos();
    const int n = int(v.grade.size()), linhas = (n + kColunas - 1) / kColunas, linha = v.foco / kColunas;
    v.rola = Aproximar(v.rola, linhas > 2 && linha > 0 ? (linha - 1) * kPassoY + (linha + 1 == linhas ? 24 : 0) : 0, dt, 14);
    for(int k = std::max(0, int(v.rola / kPassoY) - 1) * kColunas; k < n; ++k) {
        const float y = kTopo + (k / kColunas) * kPassoY - v.rola;
        if(y > 720) break;
        const float al = y < kTopo ? std::max(0.0f, 1 - (kTopo - y) / 70) : 1;
        if(al > 0.01f) Peca(a[v.grade[k]], fila, kMargem + (k % kColunas) * kPassoX, y, k == v.foco && !v.lado, al, v.ordem);
    }
}

// As seções, numa fileira que anda para a escolhida ficar à vista.
void DesenharPilulas(Vista &v, float dt) {
    const float y = 148, h = 38, vao = 8;
    std::vector<float> x(1, 0);
    std::vector<std::string> nomes;
    for(int i = 0; i < Secoes(v); ++i) {
        nomes.push_back(NomeDaSecao(v, i));
        x.push_back(x.back() + LarguraTexto(FCorpo, nomes[i]) + 34 + vao);
    }
    const float larg = 1280 - 2 * kMargem, meio = (x[v.secao] + x[v.secao + 1]) / 2 - larg / 2;
    v.corre = Aproximar(v.corre, std::max(0.0f, std::min(meio, x.back() - vao - larg)), dt, 14);
    for(int i = 0; i < Secoes(v); ++i) {
        const float px = kMargem + x[i] - v.corre, w = x[i + 1] - x[i] - vao;
        if(px > 1280 || px + w < 0) continue;
        const float a = px < kMargem - 1 ? std::max(0.0f, 1 - (kMargem - px) / 60) : px + w > 1280 - kMargem + 1 ? std::max(0.0f, 1 - (px + w - 1280 + kMargem) / 150) : 1;
        const bool ativa = v.busca.empty() && i == v.secao, vazia = i >= SecGenero && !v.generos[i - SecGenero].second;
        if(ativa) RetRedondo(px, y, w, h, h / 2, ComAlfa(kTexto, a)); else Vidro(px, y, w, h, h / 2, 0, a);
        Texto(FCorpo, px + 17, y + (h - AlturaLinha(FCorpo)) / 2, nomes[i], ComAlfa(ativa ? kEscuro : vazia ? kTexto3 : 0xFFFFFFD0, a));
        if(v.lado && g_focoAceso && i == v.secao) Foco(px - 3, y - 3, w + 6, h + 6, h / 2 + 3, g_relogio, a);
    }
}

void Receber() {
    PedirAcervo();
    if(!AcervoMudou(g_acervo, g_estado)) return;
    const u64 t0 = Milis();
    Montar(0);
    Montar(1);
    Registrar("vitrine montada em %d ms", int(Milis() - t0));
}

void AbrirCartao(int i) {
    std::vector<ItemLoja> f;
    for(int k : g_acervo->de[i]) f.push_back(g_acervo->arquivos[k]);
    AbrirTitulo(ItemLoja(g_acervo->jogos[i]), f);
}

}

const Acervo *AcervoAtual(bool pedir) {
    if(pedir || g_acervo) Receber();
    return g_acervo.get();
}

u32 PosicaoDeDescobrir() {
    const Vista &v = V();
    return Juntar(Juntar(Juntar(v.lado, v.secao), Juntar(v.foco, v.linha * 8 + v.destaque)), Juntar(v.linha > 0 && v.linha <= int(v.coluna.size()) ? v.coluna[v.linha - 1] : 0, u32(v.busca.size())));
}

void TratarDescobrir(u32 b) {
    Vista &v = V();
    const int n = int(v.grade.size());
    const bool vitrine = NaVitrine(v), cheio = vitrine ? !v.destaques.empty() : n > 0;
    if(b & BSelect) {
        if(Teclado(g.aba == AbaPortados ? "Buscar nos portados" : "Buscar nos jogos", v.busca)) { v.foco = 0; v.rola = 0; v.lado = false; MontarGrade(v); }
        return;
    }
    if(b & BQuadrado) { EscolherOrdem(); return; }
    if(b & BTriangulo) { EscolherFiltro(); return; }
    if(b & (BL1 | BR1)) { const int s = v.secao + (b & BR1 ? 1 : -1); if(s >= 0 && s < Secoes(v)) MudarSecao(v, s); return; }
    if(b & BO) {
        if(!v.busca.empty()) { v.busca.clear(); v.foco = 0; v.rola = 0; MontarGrade(v); }
        else v.lado = true;
        return;
    }
    if(v.lado) {
        if(b & BCima) SubirAoTopo();
        if((b & BEsq) && v.secao > 0) MudarSecao(v, v.secao - 1);
        if((b & BDir) && v.secao + 1 < Secoes(v)) MudarSecao(v, v.secao + 1);
        if((b & (BBaixo | BX)) && cheio) v.lado = false;
        return;
    }
    if(vitrine && v.linha == 0) {
        const int d = int(v.destaques.size());
        const bool escolhas = v.destaque > 0;
        if((b & BEsq) && escolhas) v.destaque = 0;
        if((b & BDir) && !escolhas && d > 1) v.destaque = 1;
        if(b & BCima) { if(v.destaque > 1) --v.destaque; else v.lado = true; }
        if(b & BBaixo) { if(escolhas && v.destaque + 1 < d) ++v.destaque; else if(Linhas(v) > 1) v.linha = 1; }
    } else if(vitrine) {
        int &c = v.coluna[v.linha - 1];
        if((b & BEsq) && c > 0) --c;
        if((b & BDir) && c + 1 < int(v.prateleiras[v.linha - 1].itens.size())) ++c;
        if(b & BCima) --v.linha;
        if((b & BBaixo) && v.linha + 1 < Linhas(v)) ++v.linha;
    } else {
        if((b & BEsq) && v.foco % kColunas > 0) --v.foco;
        if((b & BDir) && v.foco % kColunas < kColunas - 1 && v.foco + 1 < n) ++v.foco;
        if(b & BCima) { if(v.foco >= kColunas) v.foco -= kColunas; else v.lado = true; }
        if((b & BBaixo) && v.foco / kColunas < (n - 1) / kColunas) v.foco = std::min(n - 1, v.foco + kColunas);
    }
    const int i = IndiceEmFoco(v);
    if((b & BX) && i >= 0) AbrirCartao(i);
}

void DesenharDescobrir(float dt) {
    Receber();
    Vista &v = V();
    const bool vitrine = NaVitrine(v);
    const std::vector<Transferencia> fila = Fila();
    const bool tem = !Jogos().empty();
    if(!tem) {
        if(g_estado.atualizando) Girador(640, 330, g.tempo);
        else Vazio("Nenhuma loja ligada", "Em Ajustes, Lojas, ative uma loja e escolha\nMostrar em Jogos e Portados.", 640, 280);
    } else if(vitrine) DesenharVitrine(v, fila, dt);
    else if(v.grade.empty()) Vazio("Nenhum resultado", "Mude o filtro com triângulo, ou aperte SELECT para buscar outra coisa.", 640, 300);
    else DesenharGrade(v, fila, dt);
    const int i = IndiceEmFoco(v);
    const ItemLoja *foco = i < 0 ? 0 : &Jogos()[i];
    if(foco) Iluminar(CapaDe(*foco));

    const float wt = Texto(FTitulo, kMargem, 88, g.aba == AbaPortados ? "Portados" : "Jogos", kTexto);
    char t[48];
    std::string s;
    const auto junta = [&s](const std::string &q) { s += (s.empty() ? "" : "   ") + q; };
    if(tem && !vitrine) {
        snprintf(t, sizeof t, v.grade.size() == 1 ? "%s jogo" : "%s jogos", Milhar(std::uint32_t(v.grade.size())).c_str());
        junta(t);
        junta(kOrdens[v.ordem]);
    }
    if(v.tamanho != QualquerTamanho) junta(kTamanhos[v.tamanho]);
    if(v.soNovos) junta("Sem os instalados");
    if(tem && (g_estado.atualizando || g_estado.guardado)) junta(g_estado.atualizando ? "Atualizando" : "Sem internet, lista guardada");
    Texto(FPequena, kMargem + wt + 18, 104, s, kTexto2, 800 - wt - kMargem - 18);
    if(tem) {
        const float w = 380, x = 1280 - kMargem - w;
        Vidro(x, 92, w, 40, 20, v.busca.empty() ? 0 : 0.6f);
        const float wb = DesenharBotao(BSelect, x + 14, 99, 26);
        snprintf(t, sizeof t, "Buscar em %s jogos", Milhar(std::uint32_t(v.total)).c_str());
        Texto(FCorpo, x + wb + 26, 92 + (40 - AlturaLinha(FCorpo)) / 2, v.busca.empty() ? t : v.busca, v.busca.empty() ? kTexto3 : kTexto, w - wb - 46);
        DesenharPilulas(v, dt);
    }
    Rodape();
    // O nome inteiro de quem está em foco: debaixo da capa ele pode não caber.
    if(foco) {
        Texto(FPequena, kMargem, 666, foco->nome, kTexto, 570);
        Texto(FMini, kMargem, 689, foco->genero + (foco->tamanho ? "   " + TamanhoLegivel(foco->tamanho) : "") + (foco->autor.empty() ? "" : "   " + foco->autor), kTexto2, 570);
    }
    std::vector<Dica> d;
    if(tem) {
        if(!v.lado) d.push_back(Dica{BX, "Ver"});
        d.insert(d.end(), {{BQuadrado, "Ordenar"}, {BTriangulo, "Filtrar"}, {BL1, ""}, {BR1, "Seção"}});
        if(!v.busca.empty()) d.push_back(Dica{BO, "Limpar busca"});
    }
    Dicas(d);
}

}
