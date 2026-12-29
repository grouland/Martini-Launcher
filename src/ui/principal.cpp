// Entrada do programa: liga tudo, desenha a barra do alto e troca de tela.
#include "telas.hpp"
#include "atualizador.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sys/process.h>
#include "../core/texto.hpp"
#include "../core/webman.hpp"
#include "../ps3/console.hpp"
#include "../ps3/rede.hpp"
#include "../ps3/som.hpp"

SYS_PROCESS_PARAM(1001, 0x100000)

namespace martini {

Estado g;

namespace {
Textura g_logo;
float g_abas[AbaTotal + 1] = {0}, g_mostra = 0, g_entra = 1;
u64 g_ultimo = 0, g_livre = 0, g_livreEm = 0;
int g_fuso = 0;
bool g_suspenso = false, g_cortado = false;
float g_suspensoHa = 0;   // segundos desde que a tela apagou
u64 g_acordou = 0;

// Um ícone da barra. Quem está com o controle, ou acabou de ser aberto, mostra o nome.
float IconeDoTopo(int i, float x, float dt) {
    static const char *n[] = {"Início", "Biblioteca", "Troféus", "Jogos", "Homebrews", "Downloads", "Ajustes", "Desligar"};
    static const Simbolo s[] = {SInicio, SBiblioteca, STrofeus, SJogos, SHomebrew, SDownloads, SAjustes, SEnergia};
    const bool on = i == g.aba, foco = i == g.topo;
    g_abas[i] = Aproximar(g_abas[i], foco || (g.topo < 0 && on && g_mostra > 0) ? 1 : 0, dt, 16);
    float w = 44;
    if(g_abas[i] > 0.02f) w = BotaoDeIcone(s[i], n[i], x, 20, 44, g_abas[i], foco, kTexto);
    else Icone(s[i], x + 11, 31, 22, on ? kTexto : 0xFFFFFF90);
    if(on && g_abas[i] < 0.5f) RetRedondo(x + 19, 62, 6, 6, 3, kTexto);
    const int k = i == AbaDownloads ? EmAndamento() + Prontos() : i == AbaAjustes && HaVersaoNova() ? 1 : 0;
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
    for(int i = AbaInicio; i <= AbaHomebrews; ++i) x += IconeDoTopo(i, x, dt) + 8;
    DesenharBotao(BR2, x + 4, 30, 24, 0xFFFFFF90);

    const u64 s = Agora();
    if(!g_livreEm || s - g_livreEm > 10) { g_livreEm = s; g_fuso = MinutosDoFuso(); }
    g_livre = LivreNoDisco();
    const u32 m = u32((s / 60 + g_fuso) % 1440);
    char h[8];
    snprintf(h, sizeof h, "%02u:%02u", (unsigned)(m / 60), (unsigned)(m % 60));
    float d = 1280 - kMargem - LarguraTexto(FMedia, h);
    Texto(FMedia, d, 24, h, kTexto);
    const std::string l = g_livre ? TamanhoLegivel(g_livre) + " livres" : "";
    d -= LarguraTexto(FPequena, l) + 24;
    Texto(FPequena, d, 31, l, kTexto2);
    const std::string e = Console().hen ? "HEN" : Console().cobra ? "Cobra" : "Sem HEN";
    d -= LarguraTexto(FPequena, e) + 24;
    Texto(FPequena, d, 31, e, kTexto2);
    RetRedondo(d - 16, 38, 8, 8, 4, Console().cobra ? kOliva : kErro);
    d -= 40;
    static float w[3] = {44, 44, 44};  // a largura do quadro anterior basta para alinhar pela direita
    d -= w[2];
    const float xe = d;
    d -= 8 + w[1];
    const float xa = d, xd = d - 8 - w[0];
    w[2] = IconeDoTopo(AbaTotal, xe, dt);
    w[1] = IconeDoTopo(AbaAjustes, xa, dt);
    w[0] = IconeDoTopo(AbaDownloads, xd, dt);
}

// A tela aberta e a barra do alto: tudo o que um painel cobre.
void Conteudo(float dt) {
    g_focoAceso = g.topo < 0;
    if(TituloAberto()) DesenharTitulo(dt);
    else switch(g.aba) {
        case AbaInicio: DesenharJogos(dt); break;
        case AbaJogos:
        case AbaHomebrews: DesenharDescobrir(dt); break;
        case AbaBiblioteca: DesenharBiblioteca(dt); break;
        case AbaTrofeus: DesenharTrofeus(dt); break;
        case AbaDownloads: DesenharDownloads(dt); break;
        case AbaAjustes: DesenharAjustes(dt); break;
    }
    g_focoAceso = true;
    // Troca de aba: a tela nova surge do escuro, sem deslocar o conteúdo.
    g_entra = Aproximar(g_entra, 0, dt, 12);
    if(g_entra > 0.01f) FundoDesfocado(TituloAberto() ? 0 : 70, TituloAberto() ? 720 : 650, g_entra, g_entra);
    if(!TituloAberto()) Topo(dt);
}

void Fps() {
    char t[24];
    snprintf(t, sizeof t, "%.0f fps  %s", QuadrosPorSegundo(), ResolucaoAtual().c_str());
    const float w = LarguraTexto(FMini, t) + 16;
    Ret(0, 0, w, 20, 0x000000A0);
    Texto(FMini, 8, 1, t, kOliva);
}

// Na resolução automática, uma tela que não chega a 60 quadros por segundo em 1080p abre em 720p da próxima vez.
void VigiarFluidez() {
    static u64 vez = 0;
    static float soma = 0;
    static int n = 0, inicio = 0;
    if(g_config.resolucao != ResolucaoAutomatica || g_config.telaLenta || ResolucaoAtual() != "1080p" || Agora() == vez || Agora() - g_acordou < 4) return;
    vez = Agora();
    if(++inicio <= 10) return;  // a abertura lê o disco inteiro e não serve de medida
    soma += QuadrosPorSegundo();
    if(++n < 20) return;
    const float media = soma / n;
    soma = 0;
    n = 0;
    if(media >= 57) return;
    Registrar("video: média de %.1f quadros em 1080p; a próxima abertura será em 720p", media);
    g_config.telaLenta = true;
    SalvarConfig();
    Recado("Para ficar mais fluido, o Martini vai abrir em 720p da próxima vez");
}

void Fotografar() {
#ifdef MARTINI_TESTE
    if(Filmando() && FilmarQuadro(std::string(kPasta) + "/filme.rgb")) Filmando(true);
    const std::string f = FotoPedida();
    if(!f.empty()) Registrar("foto %s: %s", f.c_str(), SalvarQuadro(std::string(kPasta) + "/" + f + ".png") ? "ok" : "falhou");
#endif
}

// Suspenso: depois do aviso, o módulo corta o HDMI e nada mais é desenhado; o chip gráfico esfria. Sem o módulo, tela preta.
void QuadroSuspenso(u32 botoes) {
    if(botoes || MenuDoSistemaAberto()) {
        if(g_cortado) { CortarTela(false); Dormir(1200); ReacenderVideo(); }  // o módulo olha o arquivo várias vezes por segundo
        g_suspenso = g_cortado = false;
        g_acordou = Agora();
        g_ultimo = 0;
        Escurecer();
        Registrar("de volta da suspensão");
        return;
    }
    g_suspensoHa += 0.05f;
    if(g_cortado) { Dormir(100); return; }
    if(g_suspensoHa >= 4) g_cortado = CortarTela(true);
    ComecarQuadro(0x000000FF);
    Ret(0, 0, 1280, 720, 0x000000FF);
    const float a = std::min(1.0f, 4 - g_suspensoHa);
    const std::string s = "Console suspenso. Aperte qualquer botão para voltar";
    if(a > 0) Texto(FCorpo, 640 - LarguraTexto(FCorpo, s) / 2, 345, s, ComAlfa(kTexto2, a));
    TerminarQuadro();
    Fotografar();
    Dormir(50);
}

void VerForaDoMenu();
void Quadro() {
    const u64 agora = Micros();
    float dt = g_ultimo ? (agora - g_ultimo) / 1000000.0f : 0.016f;
    g_ultimo = agora;
    if(dt > 0.05f) dt = 0.05f;
#ifdef MARTINI_TESTE
    if(Filmando()) dt = 1 / 30.0f;  // gravar atrasa o quadro; assim o vídeo sai a 30 por segundo, no ritmo certo
#endif
    g.tempo += dt;
    g_relogio = g.tempo;
    AvancarImagens(dt);
    std::string nome;
    bool ok = false;
    if(DesinstalacaoPronta(nome, ok)) Recado(ok ? nome + " foi desinstalado" : "Não consegui apagar todos os arquivos de " + nome, !ok);
    if(VarreduraPronta(g.jogos)) { g.carregou = true; BibliotecaMudou(); VerForaDoMenu(); }

    if(TrofeusProntos(g.trofeus))
        std::stable_sort(g.trofeus.begin(), g.trofeus.end(), [](const Conjunto &a, const Conjunto &b) { return a.Ultimo() > b.Ultimo(); });

    // Atrás de um painel já aberto só há o véu, que é uma imagem pronta.
    const bool soVeu = Coberto() && (ModalAberto() || TecladoAberto());
    if(!soVeu) {
        if(TituloAberto()) CenaDoTitulo(dt);
        else if(TemCenaDeJogo()) CenaDoJogo(dt);
        else CenaAmbiente(dt);
    }
    ComecarQuadro(kFundo, soVeu);
    if(!soVeu) Conteudo(dt);
    DesenharModal(dt);
    DesenharTeclado(dt);
    DesenharAbertura(dt);
    DesenharRecado(dt);
    if(g_config.mostrarFps) Fps();
    TerminarQuadro();
    Fotografar();
}

}

// Brilho discreto, para o fundo sem imagem não ficar chapado.
void LuzesDeFundo(float t) {
    Brilho(860 + std::sin(t * 0.13f) * 90, -160, 420, 320, 380, 0x3B4A8A70);
    Brilho(-80 + std::cos(t * 0.11f) * 80, 480, 360, 260, 340, 0x5A6B2A58);
}
void Escurecer() { g_entra = 1; }
void IrPara(int a) { g.topo = -1; if(a != g.aba) { if(g.aba == AbaAjustes) FecharCatalogosNosAjustes(); g.aba = a; g_mostra = 1.6f; Escurecer(); } }
void SubirAoTopo() { g.topo = g.aba; }
void Suspender() { g_suspenso = true; g_suspensoHa = 0; Registrar("suspenso"); }

namespace {
u32 Posicao() {
    static u32 (*const telas[])() = {PosicaoDeJogos, PosicaoDaBiblioteca, PosicaoDosTrofeus, PosicaoDeDescobrir, PosicaoDeDescobrir, PosicaoDosDownloads, PosicaoDeAjustes};
    return Juntar(Juntar(g.aba * 16 + g.topo, telas[g.aba]()), Juntar(PosicaoDoModal(), PosicaoDoTitulo()));
}
// Direção que não leva a lugar nenhum avisa uma vez, e não a cada repetição.
void SomDoBotao(u32 b, bool mudou) {
    const bool teclado = HouveTeclado();
    if(HouveAviso()) Tocar(SomAviso);
    else if(teclado || !b) return;
    else if(b & BX) Tocar(SomEntrar);
    else if(b & BO) { if(mudou) Tocar(SomVoltar); }
    else if(b & (BCima | BBaixo | BEsq | BDir)) { if(mudou) Tocar(SomMover); else if(!Repetindo()) Tocar(SomAviso); }
    else if(mudou) Tocar(b & (BL1 | BR1 | BL2 | BR2) ? SomMover : SomEntrar);
}
}
void DesenharQuadro() { Quadro(); }

namespace {
bool g_foraNovo = false;  // a última varredura achou um título fora do menu do PS3 de que a pessoa ainda não sabe
bool FaltaNoMenu(const Jogo &j) { return j.foraDoMenu && !PecaDoWebman(j.id); }
void VerForaDoMenu() {
    std::string todos;
    bool novo = false;
    for(const Jogo &j : g.jogos) if(FaltaNoMenu(j)) {
        const std::string c = j.caminho.substr(j.caminho.rfind('/') + 1) + ",";
        novo = novo || g_config.foraAvisados.find(c) == std::string::npos;
        todos += c;
    }
    g_foraNovo = novo;
    if(!novo && todos != g_config.foraAvisados) { g_config.foraAvisados = todos; SalvarConfig(); }
}
void AvisarForaDoMenu() {
    g_foraNovo = false;
    g_config.foraAvisados.clear();
    std::string nomes;
    int n = 0;
    for(const Jogo &j : g.jogos) if(FaltaNoMenu(j)) {
        g_config.foraAvisados += j.caminho.substr(j.caminho.rfind('/') + 1) + ",";
        if(++n <= 3) nomes += (n > 1 ? ", " : "") + j.nome;
    }
    SalvarConfig();
    if(!n) return;
    if(n > 3) { char t[24]; snprintf(t, sizeof t, " e mais %d", n - 3); nomes += t; }
    RefazerBanco(n == 1 ? "Um jogo não aparece no menu do PS3" : "Há jogos que não aparecem no menu do PS3", nomes + (n == 1 ? " está" : " estão") + " no disco, mas o PS3 ainda não sabe. ");
}
bool g_avisouTrava = false;
void OferecerInstaladorDoWebman() {
    std::vector<Opcao> op;
    op.push_back(Opcao{"Depois", ApagarInstaladorDoWebman, false});
    op.push_back(Opcao{"Instalar e reiniciar", []() {
        if(EmAndamento() || AlgoInstalando()) {
            g_config.webmanInstalando = 1;  // a pergunta volta quando a fila acabar
            Avisar("Espere os downloads", "Instalar o webMAN MOD fecha o Martini e reinicia o console. A pergunta volta quando a fila terminar.");
            return;
        }
        std::string erro;
        if(!MudarAbertura(true, erro)) Registrar("webMAN: %s", erro.c_str());  // na volta, a pergunta aparece de novo
        Jogo j;
        j.id = kInstaladorDoWebman; j.nome = "o instalador do webMAN MOD"; j.caminho = std::string("/dev_hdd0/game/") + kInstaladorDoWebman; j.icone = j.caminho + "/ICON0.PNG";
        j.foraDoMenu = j.livre = true;
        Abrir(j);
    }, false});
    AbrirMenu("webMAN MOD pronto para instalar", "O instalador abre e reinicia o console sozinho. Não aperte nada até lá: com X ou O apertado, ele instala a edição Lite, que não abre o Martini. Depois, ative o HEN.", op);
}
// O instalador do webMAN MOD: oferecido quando termina de ser extraído, e conferido quando o Martini volta. true: mostrou algo.
bool CuidarDoWebman() {
    std::string texto;
    if(g_config.webmanInstalando == 1) {
        const EstadoItem e = EstadoDoInstaladorDoWebman(texto);
        if(e < Concluido || (e == Concluido && (EmAndamento() || AlgoInstalando()))) return false;
        g_config.webmanInstalando = 0;
        SalvarConfig();
        if(e == Concluido) OferecerInstaladorDoWebman();
        else Avisar("O webMAN MOD não foi instalado", texto.empty() ? "O preparo foi interrompido. Tente de novo em Ajustes, HEN." : texto);
        return true;
    }
    if(g_config.webmanInstalando == 2) {
        const Webman &w = WebmanDaqui();
        g_config.webmanInstalando = 0;
        g_config.webmanPerguntado = MARTINI_VERSAO;
        if(w.edicao != WebmanCompleto && !MudarAbertura(false, texto)) Registrar("webMAN: %s", texto.c_str());
        SalvarConfig();
        ApagarInstaladorDoWebman();
        if(w.edicao != WebmanCompleto) Avisar("O webMAN MOD não foi instalado", w.edicao == WebmanLite ? "Entrou a edição Lite, que não abre o Martini. Isso acontece se X ou O estiver apertado na hora. Tente de novo em Ajustes, HEN." : "O instalador dele não terminou. Tente de novo em Ajustes, HEN.");
        else if(w.abre && !w.travou) Avisar("webMAN MOD instalado", "Ele abre o Martini sempre que você ativar o HEN. Segure R1 durante o aviso para ficar no menu do PS3. Para mudar: Ajustes, HEN.");
        else if(!w.travou) AberturaComHen();  // foi aberto pela Biblioteca, ou o comando não pôde ser gravado
        else return false;
        return true;
    }
    if(WebmanDaqui().travou && !g_avisouTrava) {
        g_avisouTrava = true;
        g_config.webmanPerguntado = MARTINI_VERSAO;
        SalvarConfig();
        Avisar("O Martini não abre mais com o HEN", "Na última vez, o console parou enquanto o webMAN MOD abria o Martini, e ele desligou essa opção. Para tentar de novo: Ajustes, HEN.");
        return true;
    }
    // Uma vez por versão: na instalação e em cada atualização.
    if(!Console().hen || g_config.webmanPerguntado == MARTINI_VERSAO) return false;
    g_config.webmanPerguntado = MARTINI_VERSAO;
    SalvarConfig();
    if(WebmanDaqui().abre && WebmanDaqui().edicao == WebmanCompleto) return false;
    AberturaComHen();
    return true;
}
// O que espera uma pergunta, uma de cada vez, com a tela livre.
void Perguntar() {
    std::string titulo, texto;
    bool erro = false;
    if(AvisoDaAtualizacao(titulo, texto, erro)) { if(titulo.empty()) Recado(texto, erro); else Avisar(titulo, texto); return; }
    if(LojasIncluidas(titulo, texto)) { Avisar(titulo, texto); return; }
    if(SaiuDoInicio(texto)) {
        if(texto.empty()) Avisar("Mudou o jeito de abrir com o HEN", "O antigo travava o console junto com o webMAN MOD, e foi retirado. Agora quem abre o Martini é o próprio webMAN MOD, se você quiser.");
        else Avisar("Falta tirar o Martini do início do HEN", texto + " Se o console travar ao ativar o HEN, ative-o com um pendrive que tenha na raiz um boot_plugins.txt vazio, e abra o Martini de novo.");
        return;
    }
    int entraram = 0, faltaram = 0, semCerteza = 0;
    if(EntregaConferida(entraram, faltaram, semCerteza)) {
        char t[80];
        if(faltaram) snprintf(t, sizeof t, faltaram == 1 ? "%d pacote não foi instalado. Veja em Downloads" : "%d pacotes não foram instalados. Veja em Downloads", faltaram);
        else if(semCerteza) snprintf(t, sizeof t, "Não deu para confirmar %d de %d. Veja em Downloads", semCerteza, entraram + semCerteza);
        else snprintf(t, sizeof t, entraram == 1 ? "%d pacote instalado" : "%d pacotes instalados", entraram);
        Recado(t, faltaram > 0);
        return;
    }
    if(Abrindo() || TecladoAberto() || !g.carregou || !WebmanDaqui().lido) return;
    if(CuidarDoWebman()) return;
    if(HaProntoNovo()) OferecerInstalacao();
    else if(g_foraNovo && !Prontos() && !AlgoInstalando()) AvisarForaDoMenu();
}
}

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
    EscolherResolucao(g_config.resolucao == ResolucaoAutomatica && g_config.telaLenta ? int(Resolucao720) : g_config.resolucao);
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
    IniciarSom(g_config.musica, g_config.sons);
    Registrar("pronto em %d ms", int(Milis() - t0));
    int quadros = 0;
    while(!PediuSair() && !g.sair && !PrecisaReabrir()) {
        PausarMusica(g_suspenso || Abrindo());
        if(g_suspenso) { QuadroSuspenso(LerControle()); continue; }
        if(!ModalAberto()) Perguntar();
        const u32 lido = LerControle(), b = Abrindo() ? 0 : lido, antes = Posicao();
        if(b) {
            if(ModalAberto()) TratarModal(b);
            else if(TituloAberto()) TratarTitulo(b);
            else if(b & BL2) IrPara((g.aba + AbaTotal - 1) % AbaTotal);
            else if(b & BR2) IrPara((g.aba + 1) % AbaTotal);
            else if(b & BStart) IrPara(AbaAjustes);
            else if(g.topo >= 0) {
                if((b & BEsq) && g.topo > 0) --g.topo;
                if((b & BDir) && g.topo < AbaTotal) ++g.topo;
                if((b & BX) && g.topo == AbaTotal) MenuDeEnergia();
                else if(b & BX) IrPara(g.topo);
                else if(b & (BBaixo | BO)) g.topo = -1;
            }
            else switch(g.aba) {
                case AbaInicio: TratarJogos(b); break;
                case AbaJogos:
                case AbaHomebrews: TratarDescobrir(b); break;
                case AbaBiblioteca: TratarBiblioteca(b); break;
                case AbaTrofeus: TratarTrofeus(b); break;
                case AbaDownloads: TratarDownloads(b); break;
                case AbaAjustes: TratarAjustes(b); break;
            }
        }
        SomDoBotao(b, Posicao() != antes);
        Quadro();
        // Só depois de desenhar de verdade: se a tela não vier, o módulo do menu para de insistir.
        VigiarFluidez();
        if(++quadros == 30) { ConfirmarAbertura(); Registrar("tela no ar em %d ms", int(Milis() - t0)); }
    }
    EncerrarSom();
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
