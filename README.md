# Martini Launcher

**A tela inicial do seu PS3 com HEN: abre os jogos, conta as horas, mostra os troféus e baixa e instala novos.**

![Tela principal](docs/imagens/tela-principal.png)

*Captura do emulador, com jogos fictícios.*

## O que dá para fazer

| O que você faz | O que você recebe |
|---|---|
| Responde "Sim" na primeira abertura | O Martini abre sozinho quando o HEN liga e volta quando você fecha um jogo |
| Abre o Martini | Uma fileira com os jogos que você usou há pouco, com horas, troféus e ações à mão |
| Abre a Biblioteca | Tudo o que está no console, em uma grade com filtros, favoritos e busca |
| Abre os detalhes de um título | Capa, banner, estúdio, ano, gênero, horas jogadas e troféus |
| Abre os Troféus | Todos os jogos com troféus, a porcentagem de cada um e o que falta |
| Escolhe um item na Loja | O arquivo é baixado, conferido e instalado; dá para abrir em seguida |
| Abre a Loja sem internet | Os homebrews essenciais já vêm dentro do Martini e são instalados na hora, menos o ManaGunZ, que é baixado |
| Adiciona uma loja | Uma lista sua, por endereço de internet ou por arquivo no console |
| Abre o Martini quando saiu versão nova | Um aviso, e a atualização em um botão, sem pendrive |
| Fecha no meio de um download | Ele continua de onde parou quando você voltar |

## Instalação

1. Ative o HEN no PS3.
2. Copie `MartiniLauncher.pkg` para a raiz de um pendrive em FAT32.
3. No PS3, abra **Package Manager → Install Package Files** e escolha o arquivo.
4. Abra o Martini Launcher na coluna **Jogo**.

O pendrive só é preciso na primeira vez. Depois, o Martini se atualiza sozinho pela internet.

## Martini como tela inicial

Na primeira abertura com o HEN ativo, o Martini pergunta se deve ser a tela inicial. Com "Sim":

- toda vez que você ativar o HEN, ele abre sozinho;
- quando você fecha um jogo, o console volta para ele;
- **para ficar no menu do PS3, aperte R2** enquanto o aviso "Abrindo o Martini" está na tela.

Você muda isso em **Ajustes → Tela inicial**. Não precisa do webMAN MOD, e nada é gravado na
memória interna do sistema: o Martini acrescenta uma linha ao `/dev_hdd0/boot_plugins.txt`, a lista de módulos
que o próprio HEN carrega, e mantém as que já estavam lá.

**Se algo der errado:** segure R2 ao ativar o HEN, e ele não carrega nenhum módulo. Depois de duas aberturas sem
sucesso, o Martini desiste sozinho. Se você reinstalar o HEN, abra o Martini uma vez para ligar de novo.

## Horas e troféus

![Detalhes de um jogo](docs/imagens/detalhes.png)

- **Horas:** contam a partir da instalação do Martini, para jogos abertos por ele ou pelo menu do PS3. Se ele
  não for a tela inicial, abra-o uma vez a cada vez que ligar o console. Sessões com menos de 10 segundos não entram.
- **Troféus:** vêm do que o PS3 já gravou no console, do usuário que está ligado. O Martini só lê: não
  desbloqueia nem apaga troféus.
- **Porcentagem de conclusão:** é a dos troféus, com os pesos do PS3: bronze 15, prata 30 e ouro 90; a platina não
  conta. Jogos sem troféus, como os de PS1, mostram só as horas.

## Capas e informações

Para os jogos do console, o Martini mostra na hora o ícone do próprio jogo e troca pela capa da caixa quando ela chega,
da [GameTDB](https://www.gametdb.com), pelo código do jogo. Para os da loja, usa a imagem que a loja mandou, a capa da
GameTDB ou a que está dentro do pacote, lendo só o pedaço necessário. O que é baixado fica guardado. Sem nenhuma delas,
desenha uma capa com o nome. O banner é o do jogo; sem ele, a capa ampliada e desfocada.

## Atualizar

Em **Ajustes → Atualização**:

![Ajustes](docs/imagens/ajustes.png)

| Opção | O que faz |
|---|---|
| Procurar atualização | Procura agora. Se houver versão nova, mostra as novidades e **Atualizar agora**: baixa, troca e reabre |
| Atualização automática | Baixa sozinho a versão nova, que entra na próxima vez que você abrir o Martini |
| Versões beta | Inclui as versões de teste. Ao desligar, você continua na que tem até sair uma estável mais nova |

As duas chaves vêm desligadas. Lojas, ajustes, favoritos e downloads são mantidos.

## Onde colocar os jogos

No disco do PS3 (`/dev_hdd0`) ou em um pendrive:

| Pasta | O que o Martini lê |
|---|---|
| `PS3ISO` | Jogos de PS3 em `.iso`, inteiros ou divididos em `.iso.0`, `.iso.1`... |
| `GAMES` ou `GAMEZ` | Jogos de PS3 em pasta |
| `PSXISO` | Jogos de PS1 em `.cue` com `.bin`, ou `.iso`. Arquivos `.chd` não são aceitos: converta antes |

Jogos e aplicativos instalados aparecem sozinhos. ISO e pasta exigem o HEN ativo. Um jogo de PS1 é
montado, e você o abre pelo ícone de disco no menu do PS3.

## Controles

| Botão | O que faz |
|---|---|
| L2 e R2 | Trocam de tela |
| Para cima, no alto da tela | Leva à barra de ícones: escolha com esquerda e direita e entre com X |
| Para baixo, em Jogos | Leva aos botões do jogo: abrir, favoritar, detalhes e opções |
| L1 e R1 | Trocam o filtro; na loja, pulam 5 itens |
| X e círculo | Confirmam e voltam |
| Triângulo | Opções do jogo, como desinstalar |
| Quadrado | Favorita; na Loja, atualiza; em Downloads, limpa os terminados |
| SELECT | Detalhes do jogo em Jogos; busca na Biblioteca e na Loja |
| START | Ajustes |

![Menu de um jogo](docs/imagens/menu.png)

No teclado: quadrado apaga, triângulo dá espaço, L1 e R1 movem o cursor, L2 é maiúscula, L3 abre os
símbolos e R2 conclui. Segure X em uma vogal, no C ou no N para ver os acentos.

![Teclado](docs/imagens/teclado.png)

## Fazer uma loja

Uma loja é um arquivo JSON, em qualquer servidor ou no próprio console:

```json
{
  "files": [
    {
      "name": "Meu aplicativo",
      "url": "https://exemplo.com/app.pkg",
      "size": 1048576,
      "version": "01.00",
      "title_id": "MEUAPP001",
      "icon": "https://exemplo.com/icone.png",
      "banner": "https://exemplo.com/fundo.png",
      "description": "O que ele faz",
      "sha256": "soma do arquivo, opcional"
    }
  ],
  "directories": [{ "name": "Outra lista", "url": "https://exemplo.com/outra.json" }]
}
```

Só `url` é obrigatório. Sem `icon` e `banner`, as imagens saem de dentro do pacote, se o servidor aceitar
download em partes; com `title_id` de um jogo comercial, a capa e os dados vêm da GameTDB. Também servem listas CSV e TSV do PKGi e um texto com um endereço por linha.
Um `.pkg` é instalado, um `.iso` vai para `PS3ISO` e o resto vai para `/dev_hdd0/packages`.

## Compilar

Precisa do Docker aberto e do Windows com PowerShell.

| Comando | O que faz |
|---|---|
| `scripts\compilar.ps1` | Roda os testes e gera `dist\MartiniLauncher.pkg` |

## Licença e créditos

GPLv3, em [`LICENSE`](LICENSE). O Martini reaproveita ou segue o trabalho de:

- [GameTDB](https://www.gametdb.com): nomes, estúdios, anos, gêneros e capas dos jogos de PS3.
- [psx-covers](https://github.com/xlenore/psx-covers): capas dos jogos de PS1.
- [webMAN MOD](https://github.com/aldostools/webMAN-MOD) (GPLv3): sequência de montagem de discos, disco vazio e comandos do menu do PS3.
- [Prism](https://github.com/Bananafuzzbuddy/prism-ps3) (GPLv3): conversa com o menu do PS3 a partir de um módulo.
- [NewBrew](https://github.com/grouland/NewBrew), baseado no PortNX: formato das lojas, visual de vidro e organização dos ajustes.
- [psEmuShell](https://github.com/felipeAguiarCode/psEmuShell): a referência principal do visual e da organização das telas, e a origem dos ícones.
- [PSL1GHT](https://github.com/ps3dev/PSL1GHT), [tiny3D](https://github.com/wargio/tiny3D), [cURL](https://curl.se),
  [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) e [stb](https://github.com/nothings/stb).
- [Apollo Save Tool](https://github.com/bucanero/apollo-ps3): receita do ambiente de compilação e formato dos troféus.
- Homebrews que vão no pacote, sem mudança, cada um com a sua licença: [Apollo Save Tool](https://github.com/bucanero/apollo-ps3) (GPLv3),
  [Artemis PS3](https://github.com/bucanero/ArtemisPS3) (MIT), [PKGi PS3](https://github.com/bucanero/pkgi-ps3) (GPLv2),
  [IRISMAN](https://github.com/aldostools/IRISMAN) (GPLv3) e [prepISO](https://github.com/aldostools/webMAN-MOD) (GPLv3).
- Fonte [Source Sans 3](https://github.com/adobe-fonts/source-sans), licença OFL.

Sem relação com a Sony. Use com jogos que são seus.
