// Informações e capas de títulos comerciais pelo código (BLES01234). Os dados são da GameTDB.
#pragma once
#include <string>

namespace martini {

struct Ficha { std::string nome, estudio, editora, ano, generos, jogadores, idade; };

// |base| é o jogos.tsv: uma linha por título, em ordem de código.
bool AcharNaBase(const std::string &base, const std::string &id, Ficha &f);
// "Ação, Aventura   2007   EA Redwood Shores   1 jogador"
std::string ResumoDaFicha(const Ficha &f);

// Endereços da capa, do melhor para o pior, separados por '\n'. "" se o código não é comercial.
std::string CapasDoCodigo(const std::string &id);
// "cdrom:\SCUS_941.63;1" -> "SCUS-94163"
std::string SerieDePs1(const std::string &systemCnf);

}
