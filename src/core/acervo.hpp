// Acervo: os jogos de todas as lojas numa lista só, um cartão por jogo, para as telas Jogos e Homebrews.
#pragma once
#include <string>
#include <vector>
#include "biblioteca.hpp"
#include "catalogo.hpp"

namespace martini {

// |jogos| são os cartões, em ordem de nome. |de[i]| diz quais |arquivos| são do cartão i: jogos, demonstrações,
// complementos e atualizações, nesta ordem. Complemento sem jogo na lista fica em |arquivos|, fora de todo cartão.
struct Acervo {
    std::vector<ItemLoja> jogos, arquivos;
    std::vector<std::vector<int> > de;
};

// Junta por código do título e por nome (sem marca, sistema, idioma e "demo"). Homebrew só se junta com homebrew: pode
// ter o nome de um jogo comercial. Nenhum arquivo é descartado por ter o mesmo código: vira mais uma versão.
// |tabela| é a generos.tsv, |base| a jogos.tsv e |classes| a classes.tsv. Esvazia |listas|, para não dobrar a memória.
void FiltrarCatalogoPs3(std::vector<ItemLoja> &itens, const std::string &tabela);
void MontarAcervo(std::vector<std::vector<ItemLoja> > &listas, const std::string &tabela, const std::string &base, const Classes &classes, Acervo &a);
// Os arquivos que servem para o jogo instalado com este código: complementos e atualizações.
std::vector<ItemLoja> ExtrasDoCodigo(const Acervo &a, const std::string &codigo);

extern const char kGeneroPs3[], kGeneroDemo[];  // o "gênero" dos oficiais, que as listas trazem sem etiqueta

enum Ordem { MelhorNota, PiorNota, MaisBaixados, MenosBaixados, Novidades, Menores, Maiores, PorNome, OrdemTotal };
// Quem não tem o dado que decide a ordem vai para o fim, e não para o começo. Notas iguais: o mais baixado primeiro.
// O empate final é a ordem de |acervo|, que já vem por nome: comparar nomes aqui travaria a tela.
void Ordenar(std::vector<int> &quais, const std::vector<ItemLoja> &acervo, int ordem);
// Todas as palavras precisam aparecer no nome (de qualquer versão), no autor, no gênero ou na descrição.
bool CasaBusca(const ItemLoja &it, const std::string &busca);

// O nome sem o que descreve o arquivo: "Trine™ (DEMO)" -> "Trine", |demo|; "Oddworld (PSX)" -> "Oddworld", |sistema| PS1.
std::string NomeLimpo(const std::string &nome, std::string &sistema, bool &demo);

// Tem letra japonesa, chinesa ou coreana, que o Martini não desenha.
bool Oriental(const std::string &s);

// --- Ficha da loja oficial, que dá descrição, capa e capturas de tela pelo código do conteúdo ---
struct FichaDaLoja { std::string descricao, generos, editora, data, fundo; std::vector<std::string> capturas; };
std::string EnderecoDaFicha(const std::string &conteudo);  // "" se o conteúdo não é de uma loja conhecida
std::string CapaDaLoja(const std::string &conteudo);
bool LerFichaDaLoja(const std::string &json, FichaDaLoja &f);
std::string EscreverFicha(const FichaDaLoja &f);           // para guardar no console; LerFicha é o par
bool LerFicha(const std::string &json, FichaDaLoja &f);

// --- Atualizações oficiais de um título, a lista que o próprio PS3 consulta ---
std::string EnderecoDasAtualizacoes(const std::string &codigo);
bool LerAtualizacoes(const std::string &xml, const std::string &codigo, std::vector<ItemLoja> &saida);  // da mais antiga para a mais nova

}
