// Telas Jogos e Portados: os jogos de todos os catálogos ligados, com vitrine, gêneros, ordem, filtros e busca.
#include "telas.hpp"

#include <algorithm>
#include <cstdio>
#include <map>
#include "../core/texto.hpp"

namespace martini {
namespace {

enum { SecVitrine, SecTodos, SecGenero };  // de SecGenero em diante, um gênero por linha
enum { QualquerTamanho, AteDez, AteCinquenta, MaisDeCinquenta, TamanhoTotal };
const char *const kTamanhos[] = {"Qualquer tamanho", "Até 10 MB", "De 10 a 50 MB", "Mais de 50 MB"};
const char *const kOrdens[] = {"Melhor avaliados", "Pior avaliados", "Mais baixados", "Menos baixados", "Mais recentes", "Menores primeiro", "Maiores primeiro", "Por nome"};
const int kColunas = 5, kNaPrateleira = 14;

struct Prateleira { std::string nome; int ordem; std::vector<int> itens; };
struct Vista {
    Vista() : lado(true), soNovos(false), secao(0), foco(0), linha(0), ordem(MelhorNota), tamanho(QualquerTamanho), total(0), rola(0) {}
    bool lado, soNovos;           // o controle está na lista da esquerda; só o que não está no console
    int secao, foco, linha, ordem, tamanho, total;
    float rola;
    std::string busca;
    std::vector<std::pair<std::string, int> > generos;
    std::vector<int> grade;
    std::vector<Prateleira> prateleiras;
    std::vector<int> coluna;      // o foco de cada prateleira
    std::vector<float> desliza;
};
Vista g_vistas[2];                // Jogos e Portados
std::vector<ItemLoja> g_acervo;
EstadoDoAcervo g_estado;

Vista &V() { return g_vistas[g.aba == AbaPortados]; }
bool NaVitrine(const Vista &v) { return v.secao == SecVitrine && v.busca.empty(); }

bool Cabe(const Vista &v, const ItemLoja &it) {
    const std::uint64_t mb = it.tamanho >> 20;
    if(v.tamanho != QualquerTamanho && !it.tamanho) return false;
    if((v.tamanho == AteDez && mb >= 10) || (v.tamanho == AteCinquenta && (mb < 10 || mb >= 50)) || (v.tamanho == MaisDeCinquenta && mb < 50)) return false;
    return !v.soNovos || VersaoAqui(it.titulo_id).empty();
}

void Montar(int qual) {
    Vista &v = g_vistas[qual];
    const std::string genero = v.secao >= SecGenero && v.secao - SecGenero < int(v.generos.size()) ? v.generos[v.secao - SecGenero].first : "";
    std::vector<int> todos;
    std::map<std::string, int> conta;
    for(std::size_t i = 0; i < g_acervo.size(); ++i) {
        const ItemLoja &it = g_acervo[i];
        if(it.portado != (qual == 1)) continue;
        conta[it.genero];  // o gênero continua na lista mesmo que o filtro o esvazie: as linhas não pulam
        if(!Cabe(v, it)) continue;
        ++conta[it.genero];
        todos.push_back(int(i));
    }
    v.total = int(todos.size());
    v.generos.assign(conta.begin(), conta.end());
    std::sort(v.generos.begin(), v.generos.end(), [](const std::pair<std::string, int> &a, const std::pair<std::string, int> &b) { return ParaBusca(a.first) < ParaBusca(b.first); });
    for(std::size_t i = 0; i < v.generos.size(); ++i) if(v.generos[i].first == genero) v.secao = SecGenero + int(i);
    if(v.secao >= SecGenero + int(v.generos.size())) v.secao = SecVitrine;

    Ordenar(todos, g_acervo, v.ordem);
    v.grade.clear();
    for(int i : todos) if(v.busca.empty() ? genero.empty() || g_acervo[i].genero == genero : CasaBusca(g_acervo[i], v.busca)) v.grade.push_back(i);
    v.foco = std::max(0, std::min(v.foco, int(v.grade.size()) - 1));

    v.prateleiras.clear();
    const auto por = [&](const char *nome, int ordem, bool (*serve)(const ItemLoja &)) {
        Prateleira p;
        p.nome = nome;
        p.ordem = ordem;
        for(int i : todos) if(serve(g_acervo[i])) p.itens.push_back(i);
        if(p.itens.size() < 3) return;
        Ordenar(p.itens, g_acervo, ordem);
        if(p.itens.size() > std::size_t(kNaPrateleira)) p.itens.resize(kNaPrateleira);
        v.prateleiras.push_back(p);
    };
    por("Melhor avaliados", MelhorNota, [](const ItemLoja &i) { return i.nota > 0; });
    por("Mais baixados", MaisBaixados, [](const ItemLoja &i) { return i.downloads > 0; });
    por("Novidades", Novidades, [](const ItemLoja &i) { return !i.data.empty(); });
    por("Baixam num instante: até 5 MB", MaisBaixados, [](const ItemLoja &i) { return i.tamanho && i.tamanho <= 5u << 20; });
    por("Pior avaliados", PiorNota, [](const ItemLoja &i) { return i.nota > 0; });
    por("Menos baixados", MenosBaixados, [](const ItemLoja &i) { return i.downloads > 0; });
    v.coluna.resize(v.prateleiras.size(), 0);
    v.desliza.resize(v.prateleiras.size(), 0);
    for(std::size_t i = 0; i < v.coluna.size(); ++i) v.coluna[i] = std::min(v.coluna[i], int(v.prateleiras[i].itens.size()) - 1);
    v.linha = std::max(0, std::min(v.linha, int(v.prateleiras.size()) - 1));
    if(NaVitrine(v) ? v.prateleiras.empty() : v.grade.empty()) v.lado = true;
}

void MudarSecao(Vista &v, int s) { v.secao = s; v.busca.clear(); v.foco = v.linha = 0; v.rola = 0; Montar(g.aba == AbaPortados); }
// Ordenar ou filtrar na vitrine leva à lista inteira: é lá que a escolha aparece.
void VerLista(Vista &v) {
    if(NaVitrine(v)) v.secao = SecTodos;
    v.foco = 0;
    v.rola = 0;
    v.lado = false;
    Montar(g.aba == AbaPortados);
}

const ItemLoja *EmFoco(const Vista &v) {
    if(v.lado) return 0;
    if(!NaVitrine(v)) return v.foco < int(v.grade.size()) ? &g_acervo[v.grade[v.foco]] : 0;
    return v.linha < int(v.prateleiras.size()) ? &g_acervo[v.prateleiras[v.linha].itens[v.coluna[v.linha]]] : 0;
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
std::string DataCurta(const std::string &d) { return d.size() == 10 ? d.substr(8) + "/" + d.substr(5, 2) + "/" + d.substr(0, 4) : ""; }

// O que interessa debaixo da capa depende da ordem escolhida.
std::string Legenda(const ItemLoja &it, int ordem) {
    const std::string tamanho = it.tamanho ? TamanhoLegivel(it.tamanho) : "";
    if(ordem == Novidades && !it.data.empty()) return DataCurta(it.data);
    if((ordem == MaisBaixados || ordem == MenosBaixados) && it.downloads) return Milhar(it.downloads) + (it.downloads == 1 ? " download" : " downloads");
    return tamanho.empty() ? it.genero : tamanho;
}

void Peca(const ItemLoja &it, const std::vector<Transferencia> &fila, float x, float y, float w, bool foco, float a, int ordem) {
    DesenharCapa(Pedir(CapaDe(it)), x, y, w, w, it.nome, foco ? 1 : 0, a);
    Texto(FPequena, x + 2, y + w + 8, it.nome, ComAlfa(foco ? kTexto : 0xFFFFFFD0, a), w - 4);
    std::string s = Legenda(it, ordem);
    u32 cor = kTexto3;
    if(!VersaoAqui(it.titulo_id).empty()) { s = "Instalado"; cor = kOliva; }
    for(const Transferencia &t : fila) if(t.item.url == it.url && t.estado <= Instalando) { s = t.estado == NaFila ? "Na fila" : t.estado == Baixando ? "Baixando" : "Instalando"; cor = kOliva; }
    Texto(FMini, x + 2, y + w + 31, s, ComAlfa(cor, a), w - 4);
    Etiqueta(x + 2, y + w + 52, it.nota, a);
}

void DesenharVitrine(Vista &v, const std::vector<Transferencia> &fila, float gx, float dt) {
    const float gy = 156, w = 124, vao = 15, passo = 250, larg = 1280 - gx;
    v.rola = Aproximar(v.rola, std::max(0.0f, std::min(v.linha * passo, v.prateleiras.size() * passo - 470)), dt, 14);
    for(std::size_t p = 0; p < v.prateleiras.size(); ++p) {
        const Prateleira &q = v.prateleiras[p];
        const float y = gy + p * passo - v.rola;
        if(y < gy - passo || y > 720) continue;
        const float a = y < gy ? std::max(0.0f, 1 - (gy - y) / 70) : 1;
        const bool daqui = !v.lado && int(p) == v.linha;
        Texto(FBotao, gx, y, q.nome, ComAlfa(daqui ? kTexto : kTexto2, a));
        // O foco fica até a quarta peça; daí em diante, é a prateleira que anda.
        v.desliza[p] = Aproximar(v.desliza[p], std::max(0.0f, std::min((v.coluna[p] - 3) * (w + vao), q.itens.size() * (w + vao) - (larg - kMargem))), dt, 15);
        for(std::size_t k = 0; k < q.itens.size(); ++k) {
            const float x = gx + k * (w + vao) - v.desliza[p];
            if(x > 1280 || x < gx - w - vao) continue;
            const float ax = x < gx ? std::max(0.0f, 1 - (gx - x) / 60) : 1;
            if(a * ax > 0.01f) Peca(g_acervo[q.itens[k]], fila, x, y + 34, w, daqui && int(k) == v.coluna[p], a * ax, q.ordem);
        }
    }
}

void DesenharGrade(Vista &v, const std::vector<Transferencia> &fila, float gx, float dt) {
    const float gy = 156, w = 156, passoX = 177, passoY = 250;
    const int n = int(v.grade.size()), linhas = (n + kColunas - 1) / kColunas, linha = v.foco / kColunas;
    v.rola = Aproximar(v.rola, linhas > 2 && linha > 0 ? (linha - 1) * passoY : 0, dt, 14);
    for(int k = std::max(0, int(v.rola / passoY) - 1) * kColunas; k < n; ++k) {
        const float y = gy + (k / kColunas) * passoY - v.rola;
        if(y > 720) break;
        const float a = y < gy ? std::max(0.0f, 1 - (gy - y) / 70) : 1;
        if(a > 0.01f) Peca(g_acervo[v.grade[k]], fila, gx + (k % kColunas) * passoX, y, w, k == v.foco && !v.lado, a, v.ordem);
    }
}

void Receber() {
    PedirAcervo();
    if(!AcervoMudou(g_acervo, g_estado)) return;
    Montar(0);
    Montar(1);
}

}

u32 PosicaoDeDescobrir() {
    const Vista &v = V();
    return Juntar(Juntar(Juntar(v.lado, v.secao), Juntar(v.foco, v.linha)), Juntar(v.linha < int(v.coluna.size()) ? v.coluna[v.linha] : 0, u32(v.busca.size())));
}

void TratarDescobrir(u32 b) {
    Vista &v = V();
    const int secoes = SecGenero + int(v.generos.size()), n = int(v.grade.size());
    const bool vitrine = NaVitrine(v), cheio = vitrine ? !v.prateleiras.empty() : n > 0;
    if(b & BSelect) {
        if(Teclado(g.aba == AbaPortados ? "Buscar nos portados" : "Buscar nos jogos", v.busca)) { v.foco = 0; v.rola = 0; v.lado = false; Montar(g.aba == AbaPortados); }
        return;
    }
    if(b & BQuadrado) { EscolherOrdem(); return; }
    if(b & BTriangulo) { EscolherFiltro(); return; }
    if(b & (BL1 | BR1)) { const int s = v.secao + (b & BR1 ? 1 : -1); if(s >= 0 && s < secoes) MudarSecao(v, s); return; }
    if(b & BO) {
        if(!v.busca.empty()) { v.busca.clear(); v.foco = 0; v.rola = 0; Montar(g.aba == AbaPortados); }
        else v.lado = true;
        return;
    }
    if(v.lado) {
        if(b & BCima) { if(v.secao > 0) MudarSecao(v, v.secao - 1); else SubirAoTopo(); }
        if((b & BBaixo) && v.secao + 1 < secoes) MudarSecao(v, v.secao + 1);
        if((b & (BDir | BX)) && cheio) v.lado = false;
        return;
    }
    if(vitrine) {
        int &c = v.coluna[v.linha];
        if(b & BEsq) { if(c > 0) --c; else v.lado = true; }
        if((b & BDir) && c + 1 < int(v.prateleiras[v.linha].itens.size())) ++c;
        if(b & BCima) { if(v.linha > 0) --v.linha; else SubirAoTopo(); }
        if((b & BBaixo) && v.linha + 1 < int(v.prateleiras.size())) ++v.linha;
    } else {
        if(b & BEsq) { if(v.foco % kColunas > 0) --v.foco; else v.lado = true; }
        if((b & BDir) && v.foco % kColunas < kColunas - 1 && v.foco + 1 < n) ++v.foco;
        if(b & BCima) { if(v.foco >= kColunas) v.foco -= kColunas; else SubirAoTopo(); }
        if((b & BBaixo) && v.foco / kColunas < (n - 1) / kColunas) v.foco = std::min(n - 1, v.foco + kColunas);
    }
    const ItemLoja *it = EmFoco(v);
    if((b & BX) && it) AbrirTitulo(ItemLoja(*it));
}

void DesenharDescobrir(float dt) {
    Receber();
    Vista &v = V();
    const float gx = 341;
    const bool vitrine = NaVitrine(v);
    const std::vector<Transferencia> fila = Fila();
    if(g_acervo.empty()) {
        if(g_estado.atualizando) Girador(780, 330, g.tempo);
        else Vazio("Nenhuma loja ligada", "Em Ajustes, Lojas, ative uma loja e escolha\nMostrar em Jogos e Portados.", 780, 280);
    } else if(vitrine) DesenharVitrine(v, fila, gx, dt);
    else if(v.grade.empty()) Vazio("Nenhum resultado", "Mude o filtro com triângulo, ou aperte SELECT para buscar outra coisa.", 780, 300);
    else DesenharGrade(v, fila, gx, dt);
    const ItemLoja *foco = EmFoco(v);
    if(foco) Iluminar(CapaDe(*foco));

    Texto(FTitulo, kMargem, 92, g.aba == AbaPortados ? "Portados" : "Jogos", kTexto);
    const std::string cab = !v.busca.empty() ? "Busca: " + v.busca : v.secao == SecVitrine ? "Descobrir" : v.secao == SecTodos ? "Todos" : v.generos[v.secao - SecGenero].first;
    const float wt = Texto(FMedia, gx, 98, cab, kTexto, 400);
    char t[32];
    std::string s;
    if(!vitrine) {
        snprintf(t, sizeof t, v.grade.size() == 1 ? "%d jogo" : "%d jogos", int(v.grade.size()));
        s = std::string(t) + "   " + kOrdens[v.ordem];
    }
    if(v.tamanho != QualquerTamanho) s += std::string(s.empty() ? "" : "   ") + kTamanhos[v.tamanho];
    if(v.soNovos) s += std::string(s.empty() ? "" : "   ") + "Sem os instalados";
    if(!g_acervo.empty() && (g_estado.atualizando || g_estado.guardado)) s += std::string(s.empty() ? "" : "   ") + (g_estado.atualizando ? "Atualizando" : "Sem internet, lista guardada");
    Texto(FPequena, gx + wt + 14, 106, s, kTexto2, 1280 - kMargem - gx - wt - 14);

    const int secoes = SecGenero + int(v.generos.size());
    const float passo = std::min(50.0f, 500.0f / secoes);
    for(int i = 0; i < secoes && !g_acervo.empty(); ++i) {
        const int q = i == SecVitrine ? -1 : i == SecTodos ? v.total : v.generos[i - SecGenero].second;
        snprintf(t, sizeof t, "%d", q);
        const bool ativo = v.busca.empty() && i == v.secao;
        ItemLateral(i == SecVitrine ? SDescobrir : i == SecTodos ? SBiblioteca : SGenero, i == SecVitrine ? "Descobrir" : i == SecTodos ? "Todos" : v.generos[i - SecGenero].first,
                    q < 0 ? "" : t, 156 + i * passo, ativo, i == v.secao && v.lado, q == 0);
    }
    Rodape();
    // O nome inteiro de quem está em foco: debaixo da capa ele pode não caber.
    if(foco) {
        Texto(FPequena, kMargem, 666, foco->nome, kTexto, 570);
        Texto(FMini, kMargem, 689, foco->genero + (foco->tamanho ? "   " + TamanhoLegivel(foco->tamanho) : "") + (foco->autor.empty() ? "" : "   " + foco->autor), kTexto2, 570);
    }
    std::vector<Dica> d;
    if(!g_acervo.empty()) {
        if(!v.lado) d.push_back(Dica{BX, "Ver"});
        d.insert(d.end(), {{BSelect, "Buscar"}, {BQuadrado, "Ordenar"}, {BTriangulo, "Filtrar"}, {BL1, ""}, {BR1, "Gênero"}});
        if(!v.busca.empty()) d.push_back(Dica{BO, "Limpar busca"});
    }
    Dicas(d);
}

}
