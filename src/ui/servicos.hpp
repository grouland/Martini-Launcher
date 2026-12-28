// O que roda por trás das telas: biblioteca, lojas, fila de downloads e configurações.
#pragma once
#include <string>
#include <vector>
#include "../core/base.hpp"
#include "../core/biblioteca.hpp"
#include "../core/catalogo.hpp"
#include "../core/trofeus.hpp"
#include "../ps3/sistema.hpp"

namespace martini {

struct Loja { Loja() : ativa(true) {} std::string nome, endereco; bool ativa; };
struct Config {
    Config() : discoDireto(true), apagarPkg(true), atualizarSozinho(false), versoesBeta(false), contarHoras(true), telaInicial(false), perguntouInicio(false) {}
    bool discoDireto;  // false: monta o disco e deixa abrir pelo menu do PS3
    bool apagarPkg;
    bool atualizarSozinho, versoesBeta;  // do próprio Martini
    bool contarHoras;      // módulo residente na memória
    bool telaInicial, perguntouInicio;  // abrir com o HEN e voltar ao fim de cada jogo
    std::vector<Loja> lojas;
};
extern Config g_config;
extern Usos g_usos;
void CarregarConfig();
void SalvarConfig();
bool SalvarUsos();

// --- Biblioteca ---
void PedirVarredura();
// true quando uma varredura terminou; |saida| recebe a lista nova.
bool VarreduraPronta(std::vector<Jogo> &saida);
bool Varrendo();
bool TrofeusProntos(std::vector<Conjunto> &saida);  // idem, depois de cada varredura
bool FichaDoCodigo(const std::string &id, Ficha &f);  // false também enquanto a base não foi lida

// --- Módulo residente ---
void MudarContagem(bool liga);  // carrega ou tira o módulo, em segundo plano
bool MudarInicio(bool liga);    // grava a escolha e avisa na tela o que aconteceu

// --- Lojas ---
enum EstadoLista { ListaVazia, ListaCarregando, ListaPronta, ListaErro };
struct Pagina { Pagina() : estado(ListaVazia), id(0) {} EstadoLista estado; int id; std::string titulo, endereco, erro; std::vector<ItemLoja> itens; };
void AbrirPagina(const std::string &titulo, const std::string &endereco);  // também aceita um arquivo do console
bool PaginaMudou(Pagina &p);  // copia só quando há novidade

// --- Fila ---
enum EstadoItem { NaFila, Baixando, Instalando, Concluido, Falhou, Cancelado };
struct Transferencia {
    Transferencia() : id(0), estado(NaFila), feito(0), total(0), velocidade(0), cancelar(false) {}
    int id;
    ItemLoja item;
    EstadoItem estado;
    u64 feito, total;
    u32 velocidade;       // bytes por segundo
    std::string mensagem; // erro, ou onde o arquivo ficou
    std::string titulo;   // código do título instalado
    bool cancelar;
};
bool VemJunto(const ItemLoja &it);  // o pacote do item já está dentro do Martini
bool Enfileirar(const ItemLoja &it, std::string &erro);
void CancelarItem(int id);
void RepetirItem(int id);
void LimparTerminados();
std::vector<Transferencia> Fila();
int EmAndamento();
bool AlgoInstalando();  // também durante a troca do próprio Martini
bool PausarInstalacoes(bool pausa);  // false se há uma em curso; os downloads continuam

// Apaga o título em segundo plano. DesinstalacaoPronta conta o resultado, uma vez.
void Desinstalar(const Jogo &j);
bool DesinstalacaoPronta(std::string &nome, bool &ok);

void EncerrarServicos();  // antes de sair ou de abrir um jogo: espera a troca de arquivos e grava a fila

void IniciarServicos();  // depois de CarregarConfig

}
