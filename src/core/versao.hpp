// Versões do próprio Martini: comparar e escolher uma release do GitHub.
#pragma once
#include <cstdint>
#include <string>

namespace martini {

// Menor que zero se |a| é mais antiga. "0.2.0-beta.2" < "0.2.0-beta.10" < "0.2.0".
int CompararVersoes(const std::string &a, const std::string &b);

struct Release {
    Release() : tamanho(0), beta(false) {}
    std::string versao, url, sha256, notas;
    std::uint64_t tamanho;
    bool beta;
};

enum Procura { ReleaseNova, ReleaseEmDia, ReleaseNenhuma, ReleaseSemPacote, ReleaseIlegivel };
// |json| é a lista de releases da API. Só aceita pacote com soma SHA-256 e endereço começado por |origem|.
Procura EscolherRelease(const std::string &json, const std::string &atual, bool beta, const std::string &origem, Release &nova);

}
