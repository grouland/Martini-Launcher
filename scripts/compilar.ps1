# Roda os testes offline e gera dist\MartiniLauncher.pkg. Exige o Docker aberto.
param([switch]$SemTestes)
$ErrorActionPreference = 'Stop'
$raiz = (Resolve-Path "$PSScriptRoot\..").Path
foreach ($i in @(@('martini-ps3dev', @()), @('martini-modulo', @('--target', 'modulo')))) {
    docker image inspect $i[0] *> $null
    if ($LASTEXITCODE) {
        Write-Host "Montando o ambiente $($i[0]) (só na primeira vez, alguns minutos)..."
        docker build @($i[1]) -t $i[0] "$raiz\docker"
        if ($LASTEXITCODE) { exit 1 }
    }
}
if (-not $SemTestes) {
    docker run --rm -v "${raiz}:/projeto" martini-ps3dev bash scripts/testar.sh
    if ($LASTEXITCODE) { Write-Host 'Os testes falharam; o pacote não foi gerado.'; exit 1 }
}
# Os pacotes da loja padrão entram no do Martini; só baixa o que falta.
docker run --rm -v "${raiz}:/projeto" martini-ps3dev bash scripts/pacotes.sh
if ($LASTEXITCODE) { exit 1 }
# O módulo que fica no menu do PS3 é feito em outra imagem e entra no pacote.
docker run --rm -v "${raiz}:/projeto" -v martini-build:/build martini-modulo make modulo
if ($LASTEXITCODE) { exit 1 }
docker run --rm -v "${raiz}:/projeto" -v martini-build:/build martini-ps3dev make -j8 pacote
exit $LASTEXITCODE
