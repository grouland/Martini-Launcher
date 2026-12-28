// Lojas: um endereço que devolve uma lista de arquivos para baixar.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace martini {

struct ItemLoja {
    ItemLoja() : tamanho(0), pasta(false) {}
    std::string nome, url, arquivo, versao, descricao, autor, categoria, icone, fundo;
    std::string titulo_id;  // NP0APOLLO: diz se já está instalado
    std::string sha256;
    std::uint64_t tamanho;  // 0 = desconhecido
    bool pasta;             // leva a outro índice
};

// Aceita os formatos:
//  - JSON com "files" e "directories", o mesmo das lojas do NewBrew. Cada item pode ser
//    o endereço em texto ou um objeto {url, name, size, version, title_id, icon, ...};
//  - JSON que já é a lista de itens;
//  - texto separado por vírgula do PKGi (contentid,tipo,nome,descrição,rap,url,tamanho,sha256);
//  - texto com um endereço por linha.
bool LerCatalogo(const std::string &corpo, const std::string &base, std::vector<ItemLoja> &saida, std::string &erro);

// "UP0001-NP0APOLLO_00-0000000000000000" -> "NP0APOLLO"; "" se não parece um.
std::string TituloDoConteudo(const std::string &conteudo);

}
