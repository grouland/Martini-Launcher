// Formatos do PS3 lidos pelo launcher: PARAM.SFO, imagem ISO e folha CUE.
#pragma once
#include <map>
#include <string>
#include <vector>
#include "leitor.hpp"

namespace martini {

typedef std::map<std::string, std::string> Sfo;  // números viram texto decimal
bool LerSfo(const void *dados, std::size_t n, Sfo &saida);
// Um pacote vai entrar na pasta de um título que já existe. true: fica o PARAM.SFO de lá. É o caso do complemento, que
// traz uma ficha de dados (GD), sobre um jogo instalado, ou sobre dados de uma atualização mais nova.
bool FicaAFicha(const Sfo &velha, const Sfo &nova);
// O começo de um EBOOT.BIN (1 KB basta) diz se o console exige licença: 1 e 2, a da conta da PlayStation Store, com o
// |conteudo| dela; 3, livre, como os homebrews; 0, nenhuma ou não deu para saber.
int LicencaDoPrograma(const std::string &comeco, std::string &conteudo);
inline bool ExigeLicenca(int l) { return l == 1 || l == 2; }

struct ArquivoIso { std::uint64_t pos; std::uint64_t tamanho; };
// Acha "PS3_GAME/PARAM.SFO" dentro de uma ISO 9660, sem diferenciar maiúsculas.
bool AcharNaIso(Leitor &iso, const std::string &caminho, ArquivoIso &saida);

// Nomes do que há numa pasta da ISO.
bool ListarNaIso(Leitor &iso, const std::string &pasta, std::vector<std::string> &nomes);

// Um BIN de PS1 guarda setores de 2352 bytes; isto o mostra como uma ISO comum, de 2048.
struct SetoresCrus : Leitor {
    explicit SetoresCrus(Leitor &a) : a_(a) {}
    bool Ler(std::uint64_t pos, void *destino, std::size_t n);
    std::uint64_t Tamanho() { return a_.Tamanho() / 2352 * 2048; }
private:
    Leitor &a_;
};

struct Faixa { std::uint32_t lba; bool audio; };
// |bin|: arquivo citado no CUE. Sempre devolve ao menos uma faixa de dados.
// false: um BIN por faixa, que o Cobra não monta.
bool LerCue(const std::string &texto, std::string &bin, std::vector<Faixa> &faixas);

// Cartão de memória de PS1 formatado e vazio (128 KB), no formato .VM1 do PS3.
std::string CartaoDePs1();

// BLES01234, NPUB30000...: título comercial. Homebrew usa outros códigos.
bool CodigoDeJogo(const std::string &id);

}
