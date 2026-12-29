// O que dá para abrir no console e como a lista é filtrada e ordenada.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "notas.hpp"

namespace martini {

// Hd: instalado no disco, em /dev_hdd0/game; o console abre. TipoPs1: imagem de disco.
enum Tipo { TipoApp, TipoPs3Hd, TipoPs3Iso, TipoPs3Pasta, TipoPs1, TipoPs1Hd, TipoPs2Hd, TipoPspHd };

struct Jogo {
    Jogo() : tipo(TipoApp), iconePos(0), iconeTam(0), fundoPos(0), fundoTam(0), tamanho(0), nota(0) {}
    Tipo tipo;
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
};

struct Uso { Uso() : vezes(0), ultima(0), segundos(0), favorito(false) {} std::uint32_t vezes; std::uint64_t ultima, segundos; bool favorito; };  // segundos: jogados
typedef std::map<std::string, Uso> Usos;  // por Jogo::Chave()

enum Filtro { FiltroTodos, FiltroFavoritos, FiltroPs3, FiltroPs2, FiltroPs1, FiltroPsp, FiltroApps, FiltroTotal };
const char *NomeDoFiltro(int f);
const char *NomeDoTipo(Tipo t);
const char *SistemaDoTipo(Tipo t);  // PS3, PS2, PS1, PSP ou APP
// Pela categoria do PARAM.SFO. false: não abre sozinho (atualização, dados, save).
bool TipoDaCategoria(const std::string &categoria, const std::string &id, Tipo &t);
bool Passa(const Jogo &j, const Usos &u, int filtro);

// Índices de |jogos| que passam no filtro e na busca. |recentes|: último aberto primeiro.
std::vector<int> Selecionar(const std::vector<Jogo> &jogos, const Usos &u, int filtro, const std::string &busca, bool recentes);

std::string EscreverUsos(const Usos &u);
void LerUsos(const std::string &json, Usos &u);
std::string QuandoLegivel(std::uint64_t quando, std::uint64_t agora);  // "há 3 dias"
std::string TempoDeJogo(std::uint64_t segundos);  // "12 h 30 min"

}
