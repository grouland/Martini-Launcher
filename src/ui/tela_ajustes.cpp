// Ajustes: as seções à esquerda, e as opções da seção escolhida à direita.
#include "telas.hpp"

#include <algorithm>
#include <cstdio>
#include "../core/texto.hpp"
#include "../ps3/console.hpp"
#include "atualizador.hpp"

namespace martini {
namespace {

struct Linha { std::string rotulo, detalhe, valor; std::function<void()> acao; std::string dica; };  // sem ação, só informa
enum { SecInicio, SecJogos, SecLojas, SecAtualizacao, SecSobre, SecTotal };
struct Secao { Simbolo icone; const char *nome, *texto, *nota; };
const Secao kSecoes[SecTotal] = {
    {STela, "Tela inicial", "O que acontece ao ligar o console e ao sair de um jogo.", "Para ficar no menu do PS3, aperte R2 enquanto o aviso \"Abrindo o Martini\" está na tela."},
    {SJogos, "Jogos", "Como os jogos são abertos e o que fazer com os pacotes.", "Os jogos são procurados no disco do PS3 e nos pendrives, em PS3ISO, GAMES e PSXISO."},
    {SLoja, "Lojas", "As listas de arquivos que aparecem na Loja.", "Uma loja é o endereço de uma lista na internet, ou um arquivo de lista no console."},
    {SAtualizar, "Atualização", "Versões novas do próprio Martini.", "Ajustes, lojas e horas de jogo continuam depois de atualizar."},
    {SInfo, "Sobre", "Este console e este programa.", "Programa livre, sob a licença GPLv3."},
};
int g_secao = 0, g_foco = 0;
bool g_dentro = false;  // controle nas opções da seção
float g_rola = 0;
u64 g_livre = 0;

void OpcoesDaLoja(std::size_t i) {
    const Loja l = g_config.lojas[i];
    std::vector<Opcao> op;
    op.push_back(Opcao{l.ativa ? "Desativar" : "Ativar", [i]() { g_config.lojas[i].ativa = !g_config.lojas[i].ativa; SalvarConfig(); }, false});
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
    if(Modulo() == ModuloSemHen) { Avisar("Ative o HEN primeiro", "A contagem usa um módulo que fica no menu do PS3, e só o HEN consegue carregá-lo. Ative o HEN e abra o Martini de novo."); return; }
    if(Modulo() == ModuloTravou || Modulo() == ModuloFalhou) {
        std::vector<Opcao> op;
        op.push_back(Opcao{"Tentar de novo", []() { MudarContagem(true); }, false});
        op.push_back(Opcao{"Deixar desligado", []() { MudarContagem(false); }, false});
        AbrirMenu("O módulo do Martini não está rodando", Modulo() == ModuloTravou ? "Na última vez, o console parou antes de ele terminar de carregar. Se tentar de novo e o console travar, desligue-o no botão: o Martini volta a abrir sem o módulo."
                  : "O HEN recusou o módulo, ou ele não respondeu. As horas de jogo e a tela inicial dependem dele.", op);
        return;
    }
    if(Modulo() == ModuloAtivo && g_config.telaInicial) {
        std::vector<Opcao> op;
        op.push_back(Opcao{"Manter ligado", std::function<void()>(), false});
        op.push_back(Opcao{"Desligar", []() { MudarContagem(false); }, true});
        AbrirMenu("Desligar a contagem?", "O mesmo módulo abre o Martini com o console. Sem ele, o PS3 volta a abrir no próprio menu.", op);
        return;
    }
    MudarContagem(Modulo() != ModuloAtivo);
}

std::vector<Linha> Linhas(int secao) {
    std::vector<Linha> r;
    const std::function<void()> nada;
    if(secao == SecInicio) {
        r.push_back(Linha{"Abrir o Martini com o console", "Ao ativar o HEN e ao fechar um jogo.", g_config.telaInicial ? "Ligado" : "Desligado", []() { MudarInicio(!g_config.telaInicial); }, ""});
        r.push_back(Linha{"Contar horas de jogo", "Usa um módulo pequeno que fica no menu do PS3.", EstadoDaContagem(), MudarContagemComAviso, ""});
    } else if(secao == SecJogos) {
        r.push_back(Linha{"Jogos em ISO e pasta", g_config.discoDireto ? "O jogo começa assim que você escolhe Abrir." : "O disco é montado, e você abre pelo menu do PS3.", g_config.discoDireto ? "Abrir direto" : "Só montar", []() { g_config.discoDireto = !g_config.discoDireto; SalvarConfig(); }, ""});
        r.push_back(Linha{"Depois de instalar um PKG", g_config.apagarPkg ? "O pacote sai do disco quando a instalação termina." : "O pacote fica em /dev_hdd0/packages.", g_config.apagarPkg ? "Apagar" : "Guardar", []() { g_config.apagarPkg = !g_config.apagarPkg; SalvarConfig(); }, ""});
        r.push_back(Linha{"Procurar jogos de novo", "Para o que você copiou com o Martini aberto.", Varrendo() ? "Procurando" : "", []() { PedirVarredura(); Recado("Procurando jogos"); }, "Procurar"});
    } else if(secao == SecLojas) {
        for(std::size_t i = 0; i < g_config.lojas.size(); ++i) {
            const Loja &l = g_config.lojas[i];
            r.push_back(Linha{l.nome, l.endereco, l.ativa ? "Ativa" : "Desativada", [i]() { OpcoesDaLoja(i); }, "Opções"});
        }
        r.push_back(Linha{"Adicionar loja", "Digite o endereço dela.", "", AdicionarLoja, "Adicionar"});
    } else if(secao == SecAtualizacao) {
        r.push_back(LinhaDaAtualizacao());
        r.push_back(Linha{"Atualização automática", "Baixa sozinha e entra na próxima abertura.", g_config.atualizarSozinho ? "Ligada" : "Desligada", []() { MudarAtualizacaoAutomatica(); if(g_config.atualizarSozinho) Recado("Versões novas entram ao abrir o Martini"); }, ""});
        r.push_back(Linha{"Versões beta", "Chegam antes e podem ter falhas.", g_config.versoesBeta ? "Ligadas" : "Desligadas", MudarVersoesBeta, ""});
    } else {
        char t[40];
        const InfoConsole &c = Console();
        snprintf(t, sizeof t, "%s %x.%02x", c.hen ? "HEN, Cobra" : "Cobra", c.cobra >> 8, c.cobra & 0xFF);
        r.push_back(Linha{"Martini Launcher", "", MARTINI_VERSAO, nada, ""});
        r.push_back(Linha{"Desbloqueio", "", c.cobra ? t : "Inativo", nada, ""});
        r.push_back(Linha{"Firmware", "", c.firmware, nada, ""});
        r.push_back(Linha{"Espaço livre", "", TamanhoLegivel(g_livre), nada, ""});
        r.push_back(Linha{"Informações e capas dos jogos", "", "GameTDB.com", nada, ""});
        r.push_back(Linha{"Código e versões", "", "github.com/grouland/Martini-Launcher", nada, ""});
    }
    return r;
}

bool TemAcao(const std::vector<Linha> &l) { for(const Linha &x : l) if(x.acao) return true; return false; }
float AlturaDa(const Linha &l) { return l.detalhe.empty() ? 50 : 70; }

}

void TratarAjustes(u32 b) {
    const std::vector<Linha> l = Linhas(g_secao);
    if(!g_dentro) {
        const int antes = g_secao;
        if(b & BCima) { if(g_secao > 0) --g_secao; else SubirAoTopo(); }
        if((b & BBaixo) && g_secao + 1 < SecTotal) ++g_secao;
        if(g_secao != antes) { g_foco = 0; g_rola = 0; }
        else if((b & (BDir | BX)) && TemAcao(l)) g_dentro = true;
        return;
    }
    if(b & (BEsq | BO)) { g_dentro = false; g_foco = 0; return; }
    if(b & BCima) { if(g_foco > 0) --g_foco; else SubirAoTopo(); }
    if((b & BBaixo) && g_foco + 1 < int(l.size())) ++g_foco;
    if((b & BX) && g_foco < int(l.size()) && l[g_foco].acao) l[g_foco].acao();
}

void DesenharAjustes(float dt) {
    static u64 visto = 0;
    if(!visto || Milis() - visto > 10000) { visto = Milis(); g_livre = EspacoLivre(); }
    const std::vector<Linha> l = Linhas(g_secao);
    const Secao &sec = kSecoes[g_secao];
    g_foco = std::min(g_foco, int(l.size()) - 1);
    const float x = 341, w = 1280 - kMargem - x, gy = 184, fim = 600;
    float total = 0, yf = 0;
    for(std::size_t i = 0; i < l.size(); ++i) { if(int(i) == g_foco) yf = total; total += AlturaDa(l[i]) + 8; }
    g_rola = Aproximar(g_rola, std::max(0.0f, std::min(yf - 160, total - (fim - gy))), dt, 15);
    float y = gy - g_rola;
    for(std::size_t i = 0; i < l.size(); ++i) {
        const Linha &q = l[i];
        const float h = AlturaDa(q), a = y < gy ? std::max(0.0f, 1 - (gy - y) / 50) : 1;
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
    for(int i = 0; i < SecTotal; ++i) ItemLateral(kSecoes[i].icone, kSecoes[i].nome, i == SecAtualizacao && HaVersaoNova() ? "Nova" : "", 156 + i * 50, i == g_secao, i == g_secao && !g_dentro);
    Rodape();
    if(g_dentro) { std::vector<Dica> d; if(l[g_foco].acao) d.push_back(Dica{BX, l[g_foco].dica.empty() ? "Mudar" : l[g_foco].dica}); d.push_back(Dica{BO, "Voltar"}); Dicas(d); }
    else if(TemAcao(l)) Dicas({{BX, "Entrar"}});
}

}
