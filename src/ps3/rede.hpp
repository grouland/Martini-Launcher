// Única saída para a internet.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <ppu-types.h>
#include "../core/leitor.hpp"

namespace martini {

// Não use /dev_hdd0/tmp: o sistema esvazia essa pasta ao ligar, e a retomada se perderia.
const char kPastaParciais[] = "/dev_hdd0/game/MARTINI00/USRDIR/baixando";

void IniciarRede();
// Texto ou imagem pequena, na memória.
bool Buscar(const std::string &url, std::string &corpo, std::string &urlFinal, std::string &erro, u32 limite, int *http = 0);
std::string CaminhoDeEspera(const std::string &url);  // base dos nomes de um download em kPastaParciais
// Baixa para um parcial e renomeia no fim; continua de onde parou se o arquivo não mudou. |progresso| false cancela.
bool Baixar(const std::string &url, const std::string &destino, const std::string &sha256,
            std::function<bool(u64, u64)> progresso, std::string &erro);

// Lê pedaços de um arquivo na internet sem baixá-lo: serve para ver a capa dentro de um pacote de vários GB.
// Só funciona se o servidor aceitar pedidos parciais. Desiste depois de 12 MB.
class LeitorRemoto : public Leitor {
public:
    explicit LeitorRemoto(const std::string &url);
    ~LeitorRemoto();
    bool Ler(std::uint64_t pos, void *destino, std::size_t n);
    std::uint64_t Tamanho();
private:
    LeitorRemoto(const LeitorRemoto &);
    bool Pedir(u64 pos, std::size_t n, std::string &d);
    void *c_;
    u64 tam_, gasto_;
    std::map<u64, std::string> blocos_;
};

}
