// O que só existe no console: Cobra/HEN, montar disco e iniciar outro programa.
#pragma once
#include <set>
#include <string>
#include <vector>
#include "../core/biblioteca.hpp"
#include "../core/opcoes.hpp"
#include "../core/trofeus.hpp"

namespace martini {

struct InfoConsole { std::string firmware; int cobra; bool hen; };  // cobra 0x0850 = 8.50; 0 = sem
const InfoConsole &Console();
void DetectarConsole();

// Jogos e aplicativos em /dev_hdd0 e nos pendrives.
std::vector<Jogo> VarrerBiblioteca();

// Monta o disco do jogo. Só com Cobra ou HEN.
bool Montar(const Jogo &j, std::string &erro);
// Pede ao console para abrir o título. true: feche o Martini agora; é a saída dele que dá a vez ao jogo.
// O PS1 e o próprio Martini trocam de programa na hora, e aí esta função não volta.
bool Iniciar(const Jogo &j, std::string &erro);

// --- Módulo residente (src/residente): fica no menu do PS3, instala pacotes, volta ao fim dos jogos e mede as horas ---
enum EstadoModulo { ModuloDesligado, ModuloCarregando, ModuloAtivo, ModuloSemHen, ModuloTravou, ModuloFalhou };
EstadoModulo Modulo();
// Demora alguns segundos: chame de uma tarefa. |insistir| tenta de novo depois de ter travado o console.
void LigarModulo(bool insistir = false);
void DesligarModulo();
std::set<std::string> LicencasDoConsole();  // os Content ID das licenças das contas daqui, pelo nome dos arquivos
void AnunciarCarga();             // o módulo ainda vai ser carregado: quem depende dele espera
// Versões antigas abriam o Martini junto com o HEN, e isso travava o console (decisão do usuário, 29/12/2026: não voltar).
// Tira a linha do Martini da lista de início, sem mexer nas outras. true: havia uma e saiu.
bool SairDoInicio(std::string &erro);
// --- Abrir com o HEN: quem abre é o webMAN MOD, depois de ligar, pelo /dev_hdd0/autoexec.bat (decisão do usuário, 29/12/2026) ---
enum EdicaoDoWebman { SemWebman, WebmanLite, WebmanCompleto };  // a Lite não roda comandos ao ligar
struct Webman { Webman() : lido(false), abre(false), travou(false), edicao(SemWebman) {} bool lido, abre, travou; EdicaoDoWebman edicao; };
const Webman &WebmanDaqui();      // lido em ConfirmarAbertura
bool MudarAbertura(bool liga, std::string &erro);

void MudarVolta(bool liga);       // voltar ao Martini quando um jogo aberto por ele termina
void ConfirmarAbertura();         // o Martini abriu bem: zera a conta de tentativas do módulo
bool VoltaTravou();               // a última volta parou o console: ela fica desligada até EsquecerVolta
void EsquecerVolta();
std::string RecolherSessoes();    // o texto das sessões de jogo terminadas
void EsquecerSessoes();           // depois de somadas e salvas

// --- Ventoinha, relógio, energia e menu do PS3: quem faz é o módulo ---
struct Medidas { Medidas() : cpu(0), rsx(0), ventoinha(0), nucleo(0), memoria(0) {} int cpu, rsx, ventoinha, nucleo, memoria; };  // °C, %, MHz; 0 = não deu para ler
bool Medir(Medidas &m);  // até 2 s: chame de uma tarefa
enum ModoVentoinha { VentoinhaDoPs3, VentoinhaPorTemperatura, VentoinhaFixa };
void MudarVentoinha(int modo, int alvo, int porcento);  // vale também durante os jogos
void MudarRelogio(int nucleo, int memoria);  // 0, 0: como o console ligou
// Para fazer no menu do PS3 quando o Martini fechar: "ajustes", "firmware" ou "instalar<TAB>arquivo". false: sem o módulo.
bool PedirAoMenu(const std::string &pedido);
// Instala pelo PS3, um depois do outro, quando o Martini fechar; no fim ele volta. É o que põe o título no menu do PS3.
const std::size_t kMaxListaDeInstalacao = 8000;
bool PedirInstalacao(const std::vector<std::string> &pacotes);
enum Energia { Reiniciar, Desligar, ReconstruirBanco };
// true: feche o Martini, e o módulo faz o resto. Sem o módulo, tenta daqui e só volta se o console recusar.
bool MudarEnergia(Energia e);

// --- Configurações do PS3: quem lê e grava é o módulo, com as funções do próprio menu ---
// |linhas| segue core/opcoes.hpp. Espera a resposta até |segundos|: chame de uma tarefa. false: sem o módulo, ou ele não respondeu.
bool ConversarComMenu(const std::string &linhas, int segundos, Opcoes &o, std::vector<RedeSemFio> &redes);
// Tira a imagem do HDMI, ou a traz de volta. false: sem o módulo, e a tela fica só preta.
bool CortarTela(bool corta);
// PS3UPDAT.PUP num pendrive, na pasta PS3/UPDATE: "versão" ou "".
std::string FirmwareNoPendrive();

// --- Opções do HEN: cada uma é um arquivo que existe ou não. Valem na próxima vez que ele for ativado. ---
struct OpcaoDoHen { const char *nome, *explicacao, *arquivo; bool ligaComArquivo; };
const std::vector<OpcaoDoHen> &OpcoesDoHen();
bool LigadaNoHen(const OpcaoDoHen &o);
bool MudarNoHen(const OpcaoDoHen &o, bool liga);
std::string VersaoDoHen();   // "3.4.0"; "" sem o HEN
int ModulosDeInicio();       // quantos o HEN carrega ao ligar

// Troféus do usuário ligado, um conjunto por jogo.
std::vector<Conjunto> LerTrofeus();

}
