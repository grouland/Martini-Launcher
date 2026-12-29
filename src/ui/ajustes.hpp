// O que as duas partes da tela Ajustes compartilham: tela_ajustes.cpp (o Martini) e ajustes_do_ps3.cpp (o console).
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "telas.hpp"

namespace martini {

struct Linha { std::string rotulo, detalhe, valor; std::function<void()> acao; std::string dica; };  // sem ação, só informa

// Menu de uma escolha só; a atual vem marcada e em foco.
template<class F> void Escolher(const std::string &titulo, const std::string &texto, const std::vector<std::string> &nomes, int atual, F aplicar) {
    std::vector<Opcao> op;
    for(std::size_t i = 0; i < nomes.size(); ++i) op.push_back(Opcao{nomes[i] + (int(i) == atual ? "  (atual)" : ""), [aplicar, i]() { aplicar(int(i)); }, false});
    AbrirMenu(titulo, texto, op, atual > 0 ? atual : 0);
}

const char kReiniciarParaAplicar[] = "Reiniciar para aplicar";

// tela_ajustes.cpp
bool PodeFechar();       // avisa e devolve false durante uma instalação
void SemModulo();
Linha LinhaDoModulo(const std::string &detalhe);
void ReiniciarComAviso();

// ajustes_do_ps3.cpp
void EntrarNoPs3(int pagina);                  // ao abrir a seção: pede os valores ao menu do PS3
void CuidarDoPs3(int pagina);                  // a cada quadro, com a seção na tela
void JuntarLinhasDoPs3(int pagina, std::vector<Linha> &r);
void EntrarNoFirmware();
void JuntarLinhasDoFirmware(std::vector<Linha> &r);

}
