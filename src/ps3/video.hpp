// Desenho 2D em coordenadas de 1280x720, na resolução real do console. Cor: 0xRRGGBBAA.
#pragma once
#include <string>
#include <ppu-types.h>

namespace martini {

enum Fonte { FMini, FPequena, FCorpo, FBotao, FMedia, FTitulo, FGrande, FonteTotal };

// Memória do chip gráfico: o processador trava numa gravação de 8 bytes desalinhada ali, e o volatile
// impede o compilador de juntar duas de 4.
struct Textura { Textura() : pixels(0), rsx(0), larg(0), alt(0) {} volatile u32 *pixels; u32 rsx; int larg, alt; };

bool IniciarVideo();
bool IniciarTexto();                         // a parte demorada: já dá para desenhar imagens antes
void ComecarQuadro(u32 fundo);
void TerminarQuadro();
bool SalvarQuadro(const std::string &png);  // só na versão de teste

Textura NovaTextura(int larg, int alt);     // vive até o fim do programa
bool CarregarPng(const std::string &arquivo, Textura &t);

u32 ComAlfa(u32 cor, float a);
void Ret(float x, float y, float w, float h, u32 cor);
void RetGradV(float x, float y, float w, float h, u32 cima, u32 baixo);
void RetGradH(float x, float y, float w, float h, u32 esq, u32 dir);
void RetRedondo(float x, float y, float w, float h, float raio, u32 cor);

// Vidro fosco: o que Desfocar() viu por último, fora de foco, com um branco leve e a borda acesa no alto.
// |luz| 0..1 clareia, para seleção. Chame Desfocar() depois do fundo e antes de cada camada que cobre outra.
void Desfocar();
void Vidro(float x, float y, float w, float h, float raio, float luz = 0, float alfa = 1);
void Foco(float x, float y, float w, float h, float raio, float tempo, float alfa = 1);  // contorno com a luz que dá a volta
void FundoDesfocado(float y, float h, float cima, float baixo);  // faixa da tela inteira, com opacidade em degradê

void Brilho(float x, float y, float w, float h, float espalha, u32 cor);
void Imagem(const Textura &t, float x, float y, float w, float h, u32 cor = 0xFFFFFFFF);

// |y| é o topo da linha. |maximo| > 0 corta com "...". Devolve a largura desenhada.
float Texto(Fonte f, float x, float y, const std::string &s, u32 cor, float maximo = 0);
float LarguraTexto(Fonte f, const std::string &s);
float AlturaLinha(Fonte f);
// Quebra em até |linhas| linhas. Devolve quantas usou.
int Paragrafo(Fonte f, float x, float y, float larg, int linhas, const std::string &s, u32 cor);

}
