// O que dá para abrir no console e como a lista é filtrada e ordenada.
#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "notas.hpp"

namespace martini {

// Hd: instalado no disco, em /dev_hdd0/game; o console abre. TipoPs1: imagem de disco.
enum Tipo { TipoApp, TipoPs3Hd, TipoPs3Iso, TipoPs3Pasta, TipoPs1, TipoPs1Hd, TipoPs2Hd, TipoPspHd };

// O que um título instalado é, quando o formato não diz: a tabela classes.tsv sabe pelo código. multiMAN tem código de jogo de PS3.
enum Classe { SemClasse, ClasseHomebrew, ClasseApp };  // jogo caseiro ou portado; emulador, loja ou ferramenta
typedef std::map<std::string, Classe> Classes;
void LerClasses(const std::string &tabela, Classes &c);  // "código<TAB>J" ou "código<TAB>A" por linha

struct Jogo {
    Jogo() : tipo(TipoApp), classe(SemClasse), foraDoMenu(false), semLicenca(false), livre(false), iconePos(0), iconeTam(0), fundoPos(0), fundoTam(0), tamanho(0), nota(0) {}
    Tipo tipo;
    Classe classe;
    bool foraDoMenu;      // instalado, mas o menu do PS3 não o conhece: foi extraído sem passar pelo instalador do console
    bool semLicenca;      // da PlayStation Store, e a licença não está no console
    bool livre;           // o programa não exige licença: pode ser aberto sem passar pelo menu do PS3
    std::string id;       // BLES01234, ou SCUS-94163 no PS1; vazio quando não deu para ler
    std::string trofeus;  // NPWR00000_00, o conjunto de troféus do jogo
    std::string nome;
    std::string caminho;  // pasta do título, .iso ou .cue
    std::string versao;
    std::string icone, fundo;                // arquivo de imagem no console
    std::uint64_t iconePos, iconeTam;        // dentro do arquivo, quando vem de uma ISO
    std::uint64_t fundoPos, fundoTam;
    std::uint64_t tamanho;
    int nota;                                // do Metacritic; 0 = sem nota
    const std::string &Chave() const { return caminho; }
    bool Instalado() const { return tipo == TipoApp || tipo == TipoPs3Hd || tipo >= TipoPs1Hd; }
    bool DeDisco() const { return !Instalado(); }
    bool Caseiro() const { return classe != SemClasse || tipo == TipoApp; }  // homebrew ou aplicativo: nada oficial
};

struct Uso { Uso() : vezes(0), ultima(0), segundos(0), favorito(false) {} std::uint32_t vezes; std::uint64_t ultima, segundos; bool favorito; };  // segundos: jogados
typedef std::map<std::string, Uso> Usos;  // por Jogo::Chave()

enum Filtro { FiltroTodos, FiltroFavoritos, FiltroPs3, FiltroPs2, FiltroPs1, FiltroPsp, FiltroHomebrews, FiltroApps, FiltroTotal };
const char *NomeDoFiltro(int f);
const char *NomeDoTipo(const Jogo &j);
const char *SistemaDe(const Jogo &j);  // PS3, PS2, PS1, PSP, HOMEBREW ou APP
void DarClasse(Jogo &j, const Classes &c);
int AbaAutomatica(const Jogo &j);      // de FiltroPs3 a FiltroApps

// Como a pessoa arrumou a biblioteca. Cada jogo está em uma aba só, a automática ou a escolhida, e em quantas coleções ela quiser.
// O número de uma aba criada ou de uma coleção vale como filtro em Passa e Selecionar. Jogos são guardados por Jogo::Chave():
// quem sai (pendrive tirado, desinstalado) volta para o mesmo lugar.
struct Organizacao {
    struct Aba { int id; std::string nome; };
    struct Colecao { int id; std::string nome; std::set<std::string> jogos; };
    std::vector<Aba> abas;          // na ordem da pessoa
    std::vector<Colecao> colecoes;  // por nome
    std::map<std::string, int> onde;  // só quem saiu da aba automática

    int AbaDe(const Jogo &j) const;
    void Mover(const Jogo &j, int aba);  // para a automática, esquece a escolha
    // Nome vazio, repetido ou igual ao de uma aba do Martini não serve. |menos|: a que está sendo renomeada.
    bool NomeServe(const std::string &nome, int menos = 0) const;
    int CriarAba(const std::string &nome);      // 0: nome não serve, ou já há kMaxAbas
    int CriarColecao(const std::string &nome);  // 0: idem, com kMaxColecoes
    bool Renomear(int id, const std::string &nome);
    void Apagar(int id);                 // aba ou coleção; os jogos da aba voltam para a automática
    void Deslocar(int aba, int passo);   // -1 sobe, 1 desce
    Colecao *AcharColecao(int id);
    const Colecao *AcharColecao(int id) const;
    std::string NomeDe(int f) const;     // também dos filtros do Martini; "" se não existe mais
};
const int kPrimeiraAba = 100, kPrimeiraColecao = 10000, kMaxAbas = 24, kMaxColecoes = 60;
inline bool EhColecao(int f) { return f >= kPrimeiraColecao; }
inline bool EhAbaCriada(int f) { return f >= kPrimeiraAba && f < kPrimeiraColecao; }
std::string EscreverOrganizacao(const Organizacao &o);
void LerOrganizacao(const std::string &json, Organizacao &o);
// Pela categoria do PARAM.SFO. false: não abre sozinho (atualização, dados, save).
bool TipoDaCategoria(const std::string &categoria, const std::string &id, Tipo &t);
bool Passa(const Jogo &j, const Usos &u, const Organizacao &o, int filtro);

// Índices de |jogos| que passam no filtro e na busca. |recentes|: último aberto primeiro.
std::vector<int> Selecionar(const std::vector<Jogo> &jogos, const Usos &u, const Organizacao &o, int filtro, const std::string &busca, bool recentes);

// Marca em |achados| os |codigos| que aparecem em |pedaco| do banco do menu do PS3 (metadata_db_hdd), onde cada texto termina
// em zero. Pedaços seguidos precisam se sobrepor em 9 bytes.
void TitulosNoBanco(const std::string &pedaco, const std::set<std::string> &codigos, std::set<std::string> &achados);

std::string EscreverUsos(const Usos &u);
void LerUsos(const std::string &json, Usos &u);
std::string QuandoLegivel(std::uint64_t quando, std::uint64_t agora);  // "há 3 dias"
std::string TempoDeJogo(std::uint64_t segundos);  // "12 h 30 min"

}
