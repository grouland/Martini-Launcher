// Lojas: um endereço que devolve uma lista de arquivos para baixar.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "notas.hpp"

namespace martini {

struct ItemLoja {
    ItemLoja() : tamanho(0), downloads(0), nota(0), pasta(false), soCfw(false), portado(false) {}
    std::string nome, url, arquivo, versao, descricao, autor, categoria, icone, fundo;
    std::string titulo_id;  // NP0APOLLO: diz se já está instalado
    std::string versaoApp;  // APP_VER do pacote (01.00), a que se compara com a instalada; vazia = usar |versao|
    std::string sha256;
    std::string sistema;    // "PS1", "PS2", "PSP" ou "PS3": diz para que pasta vai um disco; vazio = pela extensão
    std::string data;       // da versão, "2026-12-04"; vazia = desconhecida
    std::string etiquetas;  // as da loja, entre vírgulas: ",port,racing,"
    std::string genero;     // só no acervo
    std::uint64_t tamanho;  // 0 = desconhecido
    std::uint32_t downloads;  // 0 = desconhecido
    int nota;               // do Metacritic, 0 = sem nota; num portado, a do jogo original
    bool pasta;             // leva a outro índice
    bool soCfw;             // a loja diz que não serve para o HEN
    bool portado;           // só no acervo: jogo de outro aparelho trazido para o PS3
};

// Aceita os formatos:
//  - JSON com "files" e "directories", o mesmo das lojas do NewBrew. Cada item pode ser
//    o endereço em texto ou um objeto {url, name, size, version, title_id, icon, ...};
//  - JSON que já é a lista de itens;
//  - JSON com "DATA", um objeto em que a chave é o endereço (PS3 Homebrew Catalog);
//  - JSON com "packages" e "zipped", com o arquivo de cada item em "package" (Crossflow);
//  - texto separado por vírgula do PKGi (contentid,tipo,nome,descrição,rap,url,tamanho,sha256);
//  - TSV do NoPayStation, pelas colunas do cabeçalho, sem ler RAP/licenças;
//  - texto com um endereço por linha.
bool LerCatalogo(const std::string &corpo, const std::string &base, std::vector<ItemLoja> &saida, std::string &erro);
// Remove colunas RAP do TSV NoPayStation antes do cache; outros formatos voltam idênticos.
// false: TSV NPS malformado; saída vazia e o chamador não deve gravar o cache.
bool CatalogoSemLicencas(const std::string &corpo, std::string &saida);

// Arquivo de configuração das lojas: {"lojas": [{"nome", "endereco", "ativa", "jogos"}]}.
struct LojaDeArquivo {
    LojaDeArquivo() : ativa(true), jogos(false) {}
    std::string nome, endereco;  // endereço http(s), caminho /dev_..., ou o nome de um arquivo ao lado deste
    std::string guardada;        // só no do pacote: a cópia da lista, para abrir sem internet
    bool ativa;
    bool jogos;                  // os jogos desta loja também aparecem nas telas Jogos e Portados
};
bool LerLojas(const std::string &corpo, std::vector<LojaDeArquivo> &saida, std::string &erro);

// Pasta de /dev_hdd0 em que o arquivo do item fica: PS3ISO, PSXISO, PS2ISO, PSPISO ou packages.
std::string PastaDoItem(const ItemLoja &it);
// O item é um disco dentro de um ZIP, que o Martini abre.
bool DiscoEmZip(const ItemLoja &it);
// Instalador que pode trocar arquivos do próprio PS3: numa versão de firmware errada, o console pode não ligar mais.
bool MexeNoSistema(const ItemLoja &it);

// --- Acervo: os jogos de vários catálogos numa lista só, para as telas Jogos e Portados ---
// Junta as repetições (mesmo código): nome e descrição da primeira lista que os tem, arquivo da versão mais nova.
// |tabela| é a generos.tsv; quem não está nela é classificado pelas etiquetas e pela descrição.
std::vector<ItemLoja> MontarAcervo(const std::vector<std::vector<ItemLoja> > &listas, const std::string &tabela);
enum Ordem { MelhorNota, PiorNota, MaisBaixados, MenosBaixados, Novidades, Menores, Maiores, PorNome, OrdemTotal };
// Quem não tem o dado que decide a ordem vai para o fim, e não para o começo. Notas iguais: o mais baixado primeiro.
void Ordenar(std::vector<int> &quais, const std::vector<ItemLoja> &acervo, int ordem);
// Todas as palavras precisam aparecer no nome, no autor, no gênero ou na descrição, em qualquer ordem.
bool CasaBusca(const ItemLoja &it, const std::string &busca);

// "UP0001-NP0APOLLO_00-0000000000000000" -> "NP0APOLLO"; "" se não parece um.
std::string TituloDoConteudo(const std::string &conteudo);

}
