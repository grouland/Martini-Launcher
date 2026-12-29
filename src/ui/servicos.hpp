// O que roda por trás das telas: biblioteca, lojas, fila de downloads e configurações.
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "../core/acervo.hpp"
#include "../core/base.hpp"
#include "../core/biblioteca.hpp"
#include "../core/catalogo.hpp"
#include "../core/opcoes.hpp"
#include "../core/trofeus.hpp"
#include "../ps3/console.hpp"
#include "../ps3/sistema.hpp"

namespace martini {

struct Loja { Loja() : ativa(true), jogos(false) {} std::string nome, endereco; bool ativa, jogos; };  // jogos: alimenta as telas Jogos e Homebrews
enum EstadoItem { NaFila, Baixando, Instalando, ParaInstalar, Concluido, Falhou, Cancelado };
struct Config {
    Config() : discoDireto(true), apagarPkg(true), atualizarSozinho(false), versoesBeta(false), contarHoras(true), voltar(true), instalarPeloPs3(true), mostrarFps(false), telaLenta(false), lojasReunidas(false), resolucao(0), ventoinha(0), alvo(65), fixa(50), webmanInstalando(0), musica("*"), sons("*") {}
    bool discoDireto;  // false: monta o disco e deixa abrir pelo menu do PS3
    bool apagarPkg;
    bool atualizarSozinho, versoesBeta;  // do próprio Martini
    bool contarHoras;      // módulo residente na memória
    bool voltar;           // voltar ao Martini quando um jogo aberto por ele termina
    bool instalarPeloPs3;  // false: extraído pelo Martini, sem fechar, mas fora do menu do PS3 até refazer o banco dele
    bool mostrarFps;
    bool telaLenta;        // em 1080p a tela não chegou a 60 quadros por segundo: a automática abre em 720p
    bool lojasReunidas;    // as lojas gravadas antes da 1.3 já foram postas em Jogos e Homebrews, uma vez
    int resolucao;         // ResolucaoAutomatica, Resolucao720 ou ResolucaoDoConsole (video.hpp)
    int ventoinha, alvo, fixa;  // ModoVentoinha, °C e %
    int webmanInstalando;      // 0 não, 1 o instalador dele está sendo extraído, 2 foi aberto (por aqui ou pela Biblioteca): na volta, o Martini confere
    std::string musica, sons;  // códigos de sons/lista.tsv; "" desligado, "*" o padrão
    std::vector<Loja> lojas;
    std::string webmanPerguntado;  // a versão do Martini que já ofereceu a abertura com o HEN
    std::string foraAvisados;  // os títulos fora do menu do PS3 de que a pessoa já foi avisada
    std::vector<std::string> lojasVistas;  // endereços do lojas.json do pacote que já entraram: quem tirou uma não a recebe de novo
};
extern Config g_config;
extern Usos g_usos;
extern Organizacao g_org;  // abas e coleções da Biblioteca
void CarregarConfig();
void SalvarConfig();
bool SalvarUsos();
bool SalvarOrganizacao();

// --- Biblioteca ---
void PedirVarredura();
// true quando uma varredura terminou; |saida| recebe a lista nova.
bool VarreduraPronta(std::vector<Jogo> &saida);
bool Varrendo();
bool TrofeusProntos(std::vector<Conjunto> &saida);  // idem, depois de cada varredura
bool FichaDoCodigo(const std::string &id, Ficha &f);  // false também enquanto a base não foi lida

// --- Módulo residente ---
void MudarContagem(bool liga);  // carrega ou tira o módulo, em segundo plano
bool LicencaNoConsole(const std::string &conteudo);  // pela última varredura; true enquanto não houve nenhuma
bool SaiuDoInicio(std::string &erro);  // uma vez: a linha que as versões antigas puseram na lista do HEN foi tirada, ou deu |erro|
// O instalador oficial do webMAN MOD, que vem no pacote: entra na fila, e a tela o abre quando estiver extraído.
bool PrepararWebman(std::string &erro);
EstadoItem EstadoDoInstaladorDoWebman(std::string &mensagem);  // Cancelado também se ele não está na fila nem no disco
void ApagarInstaladorDoWebman();
void PedirMedidas();            // temperatura, ventoinha e relógio, em segundo plano
bool MedidasAtuais(Medidas &m); // a última leitura; false: ainda não houve

// --- Configurações do PS3: cada pedido entra numa fila e roda em segundo plano ---
struct EstadoDoPs3 {
    EstadoDoPs3() : procurou(false), falhou(false), versao(0) {}
    Opcoes valores;                  // tudo o que já foi lido
    std::vector<RedeSemFio> redes;   // da última procura
    bool procurou;                   // terminou uma procura de redes desde o último PedirRedes
    bool falhou;                     // o módulo não respondeu ao último pedido
    std::string oficial, pendrive;   // versões de firmware; "" enquanto não procurou, "?" se não achou
    int versao;
};
bool PegarDoPs3(EstadoDoPs3 &e);     // copia só quando há novidade
bool OcupadoComPs3();
void LerDoPs3(int pagina);
// Grava, relê e avisa com |feito|. |religar| refaz a conexão de rede. |senha|: a do controle dos pais.
void GravarNoPs3(const std::vector<std::string> &linhas, const std::string &feito, bool religar = false, const std::string &senha = "");
void PedirRedes();
void TestarInternet();
void PedirFirmware();
bool AvisoDoPs3(std::string &texto, bool &erro);  // um por vez, para a tela mostrar

// --- Pacotes que já estão no console ou num pendrive ---
struct PacoteLocal { std::string caminho, nome, codigo; u64 tamanho; bool tema; };
void PedirPacotes();
bool ProcurandoPacotes();
std::vector<PacoteLocal> Pacotes();
bool InstalarPacote(const PacoteLocal &p, std::string &erro);  // pela fila, com o instalador do Martini
void ApagarPacote(const PacoteLocal &p);

u64 LivreNoDisco();  // o valor da última consulta, feita em segundo plano

// --- Lojas ---
enum EstadoLista { ListaVazia, ListaCarregando, ListaPronta, ListaErro };
struct Pagina {
    Pagina() : estado(ListaVazia), id(0), atualizando(false), guardada(false), mudou(false) {}
    EstadoLista estado;
    int id;
    bool atualizando;  // mostra a lista guardada enquanto busca a nova
    bool guardada;     // não deu para buscar: é a última que veio, ou a do pacote
    bool mudou;        // a que veio da internet é diferente da guardada
    std::string titulo, endereco, erro; std::vector<ItemLoja> itens;
};
void AbrirPagina(const std::string &titulo, const std::string &endereco);  // também aceita um arquivo do console
bool PaginaMudou(Pagina &p);  // copia só quando há novidade

// Procura um lojas.json na raiz de um pendrive ou do disco, em segundo plano. LojasIncluidas conta o resultado, uma vez.
bool CatalogoDescontinuado(const std::string &endereco);
void IncluirLojasDeArquivo();
bool LojasIncluidas(std::string &titulo, std::string &texto);

// Os jogos das lojas ligadas que têm a marca |jogos|, para as telas Jogos e Homebrews.
struct EstadoDoAcervo { EstadoDoAcervo() : atualizando(false), guardado(false) {} bool atualizando, guardado; };
void PedirAcervo();  // pode ser chamada a cada quadro: só lê de novo quando muda quais lojas estão ligadas
typedef std::shared_ptr<const Acervo> AcervoLido;  // são milhares de itens: todos olham para o mesmo
bool AcervoMudou(AcervoLido &saida, EstadoDoAcervo &e);  // só quando há novidade

// --- O que a página de um jogo busca na internet, em segundo plano ---
// Podem ser chamadas a cada quadro, até a resposta deixar de ser PedidoEmCurso.
enum EstadoPedido { PedidoEmCurso, PedidoPronto, PedidoSemDados, PedidoFalhou };
EstadoPedido PedirFicha(const std::string &conteudos, FichaDaLoja &f);  // Content IDs, um por linha: vale o primeiro que tiver ficha
EstadoPedido PedirAtualizacoes(const std::string &codigo, std::vector<ItemLoja> &v);

// --- Fila ---
// ParaInstalar: baixado e conferido; quem instala é o PS3, com o Martini fechado (InstalarProntos).
struct Transferencia {
    Transferencia() : id(0), estado(NaFila), feito(0), total(0), velocidade(0), cancelar(false), entregue(false), oferecer(false) {}
    int id;
    ItemLoja item;
    EstadoItem estado;
    u64 feito, total;
    u32 velocidade;       // bytes por segundo
    std::string mensagem; // erro, ou onde o arquivo ficou
    std::string titulo;   // código do título instalado
    bool cancelar;
    std::string pronto;   // o pacote que o instalador do PS3 vai abrir
    bool entregue;        // já foi mandado para ele: ao voltar, o Martini confere
    bool oferecer;        // ficou pronto agora: a tela pergunta uma vez
};
bool VemJunto(const ItemLoja &it);  // o pacote do item já está dentro do Martini
bool Enfileirar(const ItemLoja &it, std::string &erro);
void CancelarItem(int id);
void RepetirItem(int id);
void LimparTerminados();
std::vector<Transferencia> Fila();
int EmAndamento();
int Prontos();         // quantos esperam o instalador do PS3
bool HaProntoNovo();   // uma vez, quando não há mais nada baixando
bool EntregaConferida(int &entraram, int &faltaram, int &semCerteza);  // uma vez, na volta do instalador do PS3
bool InstalarProntos(std::string &erro);  // true: feche o Martini agora
bool AlgoInstalando();  // também durante a troca do próprio Martini
bool PausarInstalacoes(bool pausa);  // false se há uma em curso; os downloads continuam

// Apaga o título em segundo plano. DesinstalacaoPronta conta o resultado, uma vez.
void Desinstalar(const Jogo &j);
bool DesinstalacaoPronta(std::string &nome, bool &ok);

void EncerrarServicos();  // antes de sair ou de abrir um jogo: espera a troca de arquivos e grava a fila

void IniciarServicos();  // depois de CarregarConfig

}
