// Arquivo ZIP: ler o índice e extrair um item de cada vez, sem pôr o arquivo inteiro na memória.
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "leitor.hpp"

namespace martini {

struct ItemZip { std::string nome; std::uint64_t pos, comprimido, tamanho; std::uint32_t crc; int metodo; };

// Só os arquivos; as pastas e o que está cifrado ficam de fora.
bool LerZip(Leitor &a, std::vector<ItemZip> &itens);
// |gravar| recebe os pedaços em ordem; devolver false interrompe. true só com o tamanho e a soma certos.
bool ExtrairDoZip(Leitor &a, const ItemZip &i, const std::function<bool(const void *, std::size_t)> &gravar);

}
