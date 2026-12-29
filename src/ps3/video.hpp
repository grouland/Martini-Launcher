// Desenho 2D em coordenadas de 1280x720, na resolução real do console. Cor: 0xRRGGBBAA.
#pragma once
#include <string>
#include <ppu-types.h>

namespace martini {

enum Fonte { FMini, FPequena, FCorpo, FBotao, FMedia, FTitulo, FGrande, FonteTotal };

// Memória do chip gráfico: o processador trava numa gravação de 8 bytes desalinhada ali, e o volatile
// impede o compilador de juntar duas de 4.
struct Textura { Textura() : pixels(0), rsx(0), larg(0), alt(0) {} volatile u32 *pixels; u32 rsx; int larg, alt; };

// Automática e do console desenham no tamanho que o console usa; a escolha entre elas é de quem chama.
enum { ResolucaoAutomatica, Resolucao720, ResolucaoDoConsole };
void EscolherResolucao(int r);               // antes de IniciarVideo
std::string ResolucaoAtual();                // "720p", "1080p"
bool IniciarVideo();
void ReacenderVideo();               // depois de um corte do HDMI: pede de novo ao console a mesma imagem
bool IniciarTexto();                         // a parte demorada: já dá para desenhar imagens antes

// O que fica atrás de tudo é desenhado à parte e reaproveitado enquanto |estado| não muda. |parada|: nítida, para imagem;
// senão é uma luz desfocada, em um quarto do tamanho. Antes de ComecarQuadro. Devolve false quando não há o que refazer.
bool ComecarCena(bool parada, u32 estado);
void TerminarCena();
void ComecarQuadro(u32 fundo, bool soVeu = false);  // pinta a cena; |soVeu| quando Coberto() e nada atrás vai ser desenhado
void TerminarQuadro();
float QuadrosPorSegundo();
bool SalvarQuadro(const std::string &png);  // só na versão de teste
bool FilmarQuadro(const std::string &rgb);  // idem: acrescenta o quadro, sem compressão, ao arquivo

Textura NovaTextura(int larg, int alt);     // vive até o fim do programa
bool CarregarPng(const std::string &arquivo, Textura &t);

u32 ComAlfa(u32 cor, float a);
void Ret(float x, float y, float w, float h, u32 cor);
void RetGradV(float x, float y, float w, float h, u32 cima, u32 baixo);
void RetGradH(float x, float y, float w, float h, u32 esq, u32 dir);
void RetRedondo(float x, float y, float w, float h, float raio, u32 cor);

// Vidro fosco: a cena fora de foco, com um branco leve e a borda acesa no alto. |luz| 0..1 clareia, para seleção.
void Vidro(float x, float y, float w, float h, float raio, float luz = 0, float alfa = 1);
void Foco(float x, float y, float w, float h, float raio, float tempo, float alfa = 1);  // contorno com a luz que dá a volta
// Tira de foco e escurece tudo o que já foi desenhado, atrás de um painel. A partir daí o vidro mostra o véu.
void Cobrir(float quanto);
bool Coberto();  // no quadro anterior o véu estava inteiro: dá para não desenhar o que ele esconde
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
