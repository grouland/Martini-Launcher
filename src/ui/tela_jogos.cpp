// Abas Jogos (fileira) e Biblioteca (grade), e tudo o que se faz com um jogo.
#include "telas.hpp"
#include "../ps3/som.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include "../core/formatos.hpp"
#include "../core/texto.hpp"
#include "../core/webman.hpp"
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
const int kColecoes = 50, kNovaAba = 51;  // linhas da lista da esquerda que não são um filtro
std::vector<int> g_grade;
int g_bFiltro = FiltroTodos, g_bFoco = 0;
int g_bColecao = 0;    // a pasta aberta, com a linha Coleções escolhida
float g_bRola = 0, g_bRolaLado = 0;
bool g_bLado = false;  // controle na lista da esquerda
std::string g_busca;
const int kCol = 5;
// Escolhendo os jogos de uma aba ou coleção (|g_marca|): a grade segue a arrumação de quando a linha foi aberta, para nada pular a cada marca.
int g_marca = 0, g_marcados = 0;
Organizacao g_orgAntes, g_orgDaGrade;  // antes da primeira marca, para desmarcar; e a que a grade mostra

// --- Abrir ---
int g_abrir = 0;  // 0 nada, 1 aparecendo, 2 executando
float g_abrirV = 0;
Jogo g_abrirJogo;

const Jogo *Atual() { return g_foco < int(g_fila.size()) ? &g.jogos[g_fila[g_foco]] : 0; }
// Refeitas em Refiltrar: contar a biblioteca a cada quadro pesava.
std::map<int, int> g_contagem;
std::map<int, std::vector<int> > g_mosaico;  // as quatro primeiras capas de cada coleção
int Contar(int f) { const auto i = g_contagem.find(f); return i == g_contagem.end() ? 0 : i->second; }

bool NasPastas() { return g_bFiltro == kColecoes && !g_bColecao; }
// A aba criada ou a coleção que está na grade: a última peça dela é "Escolher jogos".
int DonaDaGrade() { return g_marca || !g_busca.empty() ? 0 : g_bFiltro == kColecoes ? g_bColecao : EhAbaCriada(g_bFiltro) ? g_bFiltro : 0; }
int NaGrade() { return g_bFiltro == kNovaAba ? 0 : NasPastas() ? int(g_org.colecoes.size()) + 1 : int(g_grade.size()) + (DonaDaGrade() ? 1 : 0); }

void Refiltrar() {
    if(EhAbaCriada(g_filtro) && g_org.NomeDe(g_filtro).empty()) g_filtro = FiltroTodos;
    if(EhAbaCriada(g_bFiltro) && g_org.NomeDe(g_bFiltro).empty()) g_bFiltro = FiltroTodos;
    if(g_bColecao && !g_org.AcharColecao(g_bColecao)) g_bColecao = 0;
    g_contagem.clear();
    g_mosaico.clear();
    g_marcados = 0;
    for(const Jogo &j : g.jogos) {
        ++g_contagem[FiltroTodos];
        ++g_contagem[g_org.AbaDe(j)];
        g_contagem[FiltroFavoritos] += Passa(j, g_usos, g_org, FiltroFavoritos);
        if(g_marca) g_marcados += Passa(j, g_usos, g_org, g_marca);
    }
    if(!g_org.colecoes.empty()) for(int i : Selecionar(g.jogos, g_usos, g_org, FiltroTodos, "", false)) for(const Organizacao::Colecao &c : g_org.colecoes) {
        if(!c.jogos.count(g.jogos[i].Chave())) continue;
        ++g_contagem[c.id];
        if(g_mosaico[c.id].size() < 4) g_mosaico[c.id].push_back(i);
    }
    g_fila = Selecionar(g.jogos, g_usos, g_org, g_filtro, "", true);
    if(int(g_fila.size()) > kNaFileira) g_fila.resize(kNaFileira);
    g_grade.clear();
    if(g_bFiltro != kNovaAba && !NasPastas()) g_grade = Selecionar(g.jogos, g_usos, g_marca ? g_orgDaGrade : g_org, g_bFiltro == kColecoes ? g_bColecao : g_bFiltro, g_busca, false);
    if(g_foco > int(g_fila.size())) g_foco = int(g_fila.size());
    if(!Atual()) g_acao = -1;
    g_bFoco = std::max(0, std::min(g_bFoco, NaGrade() - 1));
    if(NaGrade() == 0) g_bLado = true;
}

// Início: os filtros com algum jogo. A Biblioteca tem a lista dela, em Linhas.
std::vector<int> FiltrosDoInicio() {
    std::vector<int> r;
    for(int f = 0; f < FiltroTotal; ++f) if(f == FiltroTodos || Contar(f)) r.push_back(f);
    for(const Organizacao::Aba &a : g_org.abas) if(Contar(a.id)) r.push_back(a.id);
    return r;
}
int TrocarFiltro(int f, int passo) {
    const std::vector<int> v = FiltrosDoInicio();
    const int n = int(v.size()), i = int(std::find(v.begin(), v.end(), f) - v.begin());
    return i == n ? int(FiltroTodos) : v[(i + passo + n) % n];
}

std::vector<int> Linhas() {
    std::vector<int> r = {FiltroTodos, FiltroFavoritos};
    if(!g_marca) r.push_back(kColecoes);
    for(int f = FiltroPs3; f < FiltroTotal; ++f) r.push_back(f);
    for(const Organizacao::Aba &a : g_org.abas) r.push_back(a.id);
    if(!g_marca) r.push_back(kNovaAba);
    return r;
}
bool Apagada(int f) { return f != FiltroTodos && f < FiltroTotal && Contar(f) == 0; }
// A linha seguinte com alguma coisa; a mesma, se não há. |volta|: do fim para o começo, sem parar em "Nova aba".
int Vizinha(int passo, bool volta) {
    const std::vector<int> v = Linhas();
    const int n = int(v.size());
    int i = int(std::find(v.begin(), v.end(), g_bFiltro) - v.begin());
    for(int k = 0; k < n; ++k) {
        i += passo;
        if(volta) i = (i + n) % n;
        else if(i < 0 || i >= n) break;
        if(!Apagada(v[i]) && !(volta && v[i] == kNovaAba)) return v[i];
    }
    return g_bFiltro;
}
void AbrirLinha(int f) {
    g_bFiltro = f;
    g_bColecao = g_bFoco = 0;
    if(g_marca) g_orgDaGrade = g_org;
    if(f == kColecoes || f == kNovaAba) g_busca.clear();
    Refiltrar();
}

Simbolo SimboloDoFiltro(int f) {
    static const Simbolo s[] = {SBiblioteca, SEstrela, SPs3, SPs2, SPs1, SPsp, SHomebrew, SApp};
    return f < FiltroTotal ? s[f] : f == kColecoes ? SPasta : f == kNovaAba ? SMais : SGenero;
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
    Vazio("Nada por aqui ainda", "Baixe um título em Jogos ou Homebrews, ou copie seus jogos para PS3ISO, GAMES ou PSXISO\nno disco do PS3 ou em um pendrive.", 640, 280);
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

namespace { void AbrirMesmo(const Jogo &j); }
void Abrir(const Jogo &j) {
    if(!j.semLicenca) { AbrirMesmo(j); return; }
    std::vector<Opcao> op;
    op.push_back(Opcao{"Voltar", std::function<void()>(), false});
    op.push_back(Opcao{"Tentar abrir assim mesmo", [j]() { AbrirMesmo(j); }, false});
    AbrirMenu("Falta a licença deste jogo", j.nome + " é da PlayStation Store, e o PS3 só o abre com a licença da conta que o comprou. Ela não está neste console. "
              "Se o jogo é seu, ative a conta neste PS3 e baixe-o de novo pela PlayStation Store.", op);
}
namespace {
void AbrirMesmo(const Jogo &j) {
    // Só o programa de licença livre abre sem passar pelo console; os outros ele precisa conhecer.
    if(j.foraDoMenu && !j.livre) { RefazerBanco("O PS3 ainda não conhece este jogo", j.nome + " está no disco, mas falta na lista do PS3, e por isso não abre. "); return; }
    if(AlgoInstalando()) { Avisar("Espere a instalação terminar", "Abrir um jogo fecha o Martini e interromperia a instalação. Acompanhe em Downloads."); return; }
    const int n = EmAndamento();
    const auto ir = [j]() { g_abrirJogo = j; g_abrir = 1; g_abrirV = 0; };
    if(!n) { ir(); return; }
    std::vector<Opcao> op;
    op.push_back(Opcao{"Abrir mesmo assim", ir, false});
    op.push_back(Opcao{"Esperar os downloads", std::function<void()>(), false});
    AbrirMenu("Há downloads em andamento", "Abrir " + j.nome + " fecha o Martini. O que falta continua de onde parou na próxima vez que você entrar.", op);
}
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
    const bool webman = j.id == kInstaladorDoWebman;
    if(webman) { g_config.webmanInstalando = 2; SalvarConfig(); }  // antes: um programa livre abre na hora, e Iniciar não volta
    if(Iniciar(j, erro)) { g_abrir = 2; g.sair = true; return; }
    if(webman) { g_config.webmanInstalando = 0; SalvarConfig(); }
    Avisar("Não consegui abrir", erro);
}

void Favoritar(const Jogo &j) {
    Tocar(SomEntrar);
    Uso &u = g_usos[j.Chave()];
    u.favorito = !u.favorito;
    Recado(u.favorito ? "Adicionado aos favoritos" : "Removido dos favoritos");
    SalvarUsos();
    Refiltrar();
}

namespace {
void Guardar(const std::string &feito) {
    Refiltrar();
    if(SalvarOrganizacao()) { if(!feito.empty()) Recado(feito); }
    else Recado("Não consegui gravar a arrumação no disco", true);
}
void RecusarNome(const std::string &nome, bool cheio) {
    Recado(Aparar(nome).empty() ? "Escreva um nome" : cheio ? "Você chegou ao limite. Apague uma para criar outra" : "Esse nome já está em uso", true);
}
int Criar(bool colecao) {
    std::string nome;
    if(!Teclado(colecao ? "Nome da coleção" : "Nome da aba", nome)) return 0;
    const int id = colecao ? g_org.CriarColecao(nome) : g_org.CriarAba(nome);
    if(!id) RecusarNome(nome, g_org.NomeServe(nome));
    return id;
}
void Renomear(int id) {
    std::string nome = g_org.NomeDe(id);
    if(!Teclado(EhColecao(id) ? "Nome da coleção" : "Nome da aba", nome)) return;
    if(g_org.Renomear(id, nome)) Guardar("Nome trocado"); else RecusarNome(nome, false);
}

void ComecarEscolha(int id) {
    g_orgAntes = g_orgDaGrade = g_org;
    g_marca = id;
    g_bFiltro = FiltroTodos;
    g_bColecao = g_bFoco = 0;
    g_busca.clear();
    g_bLado = false;
    Refiltrar();
}
// Termina na aba ou na coleção que recebeu os jogos.
void TerminarEscolha() {
    const int id = g_marca;
    g_marca = 0;
    g_bFiltro = EhColecao(id) ? kColecoes : id;
    g_bColecao = EhColecao(id) ? id : 0;
    g_bFoco = 0;
    g_busca.clear();
    g_bLado = false;
    Refiltrar();
}
void Marcar(const Jogo &j) {
    const bool tinha = Passa(j, g_usos, g_org, g_marca);
    if(EhColecao(g_marca)) {
        std::set<std::string> &s = g_org.AcharColecao(g_marca)->jogos;
        if(tinha) s.erase(j.Chave()); else s.insert(j.Chave());
    } else {
        const int antes = g_orgAntes.AbaDe(j);  // desmarcado, volta para onde estava
        g_org.Mover(j, !tinha ? g_marca : antes == g_marca ? AbaAutomatica(j) : antes);
    }
    Guardar("");
}

void Mudar(const Jogo &j, int aba) { g_org.Mover(j, aba); Guardar(j.nome + " foi para " + g_org.NomeDe(aba)); }
void MenuDeAbas(const Jogo &j) {
    std::vector<Opcao> op;
    const int aqui = g_org.AbaDe(j), dele = AbaAutomatica(j);
    const auto por = [&](int f) { if(f != aqui) op.push_back(Opcao{g_org.NomeDe(f), [j, f]() { Mudar(j, f); }, false}); };
    for(const Organizacao::Aba &a : g_org.abas) por(a.id);
    op.push_back(Opcao{"Nova aba", [j]() { if(const int id = Criar(false)) Mudar(j, id); }, false});
    for(int f = FiltroPs3; f < FiltroTotal; ++f) por(f);
    AbrirMenu("Mover para outra aba", j.nome + " está em " + g_org.NomeDe(aqui) + (aqui == dele ? "" : std::string(", e o lugar de origem é ") + NomeDoFiltro(dele)) + ". Para ter o mesmo jogo em vários grupos, use as coleções.", op);
}
void PorNaColecao(const Jogo &j, int id, bool por) {
    Organizacao::Colecao *c = g_org.AcharColecao(id);
    if(!c) return;
    if(por) c->jogos.insert(j.Chave()); else c->jogos.erase(j.Chave());
    Guardar((por ? "Adicionado a " : "Tirado de ") + g_org.NomeDe(id));
}
void MenuDeColecoes(const Jogo &j) {
    std::vector<Opcao> op;
    for(const Organizacao::Colecao &c : g_org.colecoes) {
        const bool tem = c.jogos.count(j.Chave()) != 0;
        const int id = c.id;
        op.push_back(Opcao{(tem ? "Tirar de " : "Adicionar a ") + c.nome, [j, id, tem]() { PorNaColecao(j, id, !tem); }, false});
    }
    op.push_back(Opcao{"Nova coleção", [j]() { if(const int id = Criar(true)) PorNaColecao(j, id, true); }, false});
    AbrirMenu("Coleções", "Um jogo pode estar em várias coleções, e continua na aba dele.", op);
}

void OpcoesDoGrupo(int id) {
    const bool pasta = EhColecao(id);
    std::vector<Opcao> op;
    op.push_back(Opcao{"Escolher jogos", [id]() { ComecarEscolha(id); }, false});
    op.push_back(Opcao{"Trocar o nome", [id]() { Renomear(id); }, false});
    if(!pasta && g_org.abas.size() > 1) {
        if(g_org.abas.front().id != id) op.push_back(Opcao{"Mover para cima", [id]() { g_org.Deslocar(id, -1); Guardar(""); }, false});
        if(g_org.abas.back().id != id) op.push_back(Opcao{"Mover para baixo", [id]() { g_org.Deslocar(id, 1); Guardar(""); }, false});
    }
    op.push_back(Opcao{pasta ? "Apagar coleção" : "Apagar aba", [id, pasta]() {
        std::vector<Opcao> c;
        c.push_back(Opcao{"Manter", std::function<void()>(), false});
        c.push_back(Opcao{"Apagar", [id]() { const std::string n = g_org.NomeDe(id); g_org.Apagar(id); Guardar(n + " foi apagada"); }, true});
        AbrirMenu("Apagar " + g_org.NomeDe(id) + "?", pasta ? "Os jogos continuam no console e na aba deles." : "Os jogos continuam no console e voltam para a aba em que o Martini os põe.", c);
    }, true});
    AbrirMenu(g_org.NomeDe(id), "", op);
}
}

void OpcoesDoJogo(const Jogo &j) {
    std::vector<Opcao> op;
    const bool fav = UsoDe(j).favorito, hd = j.Instalado();
    op.push_back(Opcao{"Abrir", [j]() { Abrir(j); }, false});
    op.push_back(Opcao{fav ? "Tirar dos favoritos" : "Adicionar aos favoritos", [j]() { Favoritar(j); }, false});
    if(!TituloAberto()) op.push_back(Opcao{"Detalhes e troféus", [j]() { AbrirTitulo(j); }, false});
    if(!j.Caseiro() && CodigoDeJogo(j.id)) op.push_back(Opcao{"Atualizações e complementos", [j]() { AbrirExtras(j); }, false});
    op.push_back(Opcao{"Mover para outra aba", [j]() { MenuDeAbas(j); }, false});
    op.push_back(Opcao{"Coleções", [j]() { MenuDeColecoes(j); }, false});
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
u32 PosicaoDaBiblioteca() { return Juntar(Juntar(Juntar(Juntar(g_bFiltro, g_bFoco), g_bLado), u32(g_busca.size())), Juntar(g_bColecao, g_marca)); }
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
        if(b & BX) { g_busca.clear(); g_bLado = false; AbrirLinha(g_filtro); IrPara(AbaBiblioteca); }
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
// Com muitas abas, a fila de filtros anda para o escolhido ficar à vista.
void Filtros(float dt) {
    static float rola = 0;
    const std::vector<int> v = FiltrosDoInicio();
    std::vector<float> larg;
    float total = -8, alvo = 0;
    for(int f : v) {
        const float w = LarguraTexto(FPequena, g_org.NomeDe(f)) + LarguraTexto(FMini, Numeral(Contar(f))) + 36;
        if(f == g_filtro) alvo = total + 8 + w / 2 - 580;
        larg.push_back(w);
        total += w + 8;
    }
    rola = Aproximar(rola, std::max(0.0f, std::min(alvo, total - 1160)), dt, 15);
    float x = kMargem - rola;
    for(std::size_t i = 0; i < v.size(); x += larg[i++] + 8) {
        const float w = larg[i], a = std::max(0.0f, std::min(1.0f, std::min(1 - (kMargem - x) / 50, 1 - (x + w - (1280 - kMargem)) / 50)));
        if(a < 0.01f) continue;
        const std::string nome = g_org.NomeDe(v[i]);
        const bool on = v[i] == g_filtro;
        if(on) Vidro(x, 84, w, 30, 15, 1, a);
        Texto(FPequena, x + 14, 84 + (30 - AlturaLinha(FPequena)) / 2, nome, ComAlfa(on ? kTexto : kTexto2, a));
        Texto(FMini, x + 22 + LarguraTexto(FPequena, nome), 84 + (30 - AlturaLinha(FMini)) / 2 + 1, Numeral(Contar(v[i])), ComAlfa(on ? kTexto2 : kTexto3, a));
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
    if(g_marca) TerminarEscolha();  // saiu da Biblioteca no meio: o que marcou já está gravado
    const Jogo *j = Atual();
    Filtros(dt);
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
    const float ws = Selo(tx, 250, SistemaDe(*j));
    Texto(FTitulo, tx + ws + 14, 238, j->nome, kTexto, 1280 - kMargem - tx - ws - 14);

    const Uso u = UsoDe(*j);
    const Conjunto *tr = TrofeusDe(*j);
    std::string sub = NomeDoTipo(*j);
    if(!j->id.empty()) sub += "   " + j->id;
    const std::string resumo = ResumoDe(j->id);
    if(!resumo.empty()) sub += "   " + resumo;
    const float we = !j->Caseiro() || j->nota ? Etiqueta(kMargem, 314, j->nota, 1, 22) + 16 : 0;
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
    if(g.jogos.empty()) { if(b & BCima) SubirAoTopo(); return; }
    const int n = NaGrade();
    if(b & (BL1 | BR1)) { AbrirLinha(Vizinha(b & BR1 ? 1 : -1, true)); return; }
    if(b & BSelect) {
        std::string s = g_busca;
        if(!Teclado("Buscar na biblioteca", s)) return;
        if(NasPastas() || g_bFiltro == kNovaAba) AbrirLinha(FiltroTodos);
        g_busca = s;
        g_bFoco = 0;
        g_bLado = false;
        Refiltrar();
        return;
    }
    if(b & BO) {
        if(!g_busca.empty()) { g_busca.clear(); g_bFoco = 0; Refiltrar(); }
        else if(g_marca) TerminarEscolha();
        else if(g_bColecao) {
            const int id = g_bColecao;
            AbrirLinha(kColecoes);
            for(std::size_t i = 0; i < g_org.colecoes.size(); ++i) if(g_org.colecoes[i].id == id) g_bFoco = int(i);
            g_bLado = false;
        }
        return;
    }
    if(g_bLado) {
        if(b & (BCima | BBaixo)) {
            const int f = Vizinha(b & BCima ? -1 : 1, false);
            if(f != g_bFiltro) AbrirLinha(f);
            else if(b & BCima) SubirAoTopo();
        }
        else if((b & BX) && g_bFiltro == kNovaAba) { if(const int id = Criar(false)) { Guardar(""); ComecarEscolha(id); } }
        else if((b & BTriangulo) && DonaDaGrade()) OpcoesDoGrupo(DonaDaGrade());
        else if((b & (BDir | BX)) && n) g_bLado = false;
        return;
    }
    if(b & BEsq) { if(g_bFoco % kCol > 0) --g_bFoco; else g_bLado = true; }
    if((b & BDir) && g_bFoco % kCol < kCol - 1 && g_bFoco + 1 < n) ++g_bFoco;
    if(b & BCima) { if(g_bFoco >= kCol) g_bFoco -= kCol; else SubirAoTopo(); }
    if((b & BBaixo) && g_bFoco / kCol < (n - 1) / kCol) g_bFoco = std::min(n - 1, g_bFoco + kCol);
    if(g_bLado || g_bFoco >= n) return;
    if(NasPastas()) {
        const bool nova = g_bFoco == int(g_org.colecoes.size());
        const int id = nova ? 0 : g_org.colecoes[g_bFoco].id;
        if((b & BX) && nova) { if(const int c = Criar(true)) { Guardar(""); ComecarEscolha(c); } }
        else if(b & BX) { g_bColecao = id; g_bFoco = 0; Refiltrar(); }
        else if((b & BTriangulo) && !nova) OpcoesDoGrupo(id);
        return;
    }
    if(g_bFoco >= int(g_grade.size())) { if(b & BX) ComecarEscolha(DonaDaGrade()); return; }
    const Jogo j = g.jogos[g_grade[g_bFoco]];
    if(g_marca) { if(b & BX) Marcar(j); }
    else if(b & BX) Abrir(j);
    else if(b & BTriangulo) OpcoesDoJogo(j);
    else if(b & BQuadrado) Favoritar(j);
}

namespace {
const float kPeca = 156;

// Quadro de vidro com um símbolo: "Nova coleção" e "Escolher jogos".
void PecaDeAcao(const char *nome, float x, float y, bool foco, float a) {
    Vidro(x, y, kPeca, kPeca, kPeca / 8, foco ? 0.6f : 0.2f, a);
    Icone(SMais, x + (kPeca - 48) / 2, y + (kPeca - 48) / 2, 48, ComAlfa(foco ? kTexto : kTexto2, a));
    if(foco && g_focoAceso) Foco(x - 4, y - 4, kPeca + 8, kPeca + 8, kPeca / 8 + 4, g_relogio, a);
    Texto(FPequena, x + 2, y + kPeca + 9, nome, ComAlfa(foco ? kTexto : 0xFFFFFFD0, a), kPeca - 4);
}
// Coleção: uma pasta de vidro com as quatro primeiras capas.
void PecaDePasta(const Organizacao::Colecao &c, float x, float y, bool foco, float a) {
    Vidro(x, y, kPeca, kPeca, kPeca / 8, foco ? 0.6f : 0.2f, a);
    const std::vector<int> &m = g_mosaico[c.id];
    if(m.empty()) Icone(SPasta, x + (kPeca - 56) / 2, y + (kPeca - 56) / 2, 56, ComAlfa(kTexto2, a));
    const float lado = 66, borda = (kPeca - 2 * lado - 6) / 2;
    // Só as linhas à vista pedem capas: o cache guarda 56, e uma terceira linha de pastas o faria reler sem parar.
    if(y < 600) for(std::size_t i = 0; i < m.size(); ++i) {
        const Jogo &q = g.jogos[m[i]];
        DesenharCapa(Pedir(CapaDe(q)), x + borda + (i % 2) * (lado + 6), y + borda + (i / 2) * (lado + 6), lado, lado, q.nome, 0, a);
    }
    if(foco && g_focoAceso) Foco(x - 4, y - 4, kPeca + 8, kPeca + 8, kPeca / 8 + 4, g_relogio, a);
    const int n = Contar(c.id);
    Texto(FPequena, x + 2, y + kPeca + 9, c.nome, ComAlfa(foco ? kTexto : 0xFFFFFFD0, a), kPeca - 4);
    Texto(FMini, x + 2, y + kPeca + 32, Numeral(n) + (n == 1 ? " jogo" : " jogos"), ComAlfa(kTexto3, a));
}
void PecaDeJogo(const Jogo &q, float x, float y, bool f, float a) {
    DesenharCapa(Pedir(CapaDe(q)), x, y, kPeca, kPeca, q.nome, f ? 1 : 0, a);
    Texto(FPequena, x + 2, y + kPeca + 9, q.nome, ComAlfa(f ? kTexto : 0xFFFFFFD0, a), kPeca - 4);
    if(g_marca) {
        const bool tem = Passa(q, g_usos, g_org, g_marca);
        RetRedondo(x + kPeca - 38, y + 8, 30, 30, 15, ComAlfa(tem ? kOliva : 0x04060CB0, a));
        Icone(tem ? SCerto : SMais, x + kPeca - 33, y + 13, 20, ComAlfa(tem ? kEscuro : kTexto2, a));
        Texto(FMini, x + 2, y + kPeca + 32, tem ? "Escolhido" : g_org.NomeDe(g_org.AbaDe(q)), ComAlfa(tem ? kOliva : kTexto3, a), kPeca - 4);
        return;
    }
    if(UsoDe(q).favorito) { RetRedondo(x + kPeca - 28, y + 6, 22, 22, 11, ComAlfa(0x04060CB0, a)); Icone(SEstrelaCheia, x + kPeca - 24, y + 10, 14, ComAlfa(kOliva, a)); }
    std::string sub = NomeDoTipo(q);
    const u64 seg = UsoDe(q).segundos;
    const Conjunto *tr = TrofeusDe(q);
    if(seg >= 60) sub = TempoDeJogo(seg);
    if(tr) { char v[12]; snprintf(v, sizeof v, "   %d%%", tr->Porcento()); sub += v; }
    Texto(FMini, x + 2, y + kPeca + 32, sub, ComAlfa(kTexto3, a), kPeca - 4);
    if(!q.Caseiro() || q.nota) Etiqueta(x + 2, y + kPeca + 52, q.nota, a);
}

// Rola para a linha escolhida ficar à vista, e some antes do título.
void ListaDaBiblioteca(float dt) {
    const std::vector<int> v = Linhas();
    const float topo = 152, passo = 48, cabe = 484;
    const int i = int(std::find(v.begin(), v.end(), g_bFiltro) - v.begin());
    g_bRolaLado = Aproximar(g_bRolaLado, std::max(0.0f, std::min(i * passo - cabe / 2, v.size() * passo - cabe)), dt, 15);
    for(std::size_t k = 0; k < v.size(); ++k) {
        const int f = v[k];
        const float y = topo + k * passo - g_bRolaLado, a = std::max(0.0f, std::min(1.0f, 1 - (topo - y) / 20));
        if(a < 0.01f || y > 700) continue;
        ItemLateral(SimboloDoFiltro(f), f == kColecoes ? "Coleções" : f == kNovaAba ? "Nova aba" : g_org.NomeDe(f),
                    f == kNovaAba ? "" : Numeral(f == kColecoes ? int(g_org.colecoes.size()) : Contar(f)), y, f == g_bFiltro, f == g_bFiltro && g_bLado, Apagada(f), a);
    }
}
}

void DesenharBiblioteca(float dt) {
    if(g.jogos.empty()) { SemJogos(); return; }
    const int n = NaGrade();
    const bool pastas = NasPastas();
    const float gx = 341, gy = 156, passoX = 177, passoY = 250;
    const int linhas = (n + kCol - 1) / kCol, linha = g_bFoco / kCol;
    // Cabem duas linhas: a do foco fica embaixo, com a anterior à vista.
    g_bRola = Aproximar(g_bRola, linhas > 2 && linha > 0 ? (linha - 1) * passoY : 0, dt, 14);
    for(int k = 0; k < n; ++k) {
        const float x = gx + (k % kCol) * passoX, y = gy + (k / kCol) * passoY - g_bRola;
        if(y < -passoY || y > 720) continue;
        const bool f = k == g_bFoco && !g_bLado;
        // Some por baixo do título ao rolar, em vez de passar por cima dele.
        const float a = y < gy ? std::max(0.0f, 1 - (gy - y) / 70) : 1;
        if(a < 0.01f) continue;
        if(pastas) { if(k < int(g_org.colecoes.size())) PecaDePasta(g_org.colecoes[k], x, y, f, a); else PecaDeAcao("Nova coleção", x, y, f, a); }
        else if(k < int(g_grade.size())) PecaDeJogo(g.jogos[g_grade[k]], x, y, f, a);
        else PecaDeAcao("Escolher jogos", x, y, f, a);
    }

    Texto(FTitulo, kMargem, 92, "Biblioteca", kTexto);
    const int q = pastas ? int(g_org.colecoes.size()) : int(g_grade.size());
    std::string cab = g_bFiltro == kNovaAba ? "Nova aba" : pastas ? "Coleções" : g_bColecao ? "Coleções / " + g_org.NomeDe(g_bColecao) : g_org.NomeDe(g_bFiltro);
    std::string sub = Numeral(q) + (pastas ? q == 1 ? " coleção" : " coleções" : q == 1 ? " item" : " itens");
    if(!g_busca.empty()) cab = "Busca: " + g_busca;
    if(g_marca) {
        sub = (g_busca.empty() ? cab : cab + ", em " + g_org.NomeDe(g_bFiltro)) + "   " + Numeral(g_marcados) + (g_marcados == 1 ? " escolhido" : " escolhidos");
        cab = "Escolha os jogos de " + g_org.NomeDe(g_marca);
    }
    if(g_bFiltro == kNovaAba) sub.clear();
    const float wt = std::min(560.0f, Texto(FMedia, gx, 98, cab, kTexto, 560));
    Texto(FPequena, gx + wt + 14, 106, sub, kTexto2, 1280 - kMargem - gx - wt - 14);
    ListaDaBiblioteca(dt);
    if(g_bFiltro == kNovaAba) Vazio("Uma aba sua", "Aperte X, dê um nome e escolha os jogos.\nEles saem da aba em que estão e passam para a nova.", 780, 300);
    else if(n == 0) Vazio(g_busca.empty() ? "Nada nesta aba" : "Nenhum resultado", g_busca.empty() ? "Use L1 e R1 para trocar." : "Aperte SELECT para buscar outra coisa.", 780, 300);
    Rodape();

    std::vector<Dica> d;
    const bool naPeca = n && !g_bLado, noJogo = naPeca && !pastas && g_bFoco < int(g_grade.size());
    if(g_marca) { if(noJogo) d.push_back(Dica{BX, Passa(g.jogos[g_grade[g_bFoco]], g_usos, g_org, g_marca) ? "Desmarcar" : "Marcar"}); }
    else if(g_bFiltro == kNovaAba) d.push_back(Dica{BX, "Criar"});
    else if(noJogo) d = {{BX, "Abrir"}, {BTriangulo, "Opções"}};
    else if(naPeca && pastas && g_bFoco < int(g_org.colecoes.size())) d = {{BX, "Abrir"}, {BTriangulo, "Opções"}};
    else if(naPeca) d.push_back(Dica{BX, pastas ? "Criar" : "Escolher"});
    else if(DonaDaGrade()) d.push_back(Dica{BTriangulo, g_bColecao ? "Opções da coleção" : "Opções da aba"});
    d.insert(d.end(), {{BSelect, "Buscar"}, {BL1, ""}, {BR1, "Aba"}});
    if(!g_busca.empty()) d.push_back(Dica{BO, "Limpar busca"});
    else if(g_marca) d.push_back(Dica{BO, "Concluir"});
    else if(g_bColecao) d.push_back(Dica{BO, "Voltar"});
    Dicas(d);
}

}
