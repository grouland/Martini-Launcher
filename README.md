# Martini Launcher

**O launcher do seu PS3 com HEN: abre os jogos, conta as horas, mostra os troféus e baixa e instala novos.**

![Tela principal](docs/imagens/tela-principal.png)

*Captura do emulador, com jogos fictícios.*

## O que dá para fazer

| O que você faz | O que você recebe |
|---|---|
| Abre o Martini | Uma fileira com os jogos que você usou há pouco, com horas, troféus e ações à mão |
| Abre a Biblioteca | Tudo o que está no console, em abas por aparelho, homebrews e favoritos. Você cria as suas abas, move jogos entre elas e junta jogos em coleções |
| Ativa o HEN | O webMAN MOD termina de ligar e abre o Martini, se você quiser |
| Fecha um jogo aberto pelo Martini | O console volta para o Martini |
| Abre os detalhes de um título | Capa, banner, estúdio, ano, gênero, horas jogadas e troféus |
| Abre os Troféus | Todos os jogos com troféus, a porcentagem de cada um e o que falta |
| Abre Jogos ou Portados | Os jogos de todas as lojas juntos, um cartão por jogo, com versões, complementos e atualizações na página dele: os melhor e os pior avaliados, os mais baixados, as novidades, gêneros, ordem, filtros e busca |
| Escolhe um item na Loja | O arquivo é baixado e conferido, e o próprio PS3 o instala: o Martini fecha, espera e volta. O jogo aparece nele e no menu do PS3 |
| Abre um PKG do pendrive | Ele é instalado em Ajustes → Pacotes |
| Quer ajustar o console | Rede, vídeo, som, idioma, energia, controle dos pais, ventoinha e opções do HEN, sem sair do Martini |
| Quer desligar | O botão ao lado de Ajustes tem Desligar, Reiniciar e Suspender, que corta a imagem na TV e deixa os downloads seguirem; qualquer botão do controle volta. O PS3 não tem modo de repouso: suspenso, ele continua ligado |
| Abre a Loja sem internet | As listas e as capas já vêm no pacote. Os homebrews essenciais já vêm dentro do Martini e são instalados na hora, menos o ManaGunZ, que é baixado |
| Adiciona uma loja | Uma lista sua, por endereço de internet, por arquivo no console, ou várias de uma vez com um `lojas.json` no pendrive |
| Abre o Martini quando saiu versão nova | Um aviso, e a atualização em um botão, sem pendrive |
| Fecha no meio de um download | Ele continua de onde parou quando você voltar |

## Instalação

1. Ative o HEN no PS3.
2. Copie `MartiniLauncher.pkg` para a raiz de um pendrive em FAT32.
3. No PS3, abra **Package Manager → Install Package Files** e escolha o arquivo.
4. Abra o Martini Launcher na coluna **Jogo**.

O pendrive só é preciso na primeira vez. Depois, o Martini se atualiza sozinho pela internet.

Quem já usa o Martini recebe as versões de teste pelo próprio launcher: em **Ajustes → Atualização**, ligue **Versões beta** e escolha
**Procurar atualização**. A atualização mantém os ajustes, as lojas cadastradas, os favoritos e os downloads atuais, e acrescenta as novas lojas.

## Abrir o Martini com o HEN

Quem abre é o [webMAN MOD](https://github.com/aldostools/webMAN-MOD), depois que ele termina de ligar. O Martini pergunta uma vez ao ser instalado
e a cada atualização; para mudar quando quiser, vá em **Ajustes → HEN → Abrir o Martini com o HEN**.

- **Já tem o webMAN MOD completo:** escolha "Abrir sozinho". O Martini acrescenta os comandos dele no fim do `/dev_hdd0/autoexec.bat`, o arquivo que o
  webMAN MOD executa ao ligar, e não mexe nas suas linhas. Ao desligar a opção, só os do Martini saem.
- **Não tem:** o instalador oficial vem no pacote. Escolha "Instalar o webMAN MOD" e, quando ele estiver pronto, "Instalar e reiniciar". Não aperte
  nada até o console reiniciar: com X ou O apertado, entra a edição Lite. Depois, ative o HEN.
  Ele grava a pasta do webMAN no menu do PS3, na memória do sistema.
- **Tem a edição Lite:** ela não executa esses comandos. O Martini oferece a troca pela completa.

**Para ficar no menu do PS3,** segure **R1** quando aparecer "Abrindo o Martini". Se o console parar durante a abertura, o webMAN MOD não tenta de novo
na próxima vez: abra o Martini pela coluna Jogo, e ele desliga a opção e avisa.

## Se o console travar ao ativar o HEN

Até a 1.2.2-beta.3, o Martini podia entrar na lista de início do HEN, e junto com o webMAN MOD isso travava o desbloqueio. Esse jeito foi retirado.
Se o seu trava depois da mensagem "Welcome to PS3HEN":

1. No computador, crie um arquivo vazio chamado `boot_plugins.txt` na raiz de um pendrive FAT32.
2. Desligue o console no botão, ligue de novo e ponha o pendrive em uma das portas USB da frente. Deixe só ele.
3. Espere o pendrive aparecer no menu e ative o HEN. Ele usa a lista do pendrive no lugar da do disco, e não carrega nenhum módulo,
   nem o webMAN MOD. Nada é apagado.
4. Instale a versão nova e abra o Martini uma vez: ele tira a própria linha do `/dev_hdd0/boot_plugins.txt` e mantém as dos outros programas.
5. Tire o pendrive e reinicie. Os outros módulos voltam.

Segurar **R2** ao ativar o HEN também pula os módulos, mas ele lê o controle uma vez só, logo no começo. Segure antes de escolher Enable HEN.
Se "Welcome to PS3HEN" aparecer, o R2 não foi lido.

Sem pendrive, apague o Martini pela coluna Jogo do menu do PS3, com triângulo, antes de ativar o HEN: ele pula módulo que não existe mais.
Isso apaga também os ajustes, as horas de jogo e os favoritos do Martini.

## Se um jogo não aparece ou não abre

- **Está no Martini, mas não no menu do PS3:** foi instalado por uma versão antiga, que não avisava o console. Em **Ajustes → Jogos → Fora do menu
  do PS3**, escolha refazer a lista. O console reinicia e pode levar vários minutos; jogos e saves ficam, mas listas de músicas e fotos
  podem se perder. Ative o HEN de novo depois.
- **"Falta a licença deste jogo":** jogo pago da PlayStation Store só abre com a licença da conta que o comprou. O Martini não a fornece.
- **"Pronto para instalar" em Downloads:** falta a instalação. Aperte X no item.

## Ajustes do console

![Ajustes](docs/imagens/ajustes.png)

| Seção | O que tem |
|---|---|
| Tela | Resolução do Martini e quadros por segundo |
| Música e sons | Quatro músicas de fundo e três conjuntos de sons de navegação, ou desligados |
| Jogos | Abrir direto ou só montar, voltar ao Martini ao sair de um jogo, módulo |
| Pacotes | PKG e temas no console ou no pendrive, pelo instalador do PS3 ou pelo Martini. Só o do PS3 põe o jogo no menu do console |
| Rede | Cabo ou sem fio, procurar redes, senha, IP, DNS, proxy, UPnP e servidores de mídia |
| Vídeo e Som | Resolução, cores, descanso de tela e saída de som |
| Filmes e Música | Idiomas, ampliação e som de BD e DVD, cópia de CDs e reprodução |
| Sistema, Data e hora, Controles | Idioma, nome, avisos, fuso, formatos, vibração e bateria |
| Energia | Desligar sozinho, refazer o banco de dados, reiniciar e desligar |
| Controle dos pais | Níveis de jogos e filmes, navegador e senha. Pede a senha do PS3 |
| Desempenho | Temperaturas, ventoinha automática, por temperatura ou fixa, e velocidade do chip gráfico |
| HEN | Abrir o Martini com o HEN, e as opções do próprio HEN |
| Firmware | Versão instalada, a mais nova da Sony e a do pendrive, e o atualizador do PS3. **Só atualize se já houver HEN para a versão nova** |

**Ventoinha:** a partir de 78 °C ela acelera, qualquer que seja a escolha. **Velocidade do chip gráfico:** só em console com acesso à LV1,
o que o HEN não oferece; nos outros a opção aparece como indisponível. O que só a tela
do PS3 faz, como Bluetooth, usuários, backup e acertar o relógio à mão, abre por "Mais opções no PS3". As seções do console precisam do módulo do Martini ligado.

## Horas e troféus

![Detalhes de um jogo](docs/imagens/detalhes.png)

- **Horas:** contam a partir da instalação do Martini, para jogos abertos por ele ou pelo menu do PS3. Abra-o
  uma vez a cada vez que ligar o console: é aí que a contagem começa. Sessões com menos de 10 segundos não entram.
- **Troféus:** vêm do que o PS3 já gravou no console, do usuário que está ligado. O Martini só lê: não
  desbloqueia nem apaga troféus.
- **Porcentagem de conclusão:** é a dos troféus, com os pesos do PS3: bronze 15, prata 30 e ouro 90; a platina não
  conta. Jogos sem troféus, como os de PS1, mostram só as horas.

## Capas e informações

Para os jogos do console, o Martini mostra na hora o ícone do próprio jogo e troca pela capa da caixa quando ela chega,
da [GameTDB](https://www.gametdb.com), pelo código do jogo. Para os da loja, usa a imagem que a loja mandou, a capa da
GameTDB, a da loja oficial ou a que está dentro do pacote, lendo só o pedaço necessário. O que é baixado fica guardado. Sem nenhuma delas,
desenha uma capa com o nome. O banner é o do jogo; sem ele, a capa ampliada e desfocada.

## Atualizar

Em **Ajustes → Atualização**:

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

Jogos e aplicativos instalados aparecem sozinhos, inclusive os de PS1, PS2 e PSP da PlayStation Store. ISO e pasta exigem o HEN ativo.
Imagens de PS2 e de PSP não abrem no HEN: só em console com CFW.

## Controles

| Botão | O que faz |
|---|---|
| L2 e R2 | Trocam de tela |
| Para cima, no alto da tela | Leva à barra de ícones: escolha com esquerda e direita e entre com X |
| Para baixo, no Início | Leva aos botões do jogo: abrir, favoritar, detalhes e opções |
| L1 e R1 | Trocam o filtro ou o gênero; na Loja, pulam 5 itens |
| X e círculo | Confirmam e voltam |
| Triângulo | Opções do jogo, como desinstalar; filtra em Jogos e Portados; categoria na Loja |
| Quadrado | Favorita; ordena em Jogos e Portados; na Loja, atualiza; em Downloads, limpa os terminados |
| SELECT | Detalhes do jogo no Início; busca na Biblioteca, em Jogos, em Portados e na Loja |
| START | Ajustes |

![Menu de um jogo](docs/imagens/menu.png)

No teclado: quadrado apaga, triângulo dá espaço, L1 e R1 movem o cursor, L2 é maiúscula, L3 abre os
símbolos e R2 conclui. Segure X em uma vogal, no C ou no N para ver os acentos.

![Teclado](docs/imagens/teclado.png)

## Jogos e Portados

![Portados](docs/imagens/jogos.png)

**Jogos** tem os feitos para o PS3 e os livres; **Portados**, os de outros aparelhos trazidos para ele. As duas juntam todas as suas lojas ligadas.
Para deixar uma de fora, desligue "Mostrar em Jogos e Portados" em Ajustes → Lojas.

**Cada jogo aparece uma vez.** Na página dele, L1 e R1 passam pela visão geral, com texto e imagens, pelas versões, pelos complementos e pelas
atualizações oficiais da Sony. Num jogo já instalado, o mesmo está em triângulo → Atualizações e complementos.

**A etiqueta sob cada jogo, nestas telas e na Biblioteca,** é a nota do Metacritic (0 a 100; verde a partir de 75, amarela a partir de 50, vermelha abaixo disso).
É ela que ordena "Melhor avaliados". Num portado, a nota é a do jogo original. Um traço quer dizer sem nota: é o caso da maioria dos jogos caseiros.

**Os portados trazem só o motor.** Os arquivos do jogo são os da sua cópia e não vêm junto; na página de vários deles está escrito o que copiar e para onde.

## Lojas que já vêm

- **Homebrews essenciais:** sete programas, seis deles dentro do próprio Martini.
- **Jogos e emuladores livres:** 32 itens de código aberto, baixados do GitHub dos autores: jogos de PS3, PS1 e PS2, emuladores e
  utilitários. Nenhum traz BIOS nem jogo comercial. É também um exemplo para copiar: [`jogos-livres.json`](pkg/USRDIR/jogos-livres.json).

- **Ports de jogos:** 22 pacotes, do GitHub dos autores, com o que falta copiar escrito em português.
- **Homebrew Catalog** e **Crossflow:** perto de 200 itens cada um, atualizados pela internet pelos autores dessas listas. O Martini não escolhe nem confere o que entra nelas.
- **Listas de teste da beta.2:** NoPayStation (jogos, DLCs, demos, temas e avatares de PS3) e PS3-Pro (instaladores de lojas, jogos homebrew,
  ports, emuladores, aplicativos e outras seções). As cópias das listas já vêm no pacote para consulta sem internet; os arquivos são baixados quando você os escolhe.
- **FenixStore:** somente o instalador da loja. O catálogo de jogos usa um formato ainda sem suporte no Martini.
- **Lumos e Eclipse:** aparecem como pendentes, com o motivo ao abrir. A Lumos exige uma credencial privada indisponível; não há catálogo público verificável da Eclipse.

Pacotes que podem trocar arquivos do sistema do PS3 pedem confirmação antes. Para tirar uma loja, vá em Ajustes → Lojas.

## Incluir as suas lojas

Use lojas e arquivos que você tem o direito de usar: o Martini não confere isso por você. Há três jeitos:

1. **Pelo controle:** Loja → Adicionar loja → Digitar o endereço.
2. **Por um arquivo no pendrive:** grave um `lojas.json` na raiz dele e escolha Loja → Adicionar loja → Ler o lojas.json de um pendrive. Serve também `/dev_hdd0/lojas.json`, enviado por FTP.
3. **Antes de compilar:** acrescente a loja em [`pkg/USRDIR/lojas.json`](pkg/USRDIR/lojas.json), o arquivo que diz quais já vêm no Martini.

```json
{
  "lojas": [
    { "nome": "Minha loja", "endereco": "https://exemplo.com/lista.json", "jogos": true },
    { "nome": "Lista do pendrive", "endereco": "minha-lista.json", "ativa": false }
  ]
}
```

| Campo | O que é |
|---|---|
| `endereco` | Obrigatório. Um endereço de internet, um caminho do console, ou o nome de uma lista que está ao lado do `lojas.json`; ela é copiada para o console |
| `nome` | Como a loja aparece. Sem ele, vale o servidor ou o nome do arquivo |
| `jogos` | `false` deixa a loja fora de Jogos e Portados. Sem o campo, ela entra |
| `ativa` | `false` inclui a loja desligada |

Loja que já está na lista não entra de novo. Um exemplo pronto, com uma lista de cada formato, está em [`docs/exemplo-de-lojas`](docs/exemplo-de-lojas): copie os arquivos para a raiz do pendrive.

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
      "system": "PS1, PS2, PSP ou PS3, só para imagens de disco",
      "sha256": "soma do arquivo, opcional"
    }
  ],
  "directories": [{ "name": "Outra lista", "url": "https://exemplo.com/outra.json" }]
}
```

Só `url` é obrigatório. Sem `icon` e `banner`, as imagens saem de dentro do pacote, se o servidor aceitar
download em partes; com `title_id` de um jogo comercial, a capa e os dados vêm da GameTDB. Também servem listas CSV e TSV do PKGi, TSV do NoPayStation identificado pelo cabeçalho e um texto com um endereço por linha.
As colunas RAP e de download de RAP não são importadas e são removidas antes de guardar o cache de uma lista NoPayStation.
Títulos que exigem licença dependem da licença já disponível no console.
Um `.pkg` é instalado pelo PS3, um `.iso` vai para `PS3ISO` e o resto vai para `/dev_hdd0/packages`. De um `.zip`, o Martini tira o `.pkg` e o instala; se houver vários, guarda todos para você escolher em Ajustes → Pacotes. Com `"system": "PS1"`, um `.bin`, `.iso` ou
`.zip` com a imagem vai para `PSXISO`, e a folha `.cue` é criada se faltar.

## Compilar

Precisa do Docker aberto e do Windows com PowerShell.

| Comando | O que faz |
|---|---|
| `scripts\compilar.ps1` | Roda os testes e gera `dist\MartiniLauncher.pkg` |

## Licença e créditos

GPLv3, em [`LICENSE`](LICENSE). O Martini reaproveita ou segue o trabalho de:

- [GameTDB](https://www.gametdb.com): nomes, estúdios, anos, gêneros e capas dos jogos de PS3.
- [Metacritic](https://www.metacritic.com): notas da crítica, como citadas nos artigos da [Wikipédia](https://en.wikipedia.org) em inglês (CC BY-SA 4.0). Consoles de cada jogo do [Wikidata](https://www.wikidata.org).
- [psx-covers](https://github.com/xlenore/psx-covers): capas dos jogos de PS1.
- [webMAN MOD](https://github.com/aldostools/webMAN-MOD) (GPLv3): sequência de montagem de discos, disco vazio, ventoinha, energia e comandos do menu do PS3.
- [Prism](https://github.com/Bananafuzzbuddy/prism-ps3) (GPLv3): conversa com o menu do PS3 a partir de um módulo, e abertura de jogos.
- [PS3HEN](https://github.com/PS3-Pro/PS3HEN): como os módulos de início são carregados, e as opções dele.
- [NewBrew](https://github.com/grouland/NewBrew), baseado no PortNX: formato das lojas, visual de vidro e organização dos ajustes.
- [psEmuShell](https://github.com/felipeAguiarCode/psEmuShell): a referência principal do visual e da organização das telas, e a origem dos ícones.
- [PSL1GHT](https://github.com/ps3dev/PSL1GHT), [tiny3D](https://github.com/wargio/tiny3D), [cURL](https://curl.se),
  [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) e [stb](https://github.com/nothings/stb).
- [Apollo Save Tool](https://github.com/bucanero/apollo-ps3): receita do ambiente de compilação e formato dos troféus.
- [PS3 Homebrew Catalog](https://github.com/HunterBowTen/ps3-homebrew-catalog) e [Crossflow](https://github.com/bvilleretro/database-ps3): as listas de homebrews, e os autores de cada programa delas.
- Homebrews que vão no pacote, sem mudança, cada um com a sua licença: [Apollo Save Tool](https://github.com/bucanero/apollo-ps3) (GPLv3),
  [Artemis PS3](https://github.com/bucanero/ArtemisPS3) (MIT), [PKGi PS3](https://github.com/bucanero/pkgi-ps3) (GPLv2),
  [IRISMAN](https://github.com/aldostools/IRISMAN) (GPLv3), [prepISO](https://github.com/aldostools/webMAN-MOD) (GPLv3)
  e o instalador do [webMAN MOD](https://github.com/aldostools/webMAN-MOD) 1.47.50 (GPLv3).
- Músicas de fundo: Sonata ao Luar, de Beethoven; Passacaglia, sobre o tema de Bach; La Folia, tradicional; e Cortina, original. As obras antigas estão em domínio público, e tudo é tocado por síntese feita
  para o Martini, como os sons de navegação.
- Fonte [Source Sans 3](https://github.com/adobe-fonts/source-sans), licença OFL.

Sem relação com a Sony. Use com jogos que são seus.
