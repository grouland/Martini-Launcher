// Estado comum, as seis telas e a página do título.
#pragma once
#include <vector>
#include "componentes.hpp"
#include "servicos.hpp"

namespace martini {

enum Aba { AbaJogos, AbaBiblioteca, AbaTrofeus, AbaLoja, AbaDownloads, AbaAjustes, AbaTotal };

struct Estado {
    Estado() : aba(AbaJogos), topo(-1), carregou(false), sair(false), tempo(0) {}
    int aba;
    int topo;       // ícone da barra do alto com o controle; -1 enquanto ele está na tela
    std::vector<Jogo> jogos;
    std::vector<Conjunto> trofeus;  // o conquistado mais recente primeiro
    bool carregou;  // já houve uma varredura completa
    bool sair;
    float tempo;
};
extern Estado g;

void IrPara(int aba);
void SubirAoTopo();                   // a tela chama quando "cima" não tem mais para onde ir
void Escurecer();                     // a próxima tela surge do escuro
void DesenharQuadro();                // a tela inteira; o teclado chama enquanto está aberto

// Teclado do Martini. Só volta quando a pessoa conclui ou desiste. |endereco| mostra os atalhos de endereço.
bool Teclado(const std::string &titulo, std::string &texto, bool endereco = false);
void DesenharTeclado(float dt);
void DesenharAmbiente(float dt);
void BibliotecaMudou();               // depois de cada varredura

void Abrir(const Jogo &j);            // monta se precisar, e inicia
void OpcoesDoJogo(const Jogo &j);
void Favoritar(const Jogo &j);
bool Abrindo();                       // cobrindo a tela com "Abrindo..."
void DesenharAbertura(float dt);

// Imagem de um título: a fonte (ver PedirCapa) e onde ela está dentro do primeiro lugar.
struct Arte { Arte() : pos(0), tam(0) {} Arte(const std::string &f, u64 p, u64 t) : fonte(f), pos(p), tam(t) {} std::string fonte; u64 pos, tam; };
Arte CapaDe(const Jogo &j);
Arte FundoDe(const Jogo &j);
Arte CapaDe(const ItemLoja &it);      // a do título instalado; a da loja; a do código; a de dentro do pacote
Arte FundoDe(const ItemLoja &it);
Capa *Pedir(const Arte &a);
void BannerDoTitulo(const std::string &chave, const Arte &capa, const Arte &fundo, float dt);  // tela cheia
void Iluminar(const Arte &capa);      // luz ambiente das abas sem fundo próprio

const Jogo *JogoPeloCodigo(const std::string &id);
std::string VersaoAqui(const std::string &id);  // versão do título instalado, sem ler o disco; vazio se não está
const Conjunto *TrofeusDe(const Jogo &j);
Uso UsoDe(const Jogo &j);
std::string ResumoDe(const std::string &id);  // gênero, ano e estúdio

// Página com capa, banner, informações e troféus; cobre a aba.
void AbrirTitulo(const Jogo &j);
void AbrirTitulo(const ItemLoja &it);
void AbrirTitulo(const Conjunto &c);
bool TituloAberto();
void TratarTitulo(u32 b);     void DesenharTitulo(float dt);
void PedirDownload(const ItemLoja &it);

void TratarTrofeus(u32 b);    void DesenharTrofeus(float dt);
void TratarJogos(u32 b);      void DesenharJogos(float dt);
void TratarBiblioteca(u32 b); void DesenharBiblioteca(float dt);
void TratarLoja(u32 b);       void DesenharLoja(float dt);
void TratarDownloads(u32 b);  void DesenharDownloads(float dt);
void TratarAjustes(u32 b);    void DesenharAjustes(float dt);
void AdicionarLoja();

}
