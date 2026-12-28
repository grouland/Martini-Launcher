// Regras do módulo residente que dá para conferir no PC: a lista de início do HEN e as sessões de jogo.
#pragma once
#include <string>
#include "biblioteca.hpp"

namespace martini {

// boot_plugins.txt com ou sem |linha|, sem mexer nas outras. |outras| conta os módulos que não são |linha|.
std::string EditarPlugins(const std::string &texto, const std::string &linha, bool por, int &outras);
bool TemPlugin(const std::string &texto, const std::string &linha);

// Soma em |u| as linhas "jogo<TAB>início<TAB>segundos". Devolve quantas valeram.
int SomarSessoes(const std::string &texto, Usos &u);
// O que foi jogado por fora do Martini é anotado pelo código ("id:BLES01234"); passa para o jogo da biblioteca.
bool LigarSessoes(const std::vector<Jogo> &jogos, Usos &u);

}
