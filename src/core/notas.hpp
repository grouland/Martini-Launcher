// Notas dos jogos no Metacritic: lê a tabela que vem no pacote.
#pragma once
#include <map>
#include <string>

namespace martini {

typedef std::map<std::string, int> TabelaDeNotas;  // de 1 a 100; por código, por "?nome", ou por "PS3:" e a chave do nome

// "Uncharted™ 2: Among Thieves [BCES00509]" -> "uncharted2amongthieves". O `ferramentas.py notas` faz a mesma conta.
std::string ChaveDeNota(const std::string &nome);
// chave <tab> nota
void LerNotas(const std::string &texto, TabelaDeNotas &t);
// 0 = sem nota. O código vale para os portados. O nome só vale com |sistema| (PS1, PS2, PS3 ou PSP): um homebrew pode ter o nome de um jogo comercial.
int NotaDe(const TabelaDeNotas &t, const std::string &codigo, const std::string &sistema, const std::string &nome);

}
