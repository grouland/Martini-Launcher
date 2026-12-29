// Abas Jogos (fileira) e Biblioteca (grade), e tudo o que se faz com um jogo.
#include "telas.hpp"
#include "../ps3/som.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "../core/texto.hpp"
#include "../ps3/console.hpp"

namespace martini {
namespace {

// --- Jogos ---
std::vector<int> g_fila;   // os mais recentes; depois deles vem o quadro "Biblioteca", que leva ao resto
int g_filtro = FiltroTodos, g_foco = 0, g_acao = -1;  // |g_acao|: botão com o controle, ou -1 na fileira
float g_pos = 0, g_abre[4] = {0, 0, 0, 0};
const int kNaFileira = 20;
enum { AcaoAbrir, AcaoFavorito, AcaoDetalhes, AcaoOpcoes, AcaoTotal };

// --- Biblioteca ---
std::vector<int> g_grade;
int g_bFiltro = FiltroTodos, g_bFoco = 0;
float g_bRola = 0;
bool g_bLado = false;  // controle na lista de filtros
std::string g_busca;
const int kCol = 5;

// --- Abrir ---
int g_abrir = 0;  // 0 nada, 1 aparecendo, 2 executando
float g_abrirV = 0;
Jogo g_abrirJogo;

const Jogo *Atual() { return g_foco < int(g_fila.size()) ? &g.jogos[g_fila[g_foco]] : 0; }
int g_contagem[FiltroTotal];  // refeita em Refiltrar: contar a biblioteca a cada quadro pesava
int Contar(int f) { return g_contagem[f]; }

void Refiltrar() {
    for(int f = 0; f < FiltroTotal; ++f) { g_contagem[f] = 0; for(const Jogo &j : g.jogos) g_contagem[f] += Passa(j, g_usos, f); }
    g_fila = Selecionar(g.jogos, g_usos, g_filtro, "", true);
    if(int(g_fila.size()) > kNaFileira) g_fila.resize(kNaFileira);
    g_grade = Selecionar(g.jogos, g_usos, g_bFiltro, g_busca, false);
    if(g_foco > int(g_fila.size())) g_foco = int(g_fila.size());
    if(!Atual()) g_acao = -1;
    if(g_bFoco >= int(g_grade.size())) g_bFoco = std::max(0, int(g_grade.size()) - 1);
}

int TrocarFiltro(int f, int passo) {
    do f = (f + passo + FiltroTotal) % FiltroTotal; while(f != FiltroTodos && Contar(f) == 0);
    return f;
}

Simbolo SimboloDoFiltro(int f) {
    static const Simbolo s[] = {SBiblioteca, SEstrela, SPs3, SPs2, SPs1, SPsp, SApp};
    return s[f];
}

// Luz ambiente: a capa do último jogo em foco, desfocada, ilumina o alto da tela e some até embaixo.
Arte g_luz, g_luzAntes;
float g_luzV = 1;

void Cartao(float x, const std::string &rotulo, const std::string &valor) {
    Vidro(x, 566, 214, 80, 14);
    Texto(FPequena, x + 18, 578, rotulo, kTexto2);
    Texto(FBotao, x + 18, 604, valor, kTexto, 184);
}

void SemJogos() {
    if(!g.carregou) { Girador(640, 330, g.tempo); Texto(FCorpo, 640 - LarguraTexto(FCorpo, "Procurando seus jogos") / 2, 372, "Procurando seus jogos", kTexto2); return; }
    Vazio("Nada por aqui ainda", "Baixe um jogo em Jogos ou Portados, ou copie seus jogos para PS3ISO, GAMES ou PSXISO\nno disco do PS3 ou em um pendrive.", 640, 280);
}

}

void BibliotecaMudou() { Refiltrar(); }

void Iluminar(const Arte &a) {
    if(a.fonte.empty() || g_luzV < 1 || (a.fonte == g_luz.fonte && a.pos == g_luz.pos)) return;
    g_luzAntes = g_luz;
    g_luz = a;
    g_luzV = 0;
}

bool TemCenaDeJogo() { return g.aba == AbaInicio && Atual(); }

void CenaDoJogo(float dt) {
    const Jogo &j = *Atual();
    Iluminar(CapaDe(j));  // ao sair daqui, a luz das outras abas já é a deste título
    g_luzV = 1;
    CenaComBanner(j.Chave(), CapaDe(j), FundoDe(j), []() {
        RetGradV(0, 0, 1280, 300, 0x04060CD0, 0x04060C40);
        RetGradV(0, 300, 1280, 420, 0x04060C40, 0x04060CF0);
        RetGradH(0, 0, 900, 720, 0x04060C90, 0x04060C00);
    }, dt);
}

void CenaAmbiente(float dt) {
    if(g.aba == AbaBiblioteca && g_bFoco < int(g_grade.size())) Iluminar(CapaDe(g.jogos[g_grade[g_bFoco]]));
    g_luzV = std::min(1.0f, g_luzV + dt / 0.7f);
    // O movimento é lento: quadro sim, quadro não, ninguém percebe.
    static u32 vez = 0;
    ++vez;
    if(!ComecarCena(false, vez / 2)) return;
    LuzesDeFundo(g.tempo);
    const float dx = std::sin(g.tempo * 0.13f) * 40, dy = std::cos(g.tempo * 0.11f) * 24;
    Capa *a = g_luzV < 1 ? Pedir(g_luzAntes) : 0, *b = Pedir(g_luz);
    if(a && a->pronta) Imagem(a->halo, -140 + dx, -120 + dy, 1560, 900, ComAlfa(kTexto, 0.5f * (1 - g_luzV)));
    if(b && b->pronta) Imagem(b->halo, -140 + dx, -120 + dy, 1560, 900, ComAlfa(kTexto, 0.5f * g_luzV * b->entrada));
    RetGradV(0, 0, 1280, 720, 0x04060C30, 0x04060CD8);
    TerminarCena();
}

bool Abrindo() { return g_abrir != 0; }

void Abrir(const Jogo &j) {
    if(AlgoInstalando()) { Avisar("Espere a instalação terminar", "Abrir um jogo fecha o Martini e interromperia a instalação. Acompanhe em Downloads."); return; }
    const int n = EmAndamento();
    const auto ir = [j]() { g_abrirJogo = j; g_abrir = 1; g_abrirV = 0; };
    if(!n) { ir(); return; }
    std::vector<Opcao> op;
    op.push_back(Opcao{"Abrir mesmo assim", ir, false});
    op.push_back(Opcao{"Esperar os downloads", std::function<void()>(), false});
    AbrirMenu("Há downloads em andamento", "Abrir " + j.nome + " fecha o Martini. O que falta continua de onde parou na próxima vez que você entrar.", op);
}

void DesenharAbertura(float dt) {
    if(!g_abrir) return;
    g_abrirV = Aproximar(g_abrirV, 1, dt, 9);
    Ret(0, 0, 1280, 720, ComAlfa(kFundo, g_abrirV));
    DesenharCapa(Pedir(CapaDe(g_abrirJogo)), 540, 216 + (1 - g_abrirV) * 20, 200, 200, g_abrirJogo.nome, 0, g_abrirV);
    const std::string s = "Abrindo " + g_abrirJogo.nome;
    Texto(FMedia, 640 - std::min(900.0f, LarguraTexto(FMedia, s)) / 2, 440, s, ComAlfa(kTexto, g_abrirV), 900);
    if(g_abrirV < 0.985f) return;
    if(g_abrir == 1) { g_abrir = 2; return; }  // mais um quadro, para a tela completa ficar visível
    g_abrir = 0;
    const Jogo j = g_abrirJogo;
    // Um download pode ter chegado à instalação enquanto esta tela aparecia.
    if(AlgoInstalando()) { Avisar("Espere a instalação terminar", "Um pacote começou a ser instalado agora. Abrir um jogo o interromperia. Acompanhe em Downloads."); return; }
    const bool disco = j.DeDisco();
    std::string erro;
    if(disco && !Montar(j, erro)) { Avisar("Não consegui abrir", erro); return; }
    Uso &u = g_usos[j.Chave()];
    // Disco que a pessoa abre pelo menu do PS3: quem conta é o módulo, quando ela abrir.
    if(!disco || g_config.discoDireto || Modulo() != ModuloAtivo) ++u.vezes;
    u.ultima = Agora();
    SalvarUsos();
    if(disco && !g_config.discoDireto) {
        std::vector<Opcao> op;
        op.push_back(Opcao{"Sair para o menu do PS3", []() { if(AlgoInstalando()) Recado("Espere a instalação terminar", true); else g.sair = true; }, false});
        op.push_back(Opcao{"Continuar aqui", std::function<void()>(), false});
        AbrirMenu("Disco pronto", j.nome + " está no leitor virtual. Abra pelo ícone de disco, na coluna Jogo do menu do PS3.", op);
        return;
    }
    EncerrarServicos();
    // O console só abre o jogo depois que o Martini fecha. Esta tela continua no ar até lá.
    if(Iniciar(j, erro)) { g_abrir = 2; g.sair = true; }
    else Avisar("Não consegui abrir", erro);
}

void Favoritar(const Jogo &j) {
    Tocar(SomEntrar);
    Uso &u = g_usos[j.Chave()];
    u.favorito = !u.favorito;
    Recado(u.favorito ? "Adicionado aos favoritos" : "Removido dos favoritos");
    SalvarUsos();
    Refiltrar();
}

void OpcoesDoJogo(const Jogo &j) {
    std::vector<Opcao> op;
    const bool fav = UsoDe(j).favorito, hd = j.Instalado();
    op.push_back(Opcao{"Abrir", [j]() { Abrir(j); }, false});
    op.push_back(Opcao{fav ? "Tirar dos favoritos" : "Adicionar aos favoritos", [j]() { Favoritar(j); }, false});
    if(!TituloAberto()) op.push_back(Opcao{"Detalhes e troféus", [j]() { AbrirTitulo(j); }, false});
    if(hd) op.push_back(Opcao{"Desinstalar", [j]() {
        std::vector<Opcao> c;
        c.push_back(Opcao{"Manter instalado", std::function<void()>(), false});
        c.push_back(Opcao{"Desinstalar", [j]() {
            if(AlgoInstalando()) { Recado("Espere a instalação terminar", true); return; }
            Recado("Desinstalando " + j.nome);
            Desinstalar(j);
        }, true});
        AbrirMenu("Desinstalar " + j.nome + "?", "Os arquivos do título são apagados do disco. Os saves continuam.", c);
    }, true});
    AbrirMenu(j.nome, "", op);
}

u32 PosicaoDeJogos() { return Juntar(Juntar(g_filtro, g_foco), g_acao); }
u32 PosicaoDaBiblioteca() { return Juntar(Juntar(Juntar(g_bFiltro, g_bFoco), g_bLado), u32(g_busca.size())); }
void TratarJogos(u32 b) {
    const int n = int(g_fila.size());
    if(b & (BL1 | BR1)) { g_filtro = TrocarFiltro(g_filtro, b & BR1 ? 1 : -1); g_foco = 0; g_pos = 0; g_acao = -1; Refiltrar(); return; }
    if(g.jogos.empty()) { if(b & BCima) SubirAoTopo(); if(b & BX) IrPara(AbaJogos); return; }
    if(g_acao < 0) {
        if((b & BEsq) && g_foco > 0) --g_foco;
        if((b & BDir) && g_foco < n) ++g_foco;
        if(b & BCima) { SubirAoTopo(); return; }
    }
    const Jogo *q = Atual();
    if(!q) {
        if(b & BX) { g_bFiltro = g_filtro; g_busca.clear(); g_bFoco = 0; g_bLado = false; Refiltrar(); IrPara(AbaBiblioteca); }
        return;
    }
    const Jogo j = *q;
    if(g_acao < 0) { if(b & BBaixo) { g_acao = AcaoAbrir; return; } }
    else {
        if((b & BEsq) && g_acao > 0) --g_acao;
        if((b & BDir) && g_acao + 1 < AcaoTotal) ++g_acao;
        if(b & (BCima | BO)) { g_acao = -1; return; }
        if((b & BX) && g_acao == AcaoFavorito) { Favoritar(j); return; }
        if((b & BX) && g_acao == AcaoDetalhes) { AbrirTitulo(j); return; }
        if((b & BX) && g_acao == AcaoOpcoes) { OpcoesDoJogo(j); return; }
    }
    if(b & BX) Abrir(j);
    else if(b & BSelect) AbrirTitulo(j);
    else if(b & BTriangulo) OpcoesDoJogo(j);
    else if(b & BQuadrado) Favoritar(j);
}

namespace {
void Filtros() {
    float x = kMargem;
    for(int f = 0; f < FiltroTotal; ++f) {
        const int n = Contar(f);
        if(f != FiltroTodos && n == 0) continue;
        char t[16];
        snprintf(t, sizeof t, "%d", n);
        const std::string nome = NomeDoFiltro(f);
        const float wn = LarguraTexto(FPequena, nome), w = wn + LarguraTexto(FMini, t) + 36;
        const bool on = f == g_filtro;
        if(on) Vidro(x, 84, w, 30, 15, 1);
        Texto(FPequena, x + 14, 84 + (30 - AlturaLinha(FPequena)) / 2, nome, on ? kTexto : kTexto2);
        Texto(FMini, x + 22 + wn, 84 + (30 - AlturaLinha(FMini)) / 2 + 1, t, on ? kTexto2 : kTexto3);
        x += w + 8;
    }
}

// A fileira: o título em foco cresce para a direita e para baixo, e o nome dele fica ao lado.
float Fileira(float dt) {
    const int n = int(g_fila.size());
    g_pos = Aproximar(g_pos, float(g_foco), dt, 15);
    const float w0 = 96, w1 = 160, vao = 12, topo = 130;
    float dir = 0;
    for(int k = 0; k <= n; ++k) {
        const float d = k - g_pos;
        if(d < -1.6f || d > 11) continue;
        const float perto = std::max(0.0f, 1 - std::fabs(d));
        const float x = kMargem + d * (w0 + vao) + (w1 - w0) * std::min(1.0f, std::max(0.0f, d)), w = w0 + (w1 - w0) * perto;
        // Quem sai pela esquerda desaparece antes de encostar na borda.
        const float alfa = d < 0 ? std::max(0.0f, 1 + d * 0.85f) : 1, foco = perto > 0.5f && g_acao < 0 ? (perto - 0.5f) * 2 : 0;
        if(k < n) {
            const Jogo &q = g.jogos[g_fila[k]];
            DesenharCapa(Pedir(CapaDe(q)), x, topo, w, w, q.nome, foco, alfa);
            if(UsoDe(q).favorito) { RetRedondo(x + w - 28, topo + 6, 22, 22, 11, ComAlfa(0x04060CB0, alfa)); Icone(SEstrelaCheia, x + w - 24, topo + 10, 14, ComAlfa(kOliva, alfa)); }
        } else {
            Vidro(x, topo, w, w, w / 8, 0.35f, alfa);
            const float ic = w * 0.36f;
            Icone(SBiblioteca, x + (w - ic) / 2, topo + (w - ic) / 2, ic, ComAlfa(kTexto, alfa));
            if(foco > 0.01f && g_focoAceso) Foco(x - 4, topo - 4, w + 8, w + 8, w / 8 + 4, g_relogio, foco * alfa);
        }
        if(k == g_foco) dir = x + w;
    }
    return std::max(dir, kMargem + w1) + 22;
}

void Acoes(const Jogo &j, float dt) {
    const float y = 356, h = 48;
    const bool fav = UsoDe(j).favorito;
    const std::string nome[] = {"Abrir", fav ? "Tirar dos favoritos" : "Favoritar", "Detalhes e troféus", "Opções"};
    const Simbolo s[] = {SJogos, fav ? SEstrelaCheia : SEstrela, SInfo, SPontos};
    const bool cheio = g_acao <= AcaoAbrir;
    const float w = LarguraTexto(FBotao, nome[0]) + 88;
    if(cheio) RetRedondo(kMargem, y, w, h, h / 2, kTexto);
    else Vidro(kMargem, y, w, h, h / 2, 0.5f);
    DesenharBotao(BX, kMargem + 26, y + 11, 26, cheio ? 0x2A3144FF : 0xFFFFFFB0);
    Texto(FBotao, kMargem + 62, y + (h - AlturaLinha(FBotao)) / 2, nome[0], cheio ? kEscuro : kTexto);
    if(g_acao == AcaoAbrir && g_focoAceso) Foco(kMargem - 4, y - 4, w + 8, h + 8, h / 2 + 4, g_relogio, 1);
    float x = kMargem + w + 12;
    for(int i = AcaoFavorito; i < AcaoTotal; ++i) {
        g_abre[i] = Aproximar(g_abre[i], g_acao == i ? 1 : 0, dt, 16);
        x += BotaoDeIcone(s[i], nome[i], x, y, h, g_abre[i], g_acao == i, i == AcaoFavorito && fav ? kOliva : kTexto) + 12;
    }
}
}

void DesenharJogos(float dt) {
    if(g.jogos.empty()) { SemJogos(); if(g.carregou) Dicas({{BX, "Descobrir jogos"}, {BR2, "Próxima tela"}}); return; }
    const Jogo *j = Atual();
    Filtros();
    const float tx = Fileira(dt);
    if(!j) {
        char t[64];
        snprintf(t, sizeof t, g.jogos.size() == 1 ? "%d título, com filtros e busca" : "%d títulos, com filtros e busca", int(g.jogos.size()));
        Texto(FTitulo, tx, 238, "Biblioteca", kTexto);
        Texto(FCorpo, kMargem, 312, t, kTexto2);
        const float w = LarguraTexto(FBotao, "Abrir") + 88;
        RetRedondo(kMargem, 356, w, 48, 24, kTexto);
        DesenharBotao(BX, kMargem + 26, 367, 26, 0x2A3144FF);
        Texto(FBotao, kMargem + 62, 356 + (48 - AlturaLinha(FBotao)) / 2, "Abrir", kEscuro);
        // O resumo de tudo o que está no console, no lugar das informações de um título.
        u64 jogado = 0;
        for(const auto &u : g_usos) jogado += u.second.segundos;
        int ganhos = 0, platinas = 0;
        for(const Conjunto &c : g.trofeus) { ganhos += c.Ganhos(); platinas += c.Ganhos(Platina); }
        Cartao(kMargem, "Tempo de jogo", TempoDeJogo(jogado));
        snprintf(t, sizeof t, "%d", ganhos);
        Cartao(kMargem + 230, "Troféus conquistados", t);
        snprintf(t, sizeof t, "%d", platinas);
        Cartao(kMargem + 460, "Platinas", t);
        snprintf(t, sizeof t, "%d", Contar(FiltroFavoritos));
        Cartao(kMargem + 690, "Favoritos", t);
        Dicas({{BX, "Abrir a Biblioteca"}, {BL1, ""}, {BR1, "Filtro"}});
        return;
    }
    const float ws = Selo(tx, 250, SistemaDoTipo(j->tipo));
    Texto(FTitulo, tx + ws + 14, 238, j->nome, kTexto, 1280 - kMargem - tx - ws - 14);

    const Uso u = UsoDe(*j);
    const Conjunto *tr = TrofeusDe(*j);
    std::string sub = NomeDoTipo(j->tipo);
    if(!j->id.empty()) sub += "   " + j->id;
    const std::string resumo = ResumoDe(j->id);
    if(!resumo.empty()) sub += "   " + resumo;
    const float we = j->tipo != TipoApp || j->nota ? Etiqueta(kMargem, 314, j->nota, 1, 22) + 16 : 0;
    Texto(FCorpo, kMargem + we, 312, sub, kTexto2, 1280 - 2 * kMargem - we);
    Acoes(*j, dt);

    Cartao(kMargem, "Tempo de jogo", TempoDeJogo(u.segundos));
    Cartao(kMargem + 230, "Última vez", QuandoLegivel(u.ultima, Agora()));
    std::string trofeus = j->trofeus.empty() ? "Não tem" : "0%";
    if(tr) {
        char v[40];
        snprintf(v, sizeof v, "%d%%   %d de %d", tr->Porcento(), tr->Ganhos(), tr->Total());
        trofeus = v;
    }
    Cartao(kMargem + 460, "Troféus", trofeus);
    if(tr) Barra(kMargem + 478, 634, 178, tr->Porcento() / 100.0f, kOliva);
    Cartao(kMargem + 690, "Versão", j->versao.empty() ? "Não informada" : j->versao);
    if(j->tamanho) Cartao(kMargem + 920, "Tamanho", TamanhoLegivel(j->tamanho));
    Dicas({{BSelect, "Detalhes"}, {BQuadrado, "Favorito"}, {BTriangulo, "Opções"}, {BL1, ""}, {BR1, "Filtro"}});
}

void TratarBiblioteca(u32 b) {
    const int n = int(g_grade.size());
    int passo = b & (BL1 | BR1) ? (b & BR1 ? 1 : -1) : 0;
    if(g_bLado) {
        if((b & BCima) && g_bFiltro == FiltroTodos) { SubirAoTopo(); return; }
        if(b & BCima) passo = -1;
        int ultimo = FiltroTotal - 1;
        while(ultimo > FiltroTodos && Contar(ultimo) == 0) --ultimo;
        if((b & BBaixo) && g_bFiltro < ultimo) passo = 1;
        if((b & (BDir | BX)) && n) { g_bLado = false; return; }
    }
    if(passo) { g_bFiltro = TrocarFiltro(g_bFiltro, passo); g_bFoco = 0; Refiltrar(); return; }
    if(!g_bLado) {
        if(b & BEsq) { if(g_bFoco % kCol > 0) --g_bFoco; else g_bLado = true; }
        if((b & BDir) && g_bFoco % kCol < kCol - 1 && g_bFoco + 1 < n) ++g_bFoco;
        if(b & BCima) { if(g_bFoco >= kCol) g_bFoco -= kCol; else SubirAoTopo(); }
        if((b & BBaixo) && g_bFoco / kCol < (n - 1) / kCol) g_bFoco = std::min(n - 1, g_bFoco + kCol);
    }
    if(b & BSelect) { if(Teclado("Buscar na biblioteca", g_busca)) { g_bFoco = 0; g_bLado = false; Refiltrar(); } return; }
    if((b & BO) && !g_busca.empty()) { g_busca.clear(); g_bFoco = 0; Refiltrar(); return; }
    if(g_bLado || g_bFoco >= n) return;
    const Jogo j = g.jogos[g_grade[g_bFoco]];
    if(b & BX) Abrir(j);
    else if(b & BTriangulo) OpcoesDoJogo(j);
    else if(b & BQuadrado) Favoritar(j);
}

void DesenharBiblioteca(float dt) {
    if(g.jogos.empty()) { SemJogos(); return; }
    const int n = int(g_grade.size());
    const float gx = 341, gy = 156, cw = 156, ch = 156, passoX = 177, passoY = 250;
    const int linhas = (n + kCol - 1) / kCol, linha = g_bFoco / kCol;
    // Cabem duas linhas: a do foco fica embaixo, com a anterior à vista.
    const float alvo = linhas > 2 && linha > 0 ? (linha - 1) * passoY : 0;
    g_bRola = Aproximar(g_bRola, alvo, dt, 14);
    for(int k = 0; k < n; ++k) {
        const float x = gx + (k % kCol) * passoX, y = gy + (k / kCol) * passoY - g_bRola;
        if(y < -passoY || y > 720) continue;
        const Jogo &q = g.jogos[g_grade[k]];
        const bool f = k == g_bFoco && !g_bLado;
        // Some por baixo do título ao rolar, em vez de passar por cima dele.
        const float a = y < gy ? std::max(0.0f, 1 - (gy - y) / 70) : 1;
        DesenharCapa(Pedir(CapaDe(q)), x, y, cw, ch, q.nome, f ? 1 : 0, a);
        if(UsoDe(q).favorito) { RetRedondo(x + cw - 28, y + 6, 22, 22, 11, ComAlfa(0x04060CB0, a)); Icone(SEstrelaCheia, x + cw - 24, y + 10, 14, ComAlfa(kOliva, a)); }
        Texto(FPequena, x + 2, y + ch + 9, q.nome, ComAlfa(f ? kTexto : 0xFFFFFFD0, a), cw - 4);
        std::string sub = NomeDoTipo(q.tipo);
        const u64 seg = UsoDe(q).segundos;
        const Conjunto *tr = TrofeusDe(q);
        if(seg >= 60) sub = TempoDeJogo(seg);
        if(tr) { char v[12]; snprintf(v, sizeof v, "   %d%%", tr->Porcento()); sub += v; }
        Texto(FMini, x + 2, y + ch + 32, sub, ComAlfa(kTexto3, a), cw - 4);
        if(q.tipo != TipoApp || q.nota) Etiqueta(x + 2, y + ch + 52, q.nota, a);
    }

    Texto(FTitulo, kMargem, 92, "Biblioteca", kTexto);
    char t[80];
    snprintf(t, sizeof t, n == 1 ? "%d item" : "%d itens", n);
    const std::string cab = g_busca.empty() ? NomeDoFiltro(g_bFiltro) : "Busca: " + g_busca;
    const float wt = Texto(FMedia, gx, 98, cab, kTexto, 560);
    Texto(FPequena, gx + wt + 14, 106, t, kTexto2);
    for(int f = 0; f < FiltroTotal; ++f) {
        const int q = Contar(f);
        snprintf(t, sizeof t, "%d", q);
        ItemLateral(SimboloDoFiltro(f), NomeDoFiltro(f), t, 156 + f * 50, f == g_bFiltro, f == g_bFiltro && g_bLado, q == 0);
    }
    if(n == 0) Vazio(g_busca.empty() ? "Nada neste filtro" : "Nenhum resultado", g_busca.empty() ? "Use L1 e R1 para trocar." : "Aperte SELECT para buscar outra coisa.", 780, 300);
    Rodape();
    std::vector<Dica> d;
    if(n && !g_bLado) d = {{BX, "Abrir"}, {BTriangulo, "Opções"}};
    d.insert(d.end(), {{BSelect, "Buscar"}, {BL1, ""}, {BR1, "Filtro"}});
    if(!g_busca.empty()) d.push_back(Dica{BO, "Limpar busca"});
    Dicas(d);
}

}
