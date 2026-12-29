// Opções do PS3: o que cada valor quer dizer. Quem lê e grava é o módulo residente; a tabela, para os dois, é opcoes.def.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "leitor.hpp"

namespace martini {

typedef std::map<std::string, std::string> Opcoes;  // "net/enable" -> "1"; as de rede dizem "*" no lugar da senha

enum { PagRede, PagVideo, PagSom, PagFilmes, PagMusica, PagJogos, PagSistema, PagData, PagEnergia, PagControles, PagPais, PagTotal };
struct Escolha { std::string valor, nome; };
struct OpcaoDoPs3 { int pagina; std::string chave, rotulo, detalhe; std::vector<Escolha> nomes; };
const std::vector<OpcaoDoPs3> &OpcoesDoPs3();
std::string PedidoDaPagina(int pagina);          // as linhas que leem todas as opções dela
// "Ligado"; "" se não foi lida. Valor fora da lista vira "Outro (7)".
std::string NomeDoValor(const OpcaoDoPs3 &o, const Opcoes &v);
std::string ValorDe(const Opcoes &o, const std::string &chave);
bool Recusou(const Opcoes &resposta);            // alguma gravação do pedido não foi aceita

// Um idioma vale para BD, DVD e arquivos do disco. |qual|: 0 menus, 1 áudio, 2 legendas.
const std::vector<std::string> &Idiomas();
int IdiomaDe(const Opcoes &o, int qual);         // -1: não lido, diferentes entre si ou fora da lista
std::vector<std::string> LinhasDoIdioma(int qual, int idioma);
const std::vector<std::string> &Fusos();         // a posição na lista é o valor do PS3
// Importar CD: formato e qualidade juntos, "AAC 128 kbps".
const std::vector<std::string> &Importacoes();
int ImportacaoDe(const Opcoes &o);
std::vector<std::string> LinhasDaImportacao(int i);
struct Pais { const char *nome, *sigla; };
const std::vector<Pais> &Paises();               // da classificação de BD e DVD
int PaisDe(const Opcoes &o);
std::string LinhaDoPais(int i);

struct RedeSemFio { std::string nome; int seguranca; };
// Resposta do módulo: o número do pedido na primeira linha, depois "nome<TAB>valor". Junta em |o|, com o resultado de cada
// gravação em "=nome". false: é de outro pedido.
bool LerResposta(const std::string &texto, const std::string &numero, Opcoes &o, std::vector<RedeSemFio> &redes);

bool EnderecoIp(const std::string &s);     // "192.168.0.10"
bool MascaraDeRede(const std::string &s);  // "255.255.255.0"
// "servidor:porta"; sem a porta vale 8080.
bool LerProxy(const std::string &s, std::string &servidor, int &porta);

enum { SemSenha = 0, SenhaWep = 1, SenhaWpaTkip = 2, SenhaWpa = 3, SenhaWpa2Tkip = 5, SenhaWpa2 = 6, SenhaWpaOuWpa2 = 7 };
std::string NomeDaSeguranca(int s);
bool SenhaServe(int seguranca, const std::string &senha);

// A resolução do console: automática, ou a maior de uma lista do que a TV aceita (modeid no registro do PS3).
enum { VideoAutomatico, Video1080p, Video1080i, Video720p, VideoComum, VideoOutro };
int ResolucaoDe(const Opcoes &o);
std::vector<std::string> LinhasDaResolucao(int r);  // o que gravar

// Saída de som. A automática só existe no HDMI.
enum { SomAutomatico, SomHdmi, SomOptico, SomAnalogico, SomOutro };
int SaidaDeSom(const Opcoes &o);
std::vector<std::string> LinhasDoSom(int s);

// A versão mais nova na lista oficial de atualizações ("4.93"), ou "".
std::string VersaoNaLista(const std::string &lista);
// A versão que um PS3UPDAT.PUP instala, ou "" se o arquivo não é um.
std::string VersaoDoPup(Leitor &pup);

}
