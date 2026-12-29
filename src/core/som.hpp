// Som: lê WAV em ADPCM (IMA) e mistura a música de fundo com os sons de navegação. Não conhece a saída de áudio.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace martini {

// WAV de 48 kHz, mono ou estéreo, em blocos independentes: dá para começar de qualquer um.
class Onda {
public:
    Onda() : canais_(0), porBloco_(0), quadros_(0), bloco_(0), inicio_(0) {}
    bool Abrir(std::string &bytes);  // fica com os bytes; false se não é um WAV que o Martini toca
    int Canais() const { return canais_; }
    std::uint32_t Quadros() const { return quadros_; }
    std::uint32_t PorBloco() const { return porBloco_; }
    void Bloco(std::uint32_t i, std::int16_t *saida) const;  // PorBloco() * Canais() amostras, intercaladas
    void Tudo(std::vector<std::int16_t> &saida) const;
private:
    std::string dados_;
    int canais_;
    std::uint32_t porBloco_, quadros_, bloco_;
    std::size_t inicio_;
};

struct ItemDeSom { std::string codigo, nome, autor; };
// "musica" ou "sons", TAB, código, TAB, nome, TAB, autor. O primeiro de cada tipo é o padrão.
void LerListaDeSons(const std::string &texto, std::vector<ItemDeSom> &musicas, std::vector<ItemDeSom> &sons);

// O código gravado, ou o padrão se ele não está mais na lista. "" é desligado e continua "".
std::string SomEscolhido(const std::vector<ItemDeSom> &lista, const std::string &codigo);

enum Som { SomMover, SomEntrar, SomVoltar, SomAviso, SomTotal };

// Quem chama cuida para as funções não rodarem ao mesmo tempo.
class Mesa {
public:
    Mesa();
    ~Mesa();
    void TrocarMusica(Onda *nova);   // fica com ela; 0 deixa sem música. A atual some aos poucos antes
    void Pausar(bool sim) { pausa_ = sim; }  // também aos poucos, e continua de onde parou
    void TrocarSom(int qual, std::vector<std::int16_t> &mono);
    void Tocar(int qual);
    bool Calada() const;             // a música já sumiu e nenhum som está no ar
    void Misturar(float *saida, int quadros);  // estéreo, de -1 a 1
private:
    Mesa(const Mesa &);
    void AvancarMusica(float &e, float &d);
    Onda *musica_, *proxima_;
    bool trocar_, pausa_;
    std::uint32_t pos_, noBloco_;    // quadro da música, e o bloco que está em |aberto_|
    float volume_;                   // 0 a 1, o que sobe e desce nas trocas
    std::vector<std::int16_t> aberto_, som_[SomTotal];
    struct Voz { int som; std::size_t pos; } voz_[4];
    int vez_;
};

}
