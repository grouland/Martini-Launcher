// Leitura por posição: arquivo no console, arquivo no PC ou memória nos testes.
#pragma once
#include <cstddef>
#include <cstdint>

namespace martini {

struct Leitor {
    virtual ~Leitor() {}
    virtual bool Ler(std::uint64_t pos, void *destino, std::size_t n) = 0;
    virtual std::uint64_t Tamanho() = 0;
};

inline std::uint16_t Be16(const void *p) { const std::uint8_t *b = (const std::uint8_t *)p; return std::uint16_t(b[0] << 8 | b[1]); }
inline std::uint32_t Be32(const void *p) { const std::uint8_t *b = (const std::uint8_t *)p; return std::uint32_t(b[0]) << 24 | b[1] << 16 | b[2] << 8 | b[3]; }
inline std::uint64_t Be64(const void *p) { return std::uint64_t(Be32(p)) << 32 | Be32((const std::uint8_t *)p + 4); }
inline std::uint16_t Le16(const void *p) { const std::uint8_t *b = (const std::uint8_t *)p; return std::uint16_t(b[1] << 8 | b[0]); }
inline std::uint32_t Le32(const void *p) { const std::uint8_t *b = (const std::uint8_t *)p; return std::uint32_t(b[3]) << 24 | b[2] << 16 | b[1] << 8 | b[0]; }

}
