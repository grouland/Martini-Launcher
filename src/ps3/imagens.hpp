// Capas e fundos carregados em segundo plano, com memória fixa.
#pragma once
#include <string>
#include "video.hpp"

namespace martini {

const int kMiniL = 320, kMiniA = 180;  // captura de tela na página do jogo
const int kFaixaL = 784, kFaixaA = 290;  // o destaque de Jogos e Homebrews
const int kCapaL = 256, kCapaA = 256;  // quadrada: a caixa do jogo é cortada, e o ICON0 fica inteiro sobre o halo

struct Capa { Capa() : pronta(false), falhou(false), entrada(0) {} bool pronta, falhou; float entrada; Textura arte, halo; };  // halo: a arte borrada

extern const char kPastaCapas[];
// Onde fica o PARAM.SFO de um pacote da internet, guardado junto com a capa dele.
std::string FichaGuardada(const std::string &url);

void IniciarImagens();
// |fonte| tem um lugar por linha, na ordem de preferência: vale o primeiro que abrir. Um lugar é
//   um caminho do console (|pos| e |tam| dizem onde a imagem está dentro dele, e só valem para o primeiro caminho);
//   um endereço http(s) de imagem; ou "icone:" ou "fundo:" e o endereço de um PKG ou ISO, para tirar a imagem de dentro.
// "melhor:" antes de um endereço: enquanto não está guardado, vale o que vier depois; ao chegar, assume o lugar.
// O que vem da internet fica guardado em kPastaCapas. Vazio devolve 0.
// Chame a cada quadro em que a imagem aparece: as que ninguém pede cedem o lugar.
Capa *PedirCapa(const std::string &fonte, u64 pos = 0, u64 tam = 0);
// Com a mesma |fonte| de PedirFundo e os cantos arredondados: a captura de tela, em 16:9, e a faixa do destaque, que já
// vem escura onde o texto fica. O halo delas não existe.
Capa *PedirMini(const std::string &fonte);
Capa *PedirFaixa(const std::string &fonte);
// Fundo de tela cheia. Devolve 0 enquanto carrega ou se não há.
const Textura *PedirFundo(const std::string &fonte, u64 pos, u64 tam, float &opacidade);
void AvancarImagens(float dt);

}
