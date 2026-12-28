// Troféus gravados no console: a lista (TROPCONF.SFM) e o que já foi conquistado (TROPUSR.DAT).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace martini {

enum Grau { Bronze, Prata, Ouro, Platina, GrauTotal };

struct Trofeu {
    Trofeu() : id(0), grau(Bronze), oculto(false), tem(false), quando(0) {}
    int id;
    Grau grau;
    bool oculto, tem;
    std::uint64_t quando;  // segundos desde 1970, UTC; 0 = não informado
    std::string nome, detalhe;
};

struct Conjunto {
    std::string codigo;    // NPWR00000_00
    std::string nome;
    std::string pasta;     // onde estão as imagens
    std::vector<Trofeu> itens;
    int Ganhos(int grau = -1) const;
    int Total(int grau = -1) const;
    std::uint64_t Ultimo() const;  // data do mais recente
    // Pontos ganhos sobre o total: bronze 15, prata 30, ouro 90. A platina não entra, como no PS3.
    int Porcento() const;
};

bool LerListaDeTrofeus(const std::string &sfm, Conjunto &c);
// Marca em |c| o que foi conquistado.
bool LerTrofeusGanhos(const std::string &dat, Conjunto &c);

}
