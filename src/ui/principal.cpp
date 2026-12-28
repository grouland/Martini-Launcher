// Entrada do programa: liga tudo, desenha a barra do alto e troca de tela.
#include "telas.hpp"
#include "atualizador.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sys/process.h>
#include "../core/texto.hpp"
#include "../ps3/console.hpp"
#include "../ps3/rede.hpp"

SYS_PROCESS_PARAM(1001, 0x100000)

namespace martini {

Estado g;

namespace {
Textura g_logo;
float g_abas[AbaTotal] = {0}, g_mostra = 0, g_entra = 1;
u64 g_ultimo = 0, g_livre = 0, g_livreEm = 0;
int g_fuso = 0;

// Um ícone da barra. Quem está com o controle, ou acabou de ser aberto, mostra o nome.
float IconeDoTopo(int i, float x, float dt) {
    static const char *n[] = {"Jogos", "Biblioteca", "Troféus", "Loja", "Downloads", "Ajustes"};
    static const Simbolo s[] = {SJogos, SBiblioteca, STrofeus, SLoja, SDownloads, SAjustes};
    const bool on = i == g.aba, foco = i == g.topo;
    g_abas[i] = Aproximar(g_abas[i], foco || (g.topo < 0 && on && g_mostra > 0) ? 1 : 0, dt, 16);
    float w = 44;
    if(g_abas[i] > 0.02f) w = BotaoDeIcone(s[i], n[i], x, 20, 44, g_abas[i], foco, kTexto);
    else Icone(s[i], x + 11, 31, 22, on ? kTexto : 0xFFFFFF90);
    if(on && g_abas[i] < 0.5f) RetRedondo(x + 19, 62, 6, 6, 3, kTexto);
    const int k = i == AbaDownloads ? EmAndamento() : i == AbaAjustes && HaVersaoNova() ? 1 : 0;
    if(k) {
        char t[8];
        snprintf(t, sizeof t, "%d", k);
        const float wk = std::max(18.0f, LarguraTexto(FMini, t) + 10);
        RetRedondo(x + 27, 18, wk, 18, 9, kOliva);
        Texto(FMini, x + 27 + (wk - LarguraTexto(FMini, t)) / 2, 18 + (18 - AlturaLinha(FMini)) / 2, t, kEscuro);
    }
    return w;
}

// À esquerda, onde se joga; à direita, o que cuida do console: downloads, ajustes, estado e hora.
void Topo(float dt) {
    g_mostra = std::max(0.0f, g_mostra - dt);
    if(g_logo.pixels) Imagem(g_logo, kMargem - 4, 24, 36, 36);
    float x = kMargem + 48;
    DesenharBotao(BL2, x, 30, 24, 0xFFFFFF90);
    x += 36;
    for(int i = AbaJogos; i <= AbaLoja; ++i) x += IconeDoTopo(i, x, dt) + 8;
    DesenharBotao(BR2, x + 4, 30, 24, 0xFFFFFF90);

    const u64 s = Agora();
    if(!g_livreEm || s - g_livreEm > 10) { g_livreEm = s; g_livre = EspacoLivre(); g_fuso = MinutosDoFuso(); }
    const u32 m = u32((s / 60 + g_fuso) % 1440);
    char h[8];
    snprintf(h, sizeof h, "%02u:%02u", (unsigned)(m / 60), (unsigned)(m % 60));
    float d = 1280 - kMargem - LarguraTexto(FMedia, h);
    Texto(FMedia, d, 24, h, kTexto);
    const std::string l = TamanhoLegivel(g_livre) + " livres";
    d -= LarguraTexto(FPequena, l) + 24;
    Texto(FPequena, d, 31, l, kTexto2);
    const std::string e = Console().hen ? "HEN" : Console().cobra ? "Cobra" : "Sem HEN";
    d -= LarguraTexto(FPequena, e) + 24;
    Texto(FPequena, d, 31, e, kTexto2);
    RetRedondo(d - 16, 38, 8, 8, 4, Console().cobra ? kOliva : kErro);
    d -= 40;
    static float w[2] = {44, 44};  // a largura do quadro anterior basta para alinhar pela direita
    d -= w[1];
    const float xa = d, xd = d - 8 - w[0];
    w[1] = IconeDoTopo(AbaAjustes, xa, dt);
    w[0] = IconeDoTopo(AbaDownloads, xd, dt);
}

void Quadro() {
    const u64 agora = Milis();
    float dt = g_ultimo ? (agora - g_ultimo) / 1000.0f : 0.016f;
    g_ultimo = agora;
    if(dt > 0.05f) dt = 0.05f;
    g.tempo += dt;
    g_relogio = g.tempo;
    AvancarImagens(dt);
    std::string nome;
    bool ok = false;
    if(DesinstalacaoPronta(nome, ok)) Recado(ok ? nome + " foi desinstalado" : "Não consegui apagar todos os arquivos de " + nome, !ok);
    if(VarreduraPronta(g.jogos)) { g.carregou = true; BibliotecaMudou(); }

    if(TrofeusProntos(g.trofeus))
        std::stable_sort(g.trofeus.begin(), g.trofeus.end(), [](const Conjunto &a, const Conjunto &b) { return a.Ultimo() > b.Ultimo(); });

    ComecarQuadro(kFundo);
    // Brilho discreto de fundo, para as abas sem imagem não ficarem chapadas.
    Brilho(860 + std::sin(g.tempo * 0.13f) * 90, -160, 420, 320, 380, 0x3B4A8A70);
    Brilho(-80 + std::cos(g.tempo * 0.11f) * 80, 480, 360, 260, 340, 0x5A6B2A58);
    if(TituloAberto()) DesenharTitulo(dt);
    else DesenharAmbiente(dt);
    g_focoAceso = g.topo < 0;
    if(!TituloAberto()) switch(g.aba) {
        case AbaJogos: DesenharJogos(dt); break;
        case AbaBiblioteca: DesenharBiblioteca(dt); break;
        case AbaTrofeus: DesenharTrofeus(dt); break;
        case AbaLoja: DesenharLoja(dt); break;
        case AbaDownloads: DesenharDownloads(dt); break;
        case AbaAjustes: DesenharAjustes(dt); break;
    }
    g_focoAceso = true;
    // Troca de aba: a tela nova surge do escuro, sem deslocar o conteúdo.
    g_entra = Aproximar(g_entra, 0, dt, 12);
    if(g_entra > 0.01f) FundoDesfocado(TituloAberto() ? 0 : 70, TituloAberto() ? 720 : 650, g_entra, g_entra);
    if(!TituloAberto()) Topo(dt);
    DesenharModal(dt);
    DesenharTeclado(dt);
    DesenharAbertura(dt);
    DesenharRecado(dt);
    TerminarQuadro();
#ifdef MARTINI_TESTE
    const std::string f = FotoPedida();
    if(!f.empty()) Registrar("foto %s: %s", f.c_str(), SalvarQuadro(std::string(kPasta) + "/" + f + ".png") ? "ok" : "falhou");
#endif
}

}

void Escurecer() { g_entra = 1; }
void IrPara(int a) { g.topo = -1; if(a != g.aba) { g.aba = a; g_mostra = 1.6f; Escurecer(); } }
void SubirAoTopo() { g.topo = g.aba; }

namespace {
void OferecerInicio() {
    g_config.perguntouInicio = true;
    SalvarConfig();
    std::vector<Opcao> op;
    op.push_back(Opcao{"Sim, abrir com o console", []() { MudarInicio(true); }, false});
    op.push_back(Opcao{"Agora não", std::function<void()>(), false});
    AbrirMenu("Deixar o Martini como tela inicial?", "Toda vez que o HEN for ativado, o Martini abre sozinho. Ao fechar um jogo, o console volta para cá. "
              "Quando quiser ficar no menu do PS3, aperte R2 durante o aviso. Você pode mudar isso em Ajustes.", op);
}
}
void DesenharQuadro() { Quadro(); }

// Só o logo, enquanto as letras e as imagens são preparadas.
void Apresentar() {
    for(int i = 0; i < 2; ++i) { ComecarQuadro(kFundo); Imagem(g_logo, 586, 306, 108, 108); TerminarQuadro(); }
#ifdef MARTINI_TESTE
    SalvarQuadro(std::string(kPasta) + "/abertura.png");
#endif
}

void Rodar() {
    const u64 t0 = Milis();
    IniciarSistema();
    Registrar("Martini Launcher " MARTINI_VERSAO);
    CarregarConfig();
    if(AplicarPendente()) { Reabrir(); return; }
    DetectarConsole();
    IniciarControle();
    if(!IniciarVideo()) { Registrar("o vídeo não abriu"); return; }
    CarregarPng(std::string(kPasta) + "/logo.png", g_logo);
    Apresentar();
    Registrar("logo na tela em %d ms", int(Milis() - t0));
    if(!IniciarTexto()) { Registrar("as letras não abriram"); return; }
    CarregarBotoes();
    IniciarImagens();
    CriarTarefa("rede", IniciarRede);
    IniciarAtualizador();
    IniciarServicos();
    Registrar("pronto em %d ms", int(Milis() - t0));
    int quadros = 0;
    while(!PediuSair() && !g.sair && !PrecisaReabrir()) {
        std::string titulo, texto;
        bool erro = false;
        if(!ModalAberto() && AvisoDaAtualizacao(titulo, texto, erro)) { if(titulo.empty()) Recado(texto, erro); else Avisar(titulo, texto); }
        if(!ModalAberto() && g.carregou && !g_config.perguntouInicio && Modulo() == ModuloAtivo) OferecerInicio();
        const u32 b = LerControle();
        if(b && !Abrindo()) {
            if(ModalAberto()) TratarModal(b);
            else if(TituloAberto()) TratarTitulo(b);
            else if(b & BL2) IrPara((g.aba + AbaTotal - 1) % AbaTotal);
            else if(b & BR2) IrPara((g.aba + 1) % AbaTotal);
            else if(b & BStart) IrPara(AbaAjustes);
            else if(g.topo >= 0) {
                if((b & BEsq) && g.topo > 0) --g.topo;
                if((b & BDir) && g.topo + 1 < AbaTotal) ++g.topo;
                if(b & BX) IrPara(g.topo);
                else if(b & (BBaixo | BO)) g.topo = -1;
            }
            else switch(g.aba) {
                case AbaJogos: TratarJogos(b); break;
                case AbaBiblioteca: TratarBiblioteca(b); break;
                case AbaTrofeus: TratarTrofeus(b); break;
                case AbaLoja: TratarLoja(b); break;
                case AbaDownloads: TratarDownloads(b); break;
                case AbaAjustes: TratarAjustes(b); break;
            }
        }
        Quadro();
        // Só depois de desenhar de verdade: se a tela não vier, o módulo do menu para de insistir.
        if(++quadros == 30) { ConfirmarAbertura(); Registrar("tela no ar em %d ms", int(Milis() - t0)); }
    }
    EncerrarServicos();
    if(PrecisaReabrir() && !PediuSair()) Reabrir();
    Registrar("saindo");
}

}

int main() {
    martini::Rodar();
    // Sem esperar as tarefas: um download preso na rede seguraria a saída. A fila já está gravada.
    sysProcessExit(0);
    return 0;
}
