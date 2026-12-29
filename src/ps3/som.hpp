// Saída de áudio: música de fundo e sons de navegação. Os arquivos ficam em USRDIR/sons (ver core/som.hpp).
#pragma once
#include <string>
#include <vector>
#include "../core/som.hpp"

namespace martini {

void IniciarSom(const std::string &musica, const std::string &sons);  // códigos, ou "" para desligado; volta logo
void EncerrarSom();                          // a música some e a saída é devolvida ao PS3
const std::vector<ItemDeSom> &Musicas();
const std::vector<ItemDeSom> &ConjuntosDeSons();
void MudarMusica(const std::string &codigo); // em segundo plano
void MudarSons(const std::string &codigo);
void Tocar(Som s);
void PausarMusica(bool sim);                 // pode ser chamada a cada quadro

}
