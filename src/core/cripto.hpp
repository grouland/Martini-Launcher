// O mínimo de criptografia que o pacote PKG e a conferência de downloads pedem.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace martini {

class Aes128 {  // só cifra: o PKG usa o modo contador
public:
    explicit Aes128(const std::uint8_t chave[16]);
    void Cifrar(const std::uint8_t entrada[16], std::uint8_t saida[16]) const;
private:
    std::uint32_t rk_[44];
};

void Sha1(const void *dados, std::size_t n, std::uint8_t saida[20]);

class SomaSha1 {  // em partes: a dos pacotes oficiais de atualização
public:
    SomaSha1();
    void Juntar(const void *dados, std::size_t n);
    void Fechar(std::uint8_t saida[20]);
    std::string Fechar();  // 40 dígitos hexadecimais, minúsculos
private:
    void Bloco(const std::uint8_t *p);
    std::uint32_t h_[5];
    std::uint8_t resto_[64];
    std::size_t nresto_;
    std::uint64_t total_;
};

class Sha256 {
public:
    Sha256();
    void Juntar(const void *dados, std::size_t n);
    std::string Fechar();  // 64 dígitos hexadecimais, minúsculos
private:
    void Bloco(const std::uint8_t *p);
    std::uint32_t h_[8];
    std::uint8_t resto_[64];
    std::size_t nresto_;
    std::uint64_t total_;
};

}
