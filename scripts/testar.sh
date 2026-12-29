#!/bin/bash
# Regras do núcleo, offline. A zlib do PC entra pela biblioteca que a imagem já tem, com o cabeçalho da do PS3. Roda dentro da imagem martini-ps3dev, na raiz do projeto.
set -e
o=/tmp/testes; mkdir -p $o/z; cp /ps3dev/portlibs/ppu/include/z{lib,conf}.h $o/z/
for f in src/core/*.cpp scripts/nucleo.cpp; do echo "$f $o/$(basename "$f" .cpp).o"; done |
  xargs -P 8 -L 1 sh -c 'g++ -std=gnu++14 -O1 -g -Wall -Wextra -Wno-unused-result -fsanitize=address,undefined -I/tmp/testes/z -c "$0" -o "$1"'
g++ -fsanitize=address,undefined $o/*.o -l:libz.so.1 -o $o/nucleo
$o/nucleo "$@"
