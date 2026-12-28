// Pacote PKG do PS3: ler o índice e extrair os arquivos.
#pragma once
#include <string>
#include <vector>
#include "cripto.hpp"
#include "leitor.hpp"

namespace martini {

struct ItemPkg { std::string nome; std::uint64_t pos, tamanho; bool pasta; };

// Quem recebe os arquivos extraídos. Devolver false interrompe a extração.
struct DestinoPkg {
    virtual ~DestinoPkg() {}
    virtual bool Pasta(const std::string &nome) = 0;
    virtual bool Abrir(const std::string &nome, std::uint64_t tamanho) = 0;
    virtual bool Gravar(const void *dados, std::size_t n) = 0;
    virtual bool Fechar() = 0;
    virtual bool Progresso(std::uint64_t feito, std::uint64_t total) = 0;  // false cancela
};

class Pkg {
public:
    Pkg() : tipo_(0), final_(false), tamanho_(0), dados_(0), conteudo_(0) {}
    bool Abrir(Leitor &arquivo, std::string &erro);
    // O PARAM.SFO sai por último: sem ele, uma instalação interrompida não aparece como pronta.
    bool Extrair(Leitor &arquivo, DestinoPkg &destino, std::string &erro);

    // Um arquivo pequeno do pacote, inteiro na memória.
    bool LerItem(Leitor &arquivo, std::size_t i, std::string &saida) const;

    const std::string &Conteudo() const { return id_; }            // UP0001-NP0APOLLO_00-...
    std::string Titulo() const { return id_.size() >= 16 ? id_.substr(7, 9) : std::string(); }
    std::uint32_t TipoDeConteudo() const { return conteudo_; }     // 4 dados/atualização, 5 jogo, 9 tema
    std::uint64_t TamanhoDosDados() const;
    const std::vector<ItemPkg> &Itens() const { return itens_; }

private:
    void Decifrar(std::uint64_t pos, std::uint8_t *dados, std::size_t n) const;  // pos múltiplo de 16
    std::uint16_t tipo_;
    bool final_;
    std::uint64_t tamanho_, dados_;
    std::uint32_t conteudo_;
    std::uint8_t resumo_[16], riv_[16];
    std::string id_;
    std::vector<ItemPkg> itens_;
};

}
