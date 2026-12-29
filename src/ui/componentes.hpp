// Peças prontas das telas. Medidas em 1280x720.
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "../core/biblioteca.hpp"
#include "../ps3/controle.hpp"
#include "../ps3/imagens.hpp"
#include "../ps3/video.hpp"

namespace martini {

// Cores (0xRRGGBBAA)
const u32 kFundo = 0x04060CFF, kTexto = 0xFFFFFFFF, kTexto2 = 0xFFFFFFA8, kTexto3 = 0xFFFFFF70;
const u32 kVidroForte = 0xFFFFFF28;  // trilho de barra e miniatura, sobre o vidro
const u32 kGraus[] = {0xD08B5AFF, 0xC9D2DEFF, 0xF0C64AFF, 0x8FD3F0FF};  // bronze, prata, ouro e platina
const u32 kOliva = 0xC8E05CFF, kErro = 0xFF6B6BFF, kEscuro = 0x0A0E18FF;
const float kMargem = 60;
extern bool g_focoAceso;  // false: o controle está na barra do alto, e a tela guarda a posição sem o contorno
extern float g_relogio;  // segundos desde a abertura, para as luzes

float Aproximar(float v, float alvo, float dt, float rapidez = 14);

// A etiqueta do Metacritic; sem nota, um traço. Devolve a largura.
float Etiqueta(float x, float y, int nota, float alfa = 1, float alt = 18);
float Selo(float x, float y, const std::string &s);      // pílula de vidro; devolve a largura
void LinhaDeVidro(float x, float y, float w, float h, float raio, bool foco, float alfa = 1);  // superfície de linha, cartão e opção
// Sem imagem em lugar nenhum, desenha uma capa com o nome, sempre da mesma cor para o mesmo título.
void DesenharCapa(Capa *c, float x, float y, float w, float h, const std::string &nome, float foco, float alfa = 1);
// Capa pequena das listas. Sem imagem, mostra o rótulo (PKG, ISO, Pasta) sobre a cor do nome.
void Miniatura(Capa *c, const std::string &nome, const std::string &rotulo, float x, float y, float w, float h, float alfa);
void Barra(float x, float y, float w, float parte, u32 cor);
void Girador(float cx, float cy, float t);
void Vazio(const std::string &titulo, const std::string &texto, float cx, float y);

void CarregarBotoes();
enum Simbolo { SJogos, SBiblioteca, STrofeus, SLoja, SDownloads, SAjustes, SEstrela, SEstrelaCheia, SPs3, SPs2, SPs1, SPsp, SApp, SAtualizar, SInfo, STela, SMais, SPontos, SSeta, SPacote, SVentoinha, SEnergia, SChave, SRede, SVideo, SSom, SFirmware, SFilme, SMusica, SRelogio, SSistema, SCadeado, SFone, SInicio, SPortados, SDescobrir, SGenero, SHomebrew, SPasta, SCerto, STotal };
void Icone(Simbolo s, float x, float y, float tam, u32 cor);
// Vira uma pílula com o texto quando |aberto| chega a 1. Devolve a largura. |cheio|: branco com o desenho escuro.
float BotaoDeIcone(Simbolo s, const std::string &texto, float x, float y, float alt, float aberto, bool cheio, u32 cor);
// Item de lista lateral: ícone, texto e, à direita, um número. |ativo| é a seção aberta; |foco|, onde está o controle.
void ItemLateral(Simbolo s, const std::string &texto, const std::string &fim, float y, bool ativo, bool foco, bool apagado = false, float alfa = 1);
float DesenharBotao(u32 botao, float x, float y, float tam, u32 cor = 0xFFFFFFFF);
struct Dica { u32 botao; std::string texto; };
void Dicas(const std::vector<Dica> &d);  // canto inferior direito
void Rodape();  // escurece o fim das listas, para as dicas não ficarem sobre o conteúdo

struct Opcao { std::string texto; std::function<void()> acao; bool perigo; };
void AbrirMenu(const std::string &titulo, const std::string &texto, const std::vector<Opcao> &op, int foco = 0);  // L1 e R1 pulam uma página
void Avisar(const std::string &titulo, const std::string &texto);
bool ModalAberto();
u32 Juntar(u32 a, u32 b);      // mistura dois números num só; serve para saber se alguma posição mudou
u32 PosicaoDoModal();
bool HouveAviso();             // uma vez para cada erro ou aviso mostrado, para o som
void TratarModal(u32 b);
void DesenharModal(float dt);
void Recado(const std::string &s, bool erro = false);  // some sozinho
void DesenharRecado(float dt);

}
