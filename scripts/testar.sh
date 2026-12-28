#!/bin/bash
# Regras do núcleo, offline. Roda dentro da imagem martini-ps3dev, na raiz do projeto.
set -e
o=/tmp/testes; mkdir -p $o
for f in src/core/*.cpp scripts/nucleo.cpp; do echo "$f $o/$(basename "$f" .cpp).o"; done |
  xargs -P 8 -L 1 sh -c 'g++ -std=gnu++14 -O1 -g -Wall -Wextra -Wno-unused-result -fsanitize=address,undefined -c "$0" -o "$1"'
g++ -fsanitize=address,undefined $o/*.o -o $o/nucleo
$o/nucleo "$@"
