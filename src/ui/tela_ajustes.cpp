// Ajustes: as seções à esquerda, e as opções da seção escolhida à direita. As do console vêm de ajustes_do_ps3.cpp.
#include "ajustes.hpp"

#include <algorithm>
#include <cstdio>
#include "../core/texto.hpp"
#include "../core/webman.hpp"
#include "../ps3/console.hpp"
#include "../ps3/som.hpp"
#include "atualizador.hpp"

namespace martini {
namespace {

enum { SecTela, SecSons, SecJogos, SecPacotes, SecLojas, SecAtualizacao, SecSobre,
       SecRede, SecVideo, SecSom, SecFilmes, SecMusica, SecSistema, SecData, SecEnergia, SecControles, SecPais, SecDesempenho, SecHen, SecFirmware, SecTotal };
// |grupo|: título acima do item, na lista lateral. |pagina|: as opções do PS3 que entram na seção, ou -1.
struct Secao { Simbolo icone; const char *grupo, *nome, *texto, *nota; int pagina; };
const char kNaHora[] = "Cada mudança é gravada no console na hora, como no menu do PS3.";
const Secao kSecoes[SecTotal] = {
    {STela, "Martini", "Tela", "A imagem do Martini.", "Estas opções valem só para o Martini. As dos jogos ficam em Vídeo.", -1},
    {SFone, "", "Música e sons", "O que se ouve no Martini.", "A música para sozinha ao abrir um jogo e ao suspender o console.", -1},
    {SJogos, "", "Jogos", "Como os jogos são abertos e o que fazer ao sair deles.", "Os jogos são procurados no disco do PS3 e nos pendrives, em PS3ISO, GAMES e PSXISO.", PagJogos},
    {SPacote, "", "Pacotes", "Instalar arquivos PKG e temas que já estão no console ou num pendrive.", "Copie os arquivos para a raiz do pendrive ou para a pasta packages.", -1},
    {SLoja, "", "Lojas", "Gerencie as fontes de Jogos e Homebrews.", "Uma loja é o endereço de uma lista na internet, ou um arquivo no console. Use as que você tem o direito de usar.", -1},
    {SAtualizar, "", "Atualização", "Versões novas do próprio Martini.", "Ajustes, lojas e horas de jogo continuam depois de atualizar.", -1},
    {SInfo, "", "Sobre", "Este console e este programa.", "Programa livre, sob a licença GPLv3. Notas dos jogos: Metacritic, pela Wikipédia.", -1},
    {SRede, "Console", "Rede", "A conexão do PS3 com a sua casa e com a internet.", kNaHora, PagRede},
    {SVideo, "", "Vídeo", "A imagem do menu do PS3 e dos jogos.", "Resolução e cor valem depois de reiniciar o console.", PagVideo},
    {SSom, "", "Som", "Por onde sai o som, e em que formato.", "A saída de som vale depois de reiniciar o console.", PagSom},
    {SFilme, "", "Filmes", "BD, DVD e os vídeos guardados no console.", kNaHora, PagFilmes},
    {SMusica, "", "Música", "CDs e músicas guardadas no console.", kNaHora, PagMusica},
    {SSistema, "", "Sistema", "Idioma, nome e avisos do console.", kNaHora, PagSistema},
    {SRelogio, "", "Data e hora", "Fuso horário e como a hora aparece.", kNaHora, PagData},
    {SEnergia, "", "Energia", "Economia, desligar e manutenção.", "Reiniciar desativa o HEN: ative-o de novo quando o console voltar.", PagEnergia},
    {SJogos, "", "Controles", "Vibração e bateria.", kNaHora, PagControles},
    {SCadeado, "", "Controle dos pais", "O que pede senha para abrir.", "Cada mudança pede a senha do PS3 uma vez.", PagPais},
    {SVentoinha, "", "Desempenho", "Temperatura, ventoinha e velocidade do console.", "A ventoinha escolhida aqui vale também durante os jogos. Acima de 78 °C ela acelera sozinha.", -1},
    {SChave, "", "HEN", "As opções do desbloqueio.", "O que você muda aqui vale na próxima vez que o HEN for ativado.", -1},
    {SFirmware, "", "Firmware", "O sistema do PS3 instalado neste console.", "Só atualize se já houver HEN para a versão nova.", -1},
};
int g_secao = 0, g_foco = 0;
bool g_catalogos = false;
bool g_dentro = false;  // controle nas opções da seção
float g_rola = 0, g_rolaLista = 0;
// O que vem do disco é lido ao entrar na seção, e não a cada quadro.
std::vector<char> g_hen;
int g_modulos = 0;
u64 g_mediu = 0;

void LerSecao() {
    if(g_secao == SecHen) {
        g_hen.clear();
        for(const OpcaoDoHen &o : OpcoesDoHen()) g_hen.push_back(LigadaNoHen(o));
        g_modulos = ModulosDeInicio();
    }
    if(g_secao == SecPacotes) PedirPacotes();
    if(kSecoes[g_secao].pagina >= 0) EntrarNoPs3(kSecoes[g_secao].pagina);
    if(g_secao == SecFirmware) EntrarNoFirmware();
    g_mediu = 0;
}

void OpcoesDaLoja(std::size_t i) {
    const Loja l = g_config.lojas[i];
    std::vector<Opcao> op;
    op.push_back(Opcao{l.ativa ? "Desativar" : "Ativar", [i]() { g_config.lojas[i].ativa = !g_config.lojas[i].ativa; SalvarConfig(); }, false});
    op.push_back(Opcao{l.jogos ? "Tirar de Jogos e Homebrews" : "Mostrar em Jogos e Homebrews", [i]() { g_config.lojas[i].jogos = !g_config.lojas[i].jogos; SalvarConfig(); }, false});
    op.push_back(Opcao{"Mudar o nome", [i]() { std::string n = g_config.lojas[i].nome; if(Teclado("Nome da loja", n) && !n.empty()) { g_config.lojas[i].nome = n; SalvarConfig(); } }, false});
    op.push_back(Opcao{"Mudar o endereço", [i]() { std::string n = g_config.lojas[i].endereco; if(Teclado("Endereço da loja", n, true) && !n.empty()) { g_config.lojas[i].endereco = n; SalvarConfig(); } }, false});
    op.push_back(Opcao{"Remover", [i]() { g_config.lojas.erase(g_config.lojas.begin() + i); SalvarConfig(); Recado("Loja removida"); }, true});
    AbrirMenu(l.nome, l.endereco, op);
}

void OferecerAtualizacao(const Release &n, bool baixada) {
    std::vector<Opcao> op;
    op.push_back(Opcao{"Atualizar agora", AtualizarAgora, false});
    op.push_back(Opcao{"Agora não", std::function<void()>(), false});
    std::string t = (n.beta ? "Versão beta, " : "Versão estável, ") + TamanhoLegivel(n.tamanho) + ". O Martini fecha e abre de novo sozinho; downloads continuam de onde pararam.";
    if(baixada) t += " Se preferir, ela entra na próxima abertura.";
    AbrirMenu("Martini " + n.versao, t + (n.notas.empty() ? "" : "\n" + n.notas), op);
}

Linha LinhaDaAtualizacao() {
    const Atualizacao a = AtualizacaoAtual();
    const Release n = a.nova;
    const std::function<void()> nada;
    switch(a.fase) {
        case FaseProcurando: return Linha{"Procurando atualização", "", "", nada, ""};
        case FaseEmDia: return Linha{"Procurar atualização", "Você tem a versão mais nova.", MARTINI_VERSAO, ProcurarAtualizacao, "Procurar"};
        case FaseDisponivel: return Linha{"Atualizar para a versão " + n.versao, "Você tem a " MARTINI_VERSAO ".", TamanhoLegivel(n.tamanho), [n]() { OferecerAtualizacao(n, false); }, "Ver"};
        case FaseBaixando: {
            char t[8];
            snprintf(t, sizeof t, "%d%%", n.tamanho ? int(std::min<u64>(100, a.feito * 100 / n.tamanho)) : 0);
            return Linha{"Baixando a versão " + n.versao, "Você pode continuar usando o Martini.", t, CancelarAtualizacao, "Cancelar"};
        }
        case FasePronta: return Linha{"Atualizar para a versão " + n.versao, "Você tem a " MARTINI_VERSAO ".", "Já baixada", [n]() { OferecerAtualizacao(n, true); }, "Ver"};
        case FaseTrocando: case FaseFeita: return Linha{"Instalando a versão " + n.versao, "Não desligue o console.", "", nada, ""};
        case FaseFalhou: return Linha{"Tentar atualizar de novo", "A última tentativa não deu certo.", MARTINI_VERSAO, n.versao.empty() ? ProcurarAtualizacao : AtualizarAgora, "Tentar"};
        default: return Linha{"Procurar atualização", "", MARTINI_VERSAO, ProcurarAtualizacao, "Procurar"};
    }
}

const char *EstadoDaContagem() {
    switch(Modulo()) {
        case ModuloAtivo: return "Ligado";
        case ModuloCarregando: return "Ligando";
        case ModuloSemHen: return "Precisa do HEN";
        case ModuloTravou: return "Parado por segurança";
        case ModuloFalhou: return "Não carregou";
        default: return "Desligado";
    }
}

void MudarContagemComAviso() {
    if(Modulo() == ModuloCarregando) return;
    if(Modulo() == ModuloSemHen) { Avisar("Ative o HEN primeiro", "O módulo fica no menu do PS3, e só o HEN consegue carregá-lo. Ative o HEN e abra o Martini de novo."); return; }
    if(Modulo() == ModuloTravou || Modulo() == ModuloFalhou) {
        std::vector<Opcao> op;
        op.push_back(Opcao{"Tentar de novo", []() { MudarContagem(true); }, false});
        op.push_back(Opcao{"Deixar desligado", []() { MudarContagem(false); }, false});
        AbrirMenu("O módulo do Martini não está rodando", Modulo() == ModuloTravou ? "Na última vez, o console parou antes de ele terminar de carregar. Se tentar de novo e o console travar, desligue-o no botão: o Martini volta a abrir sem o módulo."
                  : "O HEN recusou o módulo, ou ele não respondeu. A volta dos jogos, as horas e a ventoinha dependem dele.", op);
        return;
    }
    MudarContagem(Modulo() != ModuloAtivo);
}

}

// Fechar no meio de uma instalação deixaria o jogo pela metade.
bool PodeFechar() {
    if(!AlgoInstalando()) return true;
    Avisar("Espere a instalação terminar", "Fechar o Martini agora a interromperia. Acompanhe em Downloads.");
    return false;
}
void SemModulo() {
    Avisar("Isto precisa do módulo do Martini", "Quem faz isso é o módulo que fica no menu do PS3. Ative o HEN e ligue \"Módulo do Martini\" em Ajustes, Jogos.");
}
Linha LinhaDoModulo(const std::string &detalhe) { return Linha{"Módulo do Martini", detalhe, EstadoDaContagem(), MudarContagemComAviso, "Ligar"}; }

namespace {

// --- Pacotes ---
void InstalarPeloPs3(const PacoteLocal &p) {
    std::vector<Opcao> op;
    op.push_back(Opcao{"Fechar o Martini e instalar", [p]() { if(!PodeFechar()) return; if(PedirAoMenu("instalar\t" + p.caminho)) g.sair = true; else SemModulo(); }, false});
    op.push_back(Opcao{"Agora não", std::function<void()>(), false});
    AbrirMenu("Instalar pelo PS3", "O Martini fecha e o instalador do próprio PS3 abre com " + p.nome + ". Quando você sair dele, o Martini volta.", op);
}
void OpcoesDoPacote(const PacoteLocal &p) {
    std::vector<Opcao> op;
    const auto aqui = [p]() { std::string e; if(InstalarPacote(p, e)) Recado("Instalando " + p.nome + ". Acompanhe em Downloads"); else Recado(e, true); };
    const auto ps3 = [p]() { InstalarPeloPs3(p); };
    if(p.tema) op.push_back(Opcao{"Instalar o tema pelo PS3", ps3, false});
    else if(g_config.instalarPeloPs3) { op.push_back(Opcao{"Instalar pelo PS3", ps3, false}); op.push_back(Opcao{"Instalar pelo Martini", aqui, false}); }
    else { op.push_back(Opcao{"Instalar", aqui, false}); op.push_back(Opcao{"Instalar pelo PS3", ps3, false}); }
    if(ComecaCom(p.caminho, "/dev_hdd0/")) op.push_back(Opcao{"Apagar o arquivo", [p]() {
        std::vector<Opcao> c;
        c.push_back(Opcao{"Manter", std::function<void()>(), false});
        c.push_back(Opcao{"Apagar", [p]() { ApagarPacote(p); Recado("Apagando " + p.nome); }, true});
        AbrirMenu("Apagar o pacote de " + p.nome + "?", "Só o arquivo de instalação sai do disco. O que já foi instalado continua.", c);
    }, true});
    AbrirMenu(p.nome, p.caminho + (p.codigo.empty() ? "" : "\n" + p.codigo), op);
}

// --- Desempenho ---
const char *kVentoinhas[] = {"Automática do PS3", "Por temperatura", "Velocidade fixa"};
void SalvarVentoinha() { SalvarConfig(); MudarVentoinha(g_config.ventoinha, g_config.alvo, g_config.fixa); g_mediu = 0; }
void EscolherNumero(const std::string &titulo, const std::string &texto, const std::vector<int> &v, const char *unidade, int &campo) {
    std::vector<std::string> n;
    int atual = -1;
    for(std::size_t i = 0; i < v.size(); ++i) { char t[16]; snprintf(t, sizeof t, "%d%s", v[i], unidade); n.push_back(t); if(v[i] == campo) atual = int(i); }
    int *c = &campo;
    Escolher(titulo, texto, n, atual, [v, c](int i) { *c = v[i]; SalvarVentoinha(); });
}
void EscolherRelogio(const Medidas &m) {
    static const int n[][2] = {{0, 0}, {550, 700}, {600, 750}, {650, 750}};
    std::vector<Opcao> op;
    for(const auto &x : n) {
        const int a = x[0], b = x[1];
        char t[40];
        snprintf(t, sizeof t, "%d MHz, memória a %d MHz", a, b);
        op.push_back(Opcao{a ? t : "Como o console ligou", [a, b]() { MudarRelogio(a, b); Recado("Mudando aos poucos; leva alguns segundos"); g_mediu = 0; }, a != 0});
    }
    char t[300];
    snprintf(t, sizeof t, "Agora: %d MHz, memória a %d MHz. Acima do original, o console esquenta mais e pode travar. Vale até desligar, e o Martini volta ao original se passar de 80 °C.", m.nucleo, m.memoria);
    AbrirMenu("Velocidade do chip gráfico", t, op);
}

// --- Console ---
void Executar(Energia e) {
    if(AlgoInstalando()) { Recado("Espere a instalação terminar", true); return; }
    EncerrarServicos();
    if(MudarEnergia(e)) g.sair = true;
    else Recado("O console recusou. Use o menu do PS3", true);
}
void Confirmar(const std::string &titulo, const std::string &texto, const std::string &sim, Energia e) {
    std::vector<Opcao> op;
    op.push_back(Opcao{"Cancelar", std::function<void()>(), false});
    op.push_back(Opcao{sim, [e]() { Executar(e); }, true});
    AbrirMenu(titulo, texto, op);
}

}
void RefazerBanco(const std::string &titulo, const std::string &texto) {
    std::vector<Opcao> op;
    op.push_back(Opcao{"Agora não", std::function<void()>(), false});
    op.push_back(Opcao{"Reiniciar e refazer a lista", []() { Executar(ReconstruirBanco); }, false});
    AbrirMenu(titulo, texto + "O console reinicia e refaz a lista de jogos do menu. Pode levar vários minutos; não o desligue nesse tempo. Jogos e saves ficam; listas de músicas e fotos podem se perder. Depois, ative o HEN de novo.", op);
}
void AberturaComHen() {
    std::vector<Opcao> op;
    if(WebmanDaqui().edicao == WebmanCompleto) {
        op.push_back(Opcao{"Abrir sozinho", []() { std::string e; if(MudarAbertura(true, e)) Recado("Vale na próxima vez que você ativar o HEN"); else Avisar("Não consegui ligar", e); }, false});
        op.push_back(Opcao{"Agora não", std::function<void()>(), false});
        AbrirMenu("Abrir o Martini com o HEN?", "Quando você ativar o HEN, o webMAN MOD termina de ligar e abre o Martini. Segure R1 durante o aviso para ficar no menu do PS3. "
                  "O Martini acrescenta esse comando à configuração do webMAN MOD e não mexe no resto. Para mudar depois: Ajustes, HEN.", op);
        return;
    }
    const bool lite = WebmanDaqui().edicao == WebmanLite;
    op.push_back(Opcao{lite ? "Trocar pelo completo" : "Instalar o webMAN MOD", []() {
        std::string e;
        if(!PrepararWebman(e)) { Avisar("Não consegui preparar", e); return; }
        g_config.webmanInstalando = 1;
        SalvarConfig();
        Recado("Preparando o webMAN MOD. Já pergunto se pode instalar");
    }, false});
    op.push_back(Opcao{"Agora não", std::function<void()>(), false});
    AbrirMenu("Abrir o Martini com o HEN?", std::string("Quem faz isso é o webMAN MOD, ") + (lite ? "e a edição Lite, que está neste console, não consegue. " : "que não está neste console. ") +
              "O instalador oficial vem no Martini. Ele acrescenta a pasta do webMAN ao menu do PS3, na memória do sistema, e reinicia o console. "
              "Depois, ative o HEN: o webMAN liga e abre o Martini.", op);
}
void ReiniciarComAviso() { Confirmar("Reiniciar o console?", "O HEN precisa ser ativado de novo depois.", "Reiniciar", Reiniciar); }
namespace {

// Uma lista de sons/lista.tsv, com "Desligada" no fim. |campo| é da configuração.
Linha LinhaDeSom(const std::string &rotulo, const std::string &detalhe, const char *desligado, const std::vector<ItemDeSom> &lista, std::string &campo, void (*mudar)(const std::string &)) {
    const std::string em = SomEscolhido(lista, campo);
    std::vector<std::string> n;
    std::string valor = desligado;
    int atual = int(lista.size());
    for(std::size_t i = 0; i < lista.size(); ++i) {
        n.push_back(lista[i].nome);
        if(lista[i].codigo == em) { atual = int(i); valor = lista[i].nome; }
    }
    n.push_back(desligado);
    std::string *c = &campo;
    const std::vector<ItemDeSom> *l = &lista;
    return Linha{rotulo, detalhe, valor, [=]() {
        Escolher(rotulo, atual < int(l->size()) ? valor + ": " + (*l)[atual].autor : "", n, atual, [=](int i) { *c = i < int(l->size()) ? (*l)[i].codigo : ""; mudar(*c); SalvarConfig(); });
    }, ""};
}

std::vector<Linha> Linhas(int secao) {
    std::vector<Linha> r;
    const std::function<void()> nada;
    if(secao == SecTela) {
        static const std::vector<std::string> res = {"Automática", "720p", "A do console"};
        r.push_back(Linha{"Resolução do Martini", "Em 720p o console desenha menos e a tela fica mais fluida. Vale ao abrir de novo.", res[g_config.resolucao] + ", agora " + ResolucaoAtual(), []() {
            Escolher("Resolução do Martini", "Automática usa a do console e passa para 720p se a tela não chegar a 60 quadros por segundo. Os jogos não mudam.", res, g_config.resolucao,
                     [](int i) { g_config.resolucao = i; g_config.telaLenta = false; SalvarConfig(); Recado("Vale na próxima vez que o Martini abrir"); });
        }, ""});
        r.push_back(Linha{"Mostrar quadros por segundo", "No canto da tela, para conferir a fluidez.", g_config.mostrarFps ? "Ligado" : "Desligado", []() { g_config.mostrarFps = !g_config.mostrarFps; SalvarConfig(); }, ""});
    } else if(secao == SecSons) {
        r.push_back(LinhaDeSom("Música de fundo", "Toca baixinho enquanto você navega.", "Desligada", Musicas(), g_config.musica, MudarMusica));
        r.push_back(LinhaDeSom("Sons de navegação", "Ao mover, entrar, voltar e nos avisos.", "Desligados", ConjuntosDeSons(), g_config.sons, MudarSons));
    } else if(secao == SecJogos) {
        r.push_back(Linha{"Jogos em disco virtual", g_config.discoDireto ? "ISO, pasta e PS1: o jogo começa assim que você escolhe Abrir." : "O disco é montado, e você abre pelo menu do PS3.", g_config.discoDireto ? "Abrir direto" : "Só montar", []() { g_config.discoDireto = !g_config.discoDireto; SalvarConfig(); }, ""});
        r.push_back(Linha{"Voltar ao Martini ao sair de um jogo", VoltaTravou() ? "A última volta travou o console, e o Martini a desligou." : "Para os jogos que você abriu por aqui.", g_config.voltar && !VoltaTravou() ? "Ligado" : "Desligado", []() { g_config.voltar = !g_config.voltar || VoltaTravou(); EsquecerVolta(); SalvarConfig(); MudarVolta(g_config.voltar); }, ""});
        r.push_back(Linha{"Módulo do Martini", "Conta as horas, faz a volta dos jogos e cuida da ventoinha.", EstadoDaContagem(), MudarContagemComAviso, ""});
        const int fora = int(std::count_if(g.jogos.begin(), g.jogos.end(), [](const Jogo &j) { return j.foraDoMenu && !PecaDoWebman(j.id); }));
        if(fora) {
            char n[24];
            snprintf(n, sizeof n, fora == 1 ? "%d jogo" : "%d jogos", fora);
            r.push_back(Linha{"Fora do menu do PS3", "Estão no disco, mas falta refazer a lista do console.", n, []() { RefazerBanco("Refazer a lista do PS3?", ""); }, "Refazer"});
        }
        r.push_back(Linha{"Procurar jogos de novo", "Para o que você copiou com o Martini aberto.", Varrendo() ? "Procurando" : "", []() { PedirVarredura(); Recado("Procurando jogos"); }, "Procurar"});
        JuntarLinhasDoPs3(PagJogos, r);
    } else if(secao == SecPacotes) {
        const std::vector<PacoteLocal> l = Pacotes();
        char n[32];
        snprintf(n, sizeof n, l.size() == 1 ? "%d arquivo" : "%d arquivos", int(l.size()));
        for(const PacoteLocal &p : l) r.push_back(Linha{p.nome, p.caminho, TamanhoLegivel(p.tamanho), [p]() { OpcoesDoPacote(p); }, "Instalar"});
        r.push_back(Linha{"Procurar pacotes de novo", "", ProcurandoPacotes() ? "Procurando" : l.empty() ? "Nenhum encontrado" : n, []() { PedirPacotes(); }, "Procurar"});
        r.push_back(Linha{"Instalador preferido", g_config.instalarPeloPs3 ? "Fecha o Martini, instala e volta. O jogo entra no menu do PS3." : "Instala sem sair daqui, mas o jogo não aparece no menu do PS3.", g_config.instalarPeloPs3 ? "Do PS3" : "Do Martini", []() { g_config.instalarPeloPs3 = !g_config.instalarPeloPs3; SalvarConfig(); }, ""});
        r.push_back(Linha{"Depois de instalar", g_config.apagarPkg ? "O pacote sai do disco do console. Nada é apagado de pendrives." : "O pacote fica em /dev_hdd0/packages.", g_config.apagarPkg ? "Apagar" : "Guardar", []() { g_config.apagarPkg = !g_config.apagarPkg; SalvarConfig(); }, ""});
    } else if(secao == SecDesempenho) {
        if(Modulo() != ModuloAtivo) {
            r.push_back(LinhaDoModulo("Temperatura e ventoinha dependem dele."));
            return r;
        }
        Medidas m;
        char t[64];
        const bool leu = MedidasAtuais(m);
        snprintf(t, sizeof t, "%d °C", m.cpu);
        r.push_back(Linha{"Processador", "", !leu ? "Lendo" : m.cpu ? t : "Não informada", nada, ""});
        snprintf(t, sizeof t, "%d °C", m.rsx);
        r.push_back(Linha{"Chip gráfico", "", !leu ? "Lendo" : m.rsx ? t : "Não informada", nada, ""});
        snprintf(t, sizeof t, m.ventoinha ? "%s, agora em %d%%" : "%s", kVentoinhas[g_config.ventoinha], m.ventoinha);
        r.push_back(Linha{"Ventoinha", g_config.ventoinha == VentoinhaDoPs3 ? "O console decide a velocidade." : g_config.ventoinha == VentoinhaFixa ? "Sempre na velocidade que você escolheu." : "Acelera e desacelera para ficar na temperatura desejada.", t, []() {
            Escolher("Ventoinha", "Por temperatura costuma deixar o console mais frio, com um pouco mais de ruído.", std::vector<std::string>(kVentoinhas, kVentoinhas + 3), g_config.ventoinha, [](int i) { g_config.ventoinha = i; SalvarVentoinha(); });
        }, ""});
        if(g_config.ventoinha == VentoinhaPorTemperatura) {
            snprintf(t, sizeof t, "%d °C", g_config.alvo);
            r.push_back(Linha{"Temperatura desejada", "Quanto menor, mais a ventoinha trabalha.", t, []() { EscolherNumero("Temperatura desejada", "A ventoinha trabalha para o ponto mais quente ficar perto deste valor.", {60, 65, 70, 75}, " °C", g_config.alvo); }, ""});
        }
        if(g_config.ventoinha == VentoinhaFixa) {
            snprintf(t, sizeof t, "%d%%", g_config.fixa);
            r.push_back(Linha{"Velocidade", "Abaixo de 40% o console pode esquentar em jogos pesados.", t, []() { EscolherNumero("Velocidade da ventoinha", "Acima de 78 °C o Martini acelera mais do que isto, para proteger o console.", {35, 40, 45, 50, 60, 70, 80, 95}, "%", g_config.fixa); }, ""});
        }
        if(leu && m.nucleo && m.memoria) {
            snprintf(t, sizeof t, "%d / %d MHz", m.nucleo, m.memoria);
            r.push_back(Linha{"Velocidade do chip gráfico", "Processamento e memória. Só até desligar o console.", t, [m]() { EscolherRelogio(m); }, ""});
        } else r.push_back(Linha{"Velocidade do chip gráfico", "O overclock exige acesso à LV1, que o HEN não dá. Só em console com CFW.", leu ? "Indisponível" : "Lendo", nada, ""});
    } else if(secao == SecFirmware) JuntarLinhasDoFirmware(r);
    else if(secao == SecEnergia) {
        JuntarLinhasDoPs3(PagEnergia, r);
        r.push_back(Linha{"Configurações do PS3", "A coluna original, para o que só existe lá.", "", []() {
            std::vector<Opcao> op;
            op.push_back(Opcao{"Fechar o Martini e abrir", []() { if(!PodeFechar()) return; if(PedirAoMenu("ajustes")) g.sair = true; else SemModulo(); }, false});
            op.push_back(Opcao{"Ficar aqui", std::function<void()>(), false});
            AbrirMenu("Configurações do PS3", "O menu do PS3 abre na coluna Configurações. Para voltar, abra o Martini na coluna Jogo.", op);
        }, "Abrir"});
        r.push_back(Linha{"Ir para o menu do PS3", "Fecha o Martini.", "", []() { if(PodeFechar()) g.sair = true; }, "Ir"});
        r.push_back(Linha{"Refazer o banco de dados", "Conserta ícones sumidos e listas erradas. Não apaga jogos nem saves.", "", []() { Confirmar("Refazer o banco de dados?", "O console reinicia e reconstrói as listas do menu. Pode levar vários minutos; não o desligue nesse tempo.", "Reiniciar e refazer", ReconstruirBanco); }, "Refazer"});
        r.push_back(Linha{"Reiniciar", "", "", ReiniciarComAviso, "Reiniciar"});
        r.push_back(Linha{"Desligar", "", "", []() { Confirmar("Desligar o console?", "", "Desligar", Desligar); }, "Desligar"});
    } else if(secao == SecHen) {
        const InfoConsole &c = Console();
        if(!c.hen) {
            r.push_back(Linha{"HEN", c.cobra ? "Este console usa CFW com Cobra, que não tem estas opções." : "Ative o HEN no menu do PS3 e abra o Martini de novo.", c.cobra ? "Não se aplica" : "Inativo", nada, ""});
            return r;
        }
        const Webman &w = WebmanDaqui();
        r.push_back(Linha{"Abrir o Martini com o HEN", w.travou ? "A última abertura travou o console, e o Martini a desligou." : w.edicao == WebmanCompleto ? "Quem abre é o webMAN MOD, depois de ligar. R1 cancela."
            : w.edicao == WebmanLite ? "A edição Lite do webMAN MOD não faz isso. Precisa da completa." : "Precisa do webMAN MOD, que vem no Martini.", w.abre && w.edicao == WebmanCompleto ? "Ligado" : "Desligado", []() {
            std::string e;
            if(g_config.webmanInstalando) Recado("O webMAN MOD está sendo preparado. Veja em Downloads");
            else if(!WebmanDaqui().abre || WebmanDaqui().edicao != WebmanCompleto) AberturaComHen();
            else if(!MudarAbertura(false, e)) Avisar("Não consegui desligar", e);
        }, ""});
        const std::vector<OpcaoDoHen> &o = OpcoesDoHen();
        for(std::size_t i = 0; i < o.size() && i < g_hen.size(); ++i)
            r.push_back(Linha{o[i].nome, o[i].explicacao, g_hen[i] ? "Ligado" : "Desligado", [i]() { if(!MudarNoHen(OpcoesDoHen()[i], !g_hen[i])) Recado("Não consegui gravar a opção", true); LerSecao(); }, ""});
        char t[16];
        snprintf(t, sizeof t, "%d de 6", g_modulos);
        r.push_back(Linha{"Módulos de início", "Programas que o HEN carrega ao ser ativado, em boot_plugins.txt.", t, nada, ""});
        r.push_back(Linha{"Versão do HEN", "", VersaoDoHen(), nada, ""});
    } else if(secao == SecLojas) {
        r.push_back(Linha{"Consultar catálogos", "Veja os arquivos das lojas ativas.", "", AbrirCatalogosNosAjustes, "Abrir"});
        for(std::size_t i = 0; i < g_config.lojas.size(); ++i) {
            const Loja &l = g_config.lojas[i];
            r.push_back(Linha{l.nome, l.endereco, l.ativa ? "Ativa" : "Desativada", [i]() { OpcoesDaLoja(i); }, "Opções"});
        }
        r.push_back(Linha{"Adicionar loja", "Digite o endereço, ou inclua várias de uma vez com um lojas.json no pendrive.", "", AdicionarLoja, "Adicionar"});
    } else if(secao == SecAtualizacao) {
        r.push_back(LinhaDaAtualizacao());
        r.push_back(Linha{"Atualização automática", "Baixa sozinha e entra na próxima abertura.", g_config.atualizarSozinho ? "Ligada" : "Desligada", []() { MudarAtualizacaoAutomatica(); if(g_config.atualizarSozinho) Recado("Versões novas entram ao abrir o Martini"); }, ""});
        r.push_back(Linha{"Versões beta", "Chegam antes e podem ter falhas.", g_config.versoesBeta ? "Ligadas" : "Desligadas", MudarVersoesBeta, ""});
    } else if(kSecoes[secao].pagina >= 0) JuntarLinhasDoPs3(kSecoes[secao].pagina, r);
    else {
        char t[40];
        const InfoConsole &c = Console();
        snprintf(t, sizeof t, "%s %x.%02x", c.hen ? "HEN, Cobra" : "Cobra", c.cobra >> 8, c.cobra & 0xFF);
        r.push_back(Linha{"Martini Launcher", "", MARTINI_VERSAO, nada, ""});
        r.push_back(Linha{"Desbloqueio", "", c.cobra ? t : "Inativo", nada, ""});
        r.push_back(Linha{"Firmware", "", c.firmware, nada, ""});
        r.push_back(Linha{"Espaço livre", "", TamanhoLegivel(LivreNoDisco()), nada, ""});
        r.push_back(Linha{"Informações e capas dos jogos", "", "GameTDB.com", nada, ""});
        r.push_back(Linha{"Código e versões", "", "github.com/grouland/Martini-Launcher", nada, ""});
    }
    return r;
}

bool TemAcao(const std::vector<Linha> &l) { for(const Linha &x : l) if(x.acao) return true; return false; }
float AlturaDa(const Linha &l) { return l.detalhe.empty() ? 50 : 70; }

}

void AbrirCatalogosNosAjustes() { g_catalogos = true; Escurecer(); }
void FecharCatalogosNosAjustes() { if(g_catalogos) { g_catalogos = false; Escurecer(); } }

u32 PosicaoDeAjustes() { return Juntar(g_catalogos, g_catalogos ? PosicaoDaLoja() : Juntar(Juntar(g_secao, g_foco), g_dentro)); }
void TratarAjustes(u32 b) {
    if(g_catalogos) { TratarLoja(b); return; }
    const std::vector<Linha> l = Linhas(g_secao);
    if(!g_dentro) {
        const int antes = g_secao;
        if(b & BCima) { if(g_secao > 0) --g_secao; else SubirAoTopo(); }
        if((b & BBaixo) && g_secao + 1 < SecTotal) ++g_secao;
        if(g_secao != antes) { g_foco = 0; g_rola = 0; LerSecao(); }
        else if((b & (BDir | BX)) && TemAcao(l)) g_dentro = true;
        return;
    }
    if(b & (BEsq | BO)) { g_dentro = false; g_foco = 0; return; }
    if(b & BCima) { if(g_foco > 0) --g_foco; else SubirAoTopo(); }
    if((b & BBaixo) && g_foco + 1 < int(l.size())) ++g_foco;
    if((b & BX) && g_foco < int(l.size()) && l[g_foco].acao) l[g_foco].acao();
}

// Dois grupos: o que é do Martini e o que é do console. A lista rola para a seção escolhida ficar à vista, e some antes do título.
void ListaDeSecoes(float dt) {
    const float topo = 148, fim = 640;
    float y = 0, ys = 0;
    for(int i = 0; i < SecTotal; ++i) { if(kSecoes[i].grupo[0]) y += i ? 44 : 30; if(i == g_secao) ys = y; y += 48; }
    g_rolaLista = Aproximar(g_rolaLista, std::max(0.0f, std::min(ys - (fim - topo) / 2, y - (fim - topo))), dt, 15);
    y = topo - g_rolaLista;
    const auto Alfa = [topo](float em) { return std::max(0.0f, std::min(1.0f, 1 - (topo - em) / 16)); };
    for(int i = 0; i < SecTotal; ++i) {
        const Secao &s = kSecoes[i];
        if(s.grupo[0]) {
            y += i ? 14 : 0;
            if(Alfa(y) > 0 && y < 700) Texto(FPequena, kMargem + 6, y, s.grupo, ComAlfa(kTexto3, Alfa(y)));
            y += 30;
        }
        if(Alfa(y) > 0 && y < 700) ItemLateral(s.icone, s.nome, i == SecAtualizacao && HaVersaoNova() ? "Nova" : "", y, i == g_secao, i == g_secao && !g_dentro, false, Alfa(y));
        y += 48;
    }
}

void DesenharAjustes(float dt) {
    if(g_catalogos) { DesenharLoja(dt); return; }
    if(g_secao == SecDesempenho && Modulo() == ModuloAtivo && (!g_mediu || Milis() - g_mediu > 3000)) { g_mediu = Milis(); PedirMedidas(); }
    CuidarDoPs3(kSecoes[g_secao].pagina);
    const std::vector<Linha> l = Linhas(g_secao);
    const Secao &sec = kSecoes[g_secao];
    // A linha de reiniciar surge no topo depois de uma mudança: o foco continua na opção em que a pessoa estava.
    static int secaoAntes = -1;
    static bool haviaReinicio = false;
    const bool haReinicio = !l.empty() && l[0].rotulo == kReiniciarParaAplicar;
    if(g_dentro && secaoAntes == g_secao && haReinicio && !haviaReinicio) ++g_foco;
    secaoAntes = g_secao;
    haviaReinicio = haReinicio;
    g_foco = std::min(g_foco, int(l.size()) - 1);
    const float x = 341, w = 1280 - kMargem - x, gy = 184, fim = 600;
    ListaDeSecoes(dt);
    float total = 0, yf = 0;
    for(std::size_t i = 0; i < l.size(); ++i) { if(int(i) == g_foco) yf = total; total += AlturaDa(l[i]) + 8; }
    g_rola = Aproximar(g_rola, std::max(0.0f, std::min(yf - 160, total - (fim - gy))), dt, 15);
    float y = gy - g_rola;
    for(std::size_t i = 0; i < l.size(); ++i) {
        const Linha &q = l[i];
        const float h = AlturaDa(q), a = y < gy ? std::max(0.0f, 1 - (gy - y) / 28) : 1;
        const bool f = g_dentro && int(i) == g_foco;
        LinhaDeVidro(x, y, w, h, 14, f, a);
        float d = x + w - 20;
        if(q.acao) { d -= 16; Icone(SSeta, d, y + (h - 18) / 2, 18, ComAlfa(f ? kTexto : kTexto3, a)); d -= 10; }
        const float wv = std::min(380.0f, LarguraTexto(FCorpo, q.valor)), larg = d - wv - x - 40;
        Texto(FCorpo, d - wv, y + (h - AlturaLinha(FCorpo)) / 2, q.valor, ComAlfa(f ? kTexto : kTexto2, a), 380);
        if(q.detalhe.empty()) Texto(FCorpo, x + 20, y + (h - AlturaLinha(FCorpo)) / 2, q.rotulo, ComAlfa(kTexto, a), larg);
        else {
            Texto(FCorpo, x + 20, y + 9, q.rotulo, ComAlfa(kTexto, a), larg);
            Texto(FPequena, x + 20, y + 38, q.detalhe, ComAlfa(kTexto2, a), larg);
        }
        y += h + 8;
    }
    if(total <= fim - gy) Texto(FPequena, x + 4, y + 8, sec.nota, kTexto3, w - 8);
    Texto(FTitulo, kMargem, 92, "Ajustes", kTexto);
    Texto(FMedia, x, 98, sec.nome, kTexto);
    Texto(FPequena, x, 134, sec.texto, kTexto2, w);
    Rodape();
    if(g_dentro) { std::vector<Dica> d; if(l[g_foco].acao) d.push_back(Dica{BX, l[g_foco].dica.empty() ? "Mudar" : l[g_foco].dica}); d.push_back(Dica{BO, "Voltar"}); Dicas(d); }
    else if(TemAcao(l)) Dicas({{BX, "Entrar"}});
}

// Desligar vem primeiro e já em foco (pedido do usuário): o próprio menu é a confirmação, e círculo desiste.
void MenuDeEnergia() {
    std::vector<Opcao> op;
    op.push_back(Opcao{"Desligar", []() { Executar(Desligar); }, false});
    op.push_back(Opcao{"Reiniciar", []() { Executar(Reiniciar); }, false});
    op.push_back(Opcao{"Suspender", Suspender, false});
    AbrirMenu("Desligar o console", "Suspender corta a imagem do HDMI, e a TV pode se desligar sozinha. O HEN e os downloads continuam; qualquer botão do controle traz tudo de volta.", op);
}

}
