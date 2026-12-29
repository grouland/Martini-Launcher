// Controle e avisos do console.
#pragma once
#include <string>
#include <ppu-types.h>

namespace martini {

enum Botao {
    BCima = 1, BBaixo = 2, BEsq = 4, BDir = 8, BX = 16, BO = 32, BQuadrado = 64, BTriangulo = 128,
    BL1 = 256, BR1 = 512, BL2 = 1024, BR2 = 2048, BStart = 4096, BSelect = 8192, BL3 = 16384, BR3 = 32768
};

void IniciarControle();
// Botões apertados neste quadro. Direção segurada repete, cada vez mais rápido.
u32 LerControle();
bool Repetindo();                  // a direção de LerControle veio de um botão segurado
bool PediuSair();                  // "Sair do jogo" no menu do PS3
bool MenuDoSistemaAberto();

u32 BotoesSegurados();
void RepetirEdicao(bool liga);     // no teclado, apagar e mover o cursor também repetem

int MinutosDoFuso();               // a hora do console vem em UTC

#ifdef MARTINI_TESTE
std::string FotoPedida();          // nome da captura pedida pelo roteiro neste quadro, ou ""
bool Filmando(bool gravou = false);  // |gravou| conta mais um quadro, para as legendas
bool TextoDoRoteiro(std::string &texto);  // o roteiro responde ao teclado com "texto ..."
#endif

}
