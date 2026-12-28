#!/bin/bash
# Baixa para pkg/USRDIR/loja os pacotes da loja padrão que vão dentro do Martini ("included" no
# homebrews.json). Confere a soma e apaga o que saiu da lista. Roda na imagem martini-ps3dev.
set -e
cd pkg/USRDIR
python3 - > /tmp/lista <<'P'
import json
for i in json.load(open('homebrews.json', encoding='utf-8'))['files']:
    if i.get('included'): print(i['title_id'], i['sha256'], i['url'])
P
mkdir -p loja
for p in loja/*.pkg; do
  [ -e "$p" ] && ! grep -q "^$(basename "$p" .pkg) " /tmp/lista && rm "$p"
done
um() {
  p=loja/$1.pkg
  echo "$2  $p" | sha256sum -c --status 2>/dev/null && exit 0
  echo "baixando $1"
  curl -fsSL --retry 3 "$3" -o "$p.parte" && echo "$2  $p.parte" | sha256sum -c --status && mv "$p.parte" "$p" && exit 0
  rm -f "$p.parte"; echo "$1 não veio, ou veio diferente do homebrews.json"; exit 1
}
export -f um
xargs -r -P 4 -L 1 bash -c 'um "$@"' _ < /tmp/lista
