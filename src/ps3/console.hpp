// O que só existe no console: Cobra/HEN, montar disco e iniciar outro programa.
#pragma once
#include <string>
#include <vector>
#include "../core/biblioteca.hpp"
#include "../core/trofeus.hpp"

namespace martini {

struct InfoConsole { std::string firmware; int cobra; bool hen; };  // cobra 0x0850 = 8.50; 0 = sem
const InfoConsole &Console();
void DetectarConsole();

// Jogos e aplicativos em /dev_hdd0 e nos pendrives.
std::vector<Jogo> VarrerBiblioteca();

// Monta o disco do jogo. Só com Cobra ou HEN.
bool Montar(const Jogo &j, std::string &erro);
// Fecha o Martini e abre o programa, avisando o módulo residente. Só volta se o arquivo não existir.
bool Iniciar(const Jogo &j, std::string &erro);

// --- Módulo residente (src/residente): fica no menu do PS3, abre o Martini sozinho e mede as horas de jogo ---
enum EstadoModulo { ModuloDesligado, ModuloCarregando, ModuloAtivo, ModuloSemHen, ModuloTravou, ModuloFalhou };
EstadoModulo Modulo();
// Demora alguns segundos: chame de uma tarefa. |insistir| tenta de novo depois de ter travado o console.
void LigarModulo(bool insistir = false);
void DesligarModulo();
// Abrir com o HEN e voltar ao fim de cada jogo. Só muda a lista de início do HEN com o módulo ativo.
bool MudarTelaInicial(bool liga, std::string &erro);
bool ListaDeInicioEmDia();        // a linha do Martini está lá: reinstalar o HEN apaga a lista
void ConfirmarAbertura();         // o Martini abriu bem: zera a conta de tentativas do módulo
std::string RecolherSessoes();    // o texto das sessões de jogo terminadas
void EsquecerSessoes();           // depois de somadas e salvas

// Troféus do usuário ligado, um conjunto por jogo.
std::vector<Conjunto> LerTrofeus();

}
