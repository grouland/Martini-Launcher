/* Módulo residente do Martini: fica no menu do PS3 (VSH), abre o Martini quando o HEN liga e quando
 * um jogo termina, e mede o tempo de cada jogo. O HEN o carrega pelo /dev_hdd0/boot_plugins.txt.
 *
 * Conversa com o launcher só por arquivos, na pasta DADOS (o outro lado está em src/ps3/console.cpp):
 *   padrao.txt     "1": abrir o Martini sozinho quando o HEN liga
 *   voltar.txt     "0": não voltar ao Martini quando um jogo termina
 *   aberto.txt     o launcher pediu este título: uma letra e o caminho (identifica o jogo na biblioteca).
 *                  "!" já começou; "d" disco e "t" título do HD, que o console abre depois de passar pelo menu
 *   pedido.txt     para fazer no menu do PS3, assim que o launcher fechar (ver atender)
 *   desempenho.txt ventoinha: modo (0 do PS3, 1 temperatura, 2 fixa), temperatura e velocidade
 *   opcoes.txt     opções do PS3 para ler ou gravar (ver atenderOpcoes); a resposta sai em valores.txt
 *   repouso.txt    existe enquanto o Martini está suspenso: o módulo corta o HDMI; ao sumir, religa
 *   medidas.txt    resposta à chamada: °C da CPU e do RSX, modo e % da ventoinha, MHz do RSX e da memória
 *   montado.txt    disco de PS1 montado, que a pessoa abre pelo menu do PS3: caminho
 *   sessoes.txt    uma linha por sessão terminada: jogo, início e segundos, separados por tabulação
 *   atual.txt      a sessão em curso, regravada a cada minuto: vale se faltar luz
 *   partida.txt    o módulo começou com o HEN e ainda não provou que está estável; se sobrar da vez anterior, ele
 *                  travou ali, e desta vez não faz nada sozinho
 *   travou.txt     a partida.txt sobrou: o launcher lê isto e oferece tirar o Martini do início do console
 *   emulador.txt   só no emulador de testes (ferramentas/menu-ps3.ps1): ver encerrarTarefa
 *   tentativas.txt aberturas sem o launcher confirmar; com duas, para de tentar
 *   voltando.txt   um jogo acabou e o Martini está sendo aberto; some quando ele confirma, ou se o módulo desiste
 *   volta-travou.txt o voltando.txt sobrou de antes de desligar: a volta travou o console, e fica desligada até a
 *                  pessoa ligar de novo em Ajustes
 *   chamada.txt    o launcher pergunta se há alguém aqui; a resposta é regravar o estado.txt
 *   estado.txt     versão deste módulo
 *   usuario.txt    número do usuário ligado
 *   modulo.log     o que este módulo fez desde que o console ligou
 *
 * Os comandos do menu, a ventoinha, o relógio do RSX, o desligamento e o instalador do PS3 vêm do webMAN MOD; a
 * leitura do título em curso, do Prism (ambos GPLv3).
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <io/pad.h>
#include <ppu-asm.h>
#include <ppu-lv2.h>
#include <sys/file.h>
#include <sys/moduleexport.h>
#include <sys/systime.h>
#include <vsh/plugin.h>
#include <vsh/vsh.h>

#ifndef VERSAO
#define VERSAO "0"
#endif
#define JOGO  "/dev_hdd0/game/MARTINI00"
#define DADOS JOGO "/USRDIR/residente/"
#define MENU  "/dev_flash/vsh/resource/explore/xmb/category_game.xml"
#define COPIA DADOS "menu.xml"

SYS_MODULE_INFO(martini_residente, 0, 1, 0);
SYS_MODULE_START(iniciar);
SYS_MODULE_STOP(parar);

static vsh_plugin_thread g_tarefa;

/* --- Funções do menu: a tabela guarda descritores da Sony {código, toc}, que o C daqui não chama. ---
 * Mesmo desvio do calldesc.h do Prism. */
extern u64 chamar4(u32 descritor, u64 a, u64 b, u64 c, u64 d);
#define chamar(f, a, b, c) chamar4(f, a, b, c, 0)
__asm__(
	"\t.section \".text.chamar4\",\"ax\",@progbits\n\t.align 2\n\t.globl .chamar4\n.chamar4:\n"
	"\tmflr 0\n\tstd 0, 16(1)\n\tstdu 1, -128(1)\n\tstd 2, 40(1)\n"
	"\tmr 12, 3\n\tmr 3, 4\n\tmr 4, 5\n\tmr 5, 6\n\tmr 6, 7\n"
	"\tlwz 0, 0(12)\n\tlwz 2, 4(12)\n\tmtctr 0\n\tbctrl\n"
	"\tld 2, 40(1)\n\taddi 1, 1, 128\n\tld 0, 16(1)\n\tmtlr 0\n\tblr\n\t.previous\n"
	"\t.section \".opd\",\"aw\",@progbits\n\t.align 3\n\t.globl chamar4\nchamar4:\n"
	"\t.quad .chamar4, .TOC.@tocbase, 0\n\t.previous\n");

extern u32 xsetting_usuarios(void);
extern u32 xsetting_rede(void);

static u32 funcao(const char *plugin, u32 vaga)
{
	const u32 v = paf_view_find(plugin), t = v ? paf_plugin_get_interface(v, 1) : 0;
	return t ? ((u32 *)(u64)t)[vaga] : 0;
}
static u32 usuario(void)
{
	const u32 t = xsetting_usuarios(), f = t ? ((u32 *)(u64)t)[12] : 0;
	const s32 u = f ? (s32)chamar(f, t, 0, 0) : 0;
	return u > 0 ? u : 0;  /* -1: ninguém ligado ainda */
}
static int menu(const char *comando)
{
	u32 f;
	if (vshmain_get_running_mode() != VSH_RUNNING_XMB) return 0;
	f = funcao("explore_plugin", 6);
	if (!f || vshmain_get_running_mode() != VSH_RUNNING_XMB) return 0;
	chamar(f, (u64)comando, 0, 0);
	return 1;  /* comando enviado; não presume o significado do retorno nativo */
}

/* --- Arquivos --- */
static int existe(const char *c) { sysFSStat s; return sysLv2FsStat(c, &s) == 0; }
static int ler(const char *c, char *d, int max)
{
	s32 fd;
	u64 n = 0;
	d[0] = 0;
	if (sysLv2FsOpen(c, SYS_O_RDONLY, &fd, 0, 0, 0) != 0) return 0;
	if (sysLv2FsRead(fd, d, max - 1, &n) != 0) n = 0;
	sysLv2FsClose(fd);
	d[n] = 0;
	return (int)n;
}
static int gravar(const char *c, const char *d, int n, int juntar)
{
	s32 fd;
	u64 g = 0;
	if (sysLv2FsOpen(c, SYS_O_WRONLY | SYS_O_CREAT | (juntar ? SYS_O_APPEND : SYS_O_TRUNC), &fd, 0666, 0, 0) != 0) return 0;
	sysLv2FsWrite(fd, d, n, &g);
	sysLv2FsClose(fd);
	sysLv2FsChmod(c, 0666);
	return (int)g == n;
}
static void texto(const char *c, const char *t) { gravar(c, t, strlen(t), 0); }
static void apagar(const char *c) { sysLv2FsUnlink(c); }

/* --- Tempo --- */
static u64 ms(void) { return (u64)sysGetSystemTime() / 1000; }

static void registrar(const char *formato, ...)
{
	static char l[400];
	static int linhas;
	va_list a;
	int n = snprintf(l, sizeof l, "%u ", (u32)ms());
	if (++linhas > 400) return;
	va_start(a, formato);
	n += vsnprintf(l + n, sizeof l - n - 1, formato, a);
	va_end(a);
	if (n > (int)sizeof l - 2) n = sizeof l - 2;
	l[n++] = '\n';
	if (gravar(DADOS "modulo.log", l, n, linhas > 1)) {
		s32 fd;
		if (sysLv2FsOpen(DADOS "modulo.log", SYS_O_WRONLY, &fd, 0, 0, 0) == 0) { sysLv2FsFsync(fd); sysLv2FsClose(fd); }
	}
}
static u32 agora(void) { u64 s = 0, n = 0; sysGetCurrentTime(&s, &n); return (u32)s; }

/* R2 ou círculo: a pessoa quer ficar no menu do PS3. O console entrega cada leitura do controle uma vez só, e o
 * próprio menu disputa com este módulo. Por isso ele olha em laço, mas só com o menu pronto e prestes a abrir: antes
 * disso roubaria os botões de quem escolhe o usuário (o menu deixa de ver que o botão PS foi solto). */
static int g_vigiar, g_recusou;
static void olharControle(void)
{
	static padData d;
	int p;
	for (p = 0; p < 7; ++p) {
		d.len = 0;
		if (ioPadGetData(p, &d) == 0 && d.len >= 8 && (d.button[3] & 0x22)) g_recusou = 1;
	}
}
static int esperar(u32 t)
{
	while (t && !vshPluginShouldStop(&g_tarefa)) {
		const u32 max = g_vigiar ? 10 : 100, k = t > max ? max : t;
		if (g_vigiar) olharControle();
		sysUsleep(k * 1000);
		t -= k;
	}
	return !vshPluginShouldStop(&g_tarefa);
}

/* --- Abrir o Martini --- */
/* Modo XMB pode aparecer antes de o jogo terminar de devolver seus recursos ao menu. */
static const char *menuOcupado(void)
{
	if (vshmain_get_running_mode() != VSH_RUNNING_XMB) return "outro programa em curso";
	if (paf_view_find("game_plugin")) return "game_plugin ainda presente";
	if (paf_view_find("game_ext_plugin")) return "game_ext_plugin ainda presente";
	if (paf_view_find("webbrowser_plugin") || paf_view_find("webrender_plugin")) return "navegador ainda presente";
	if (!funcao("explore_plugin", 6)) return "explore_plugin sem interface";
	if (!usuario()) return "nenhum usuário ligado";
	if (vshmain_get_running_mode() != VSH_RUNNING_XMB) return "modo mudou durante a consulta";
	return 0;
}
static int menuDeAbertura(const char *comando)
{
	const char *motivo = menuOcupado();
	if (vshPluginShouldStop(&g_tarefa) || g_recusou || motivo) {
		registrar("abertura: comando cancelado (%s): %s", comando, motivo ? motivo : g_recusou ? "a pessoa cancelou" : "módulo parando");
		return 0;
	}
	registrar("abertura: antes de %s", comando);
	if (!menu(comando)) { registrar("abertura: não enviado: %s", comando); return 0; }
	registrar("abertura: enviado: %s", comando);
	return 1;
}

static s32 mapear(const char *de, const char *para)
{
	u32 a[1], b[1];
	a[0] = (u32)(u64)de; b[0] = (u32)(u64)para;
	lv2syscall4(8, 0x7964, (u64)a, (u64)b, 1);
	return_to_user_prog(s32);
}

static int g_mapeou;  /* 1: /app_home; 2: o XML do menu */

/* O jeito conhecido usa o ícone /app_home, que só existe no menu modificado. No menu original, uma cópia
 * dele ganha um item que aponta para o Martini, e o console passa a ler a cópia. Nada é gravado na flash. */
static const char *preparar(void)
{
	static const char marca[] = "<Items>", item[] =
		"\n\t\t\t<Query class=\"type:x-xmb/folder-pixmap\" key=\"seg_martini\" "
		"src=\"xcb://localhost/query?limit=1&table=MMS_MEDIA_TYPE_HDD&cond=Ae+Game:Game.titleId MARTINI00\"/>";
	const char *r = 0;
	sysFSStat s;
	char *d, *p;
	int n;
	if (menuOcupado()) return 0;
	if (sysLv2FsStat(MENU, &s) != 0 || s.st_size > 512 * 1024) return 0;
	d = malloc((u32)s.st_size + sizeof item + 1);
	if (!d) return 0;
	n = ler(MENU, d, (int)s.st_size + 1);
	if (strstr(d, "key=\"seg_martini\"")) r = "focus_segment_index seg_martini";
	else if (strstr(d, "key=\"seg_gamedebug\"")) {
		if (mapear("/app_home/PS3_GAME", JOGO) == 0 && (g_mapeou |= 1) && existe("/app_home/PS3_GAME/USRDIR/EBOOT.BIN")) r = "focus_segment_index seg_gamedebug";
	} else if (n && (p = strstr(d, marca)) != 0) {
		p += sizeof marca - 1;
		memmove(p + sizeof item - 1, p, n - (p - d) + 1);
		memcpy(p, item, sizeof item - 1);
		if (gravar(COPIA, d, n + sizeof item - 1, 0) && mapear(MENU, COPIA) == 0) {
			g_mapeou |= 2;
			if (menuDeAbertura("reload_category_items game") && esperar(1500) && !menuOcupado()) r = "focus_segment_index seg_martini";
		}
	}
	free(d);
	return r;
}
/* Só o que este módulo mapeou: outro programa pode ter os seus. */
static void desfazer(void)
{
	if (g_mapeou & 1) mapear("/app_home/PS3_GAME", 0);
	if (g_mapeou & 2) mapear(MENU, 0);
	g_mapeou = 0;
}

static int g_mandou;  /* a última abertura chegou a mandar o console abrir o Martini */
static int tentativas(void) { char t[4]; return ler(DADOS "tentativas.txt", t, sizeof t) ? t[0] - '0' : 0; }

static void abrir(void)
{
	const char *foco;
	int i;
	char t[4];
	const char *motivo = menuOcupado();
	if (motivo) { registrar("abertura: cancelada antes de preparar: %s", motivo); return; }
	if (!existe(JOGO "/USRDIR/EBOOT.BIN")) return;
	i = tentativas();
	registrar("abrir o Martini, tentativa %d", i + 1);
	if (i >= 2) { vshNotify("O Martini não abriu nas últimas vezes. Abra pelo menu para tentar de novo."); return; }
	t[0] = '1' + i; t[1] = 0;
	texto(DADOS "tentativas.txt", t);
	registrar("abertura: preparando item do menu");
	foco = preparar();
	registrar("item do menu: %s", foco ? foco : "nenhum");
	if (!foco) { registrar("abertura: nenhum item; ficando no menu"); desfazer(); return; }
	g_vigiar = 1;
	if (!menuDeAbertura("close_all_list") || !esperar(200) || !menuDeAbertura("focus_category game") || !esperar(200) ||
		!menuDeAbertura(foco) || !esperar(300)) goto cancelada;
	if (g_recusou) goto cancelada;
	g_vigiar = 0;
	/* Uma execução por tentativa: a primeira pode estar em transição sem ter mudado o modo ainda. */
	g_mandou = 1;
	if (!menuDeAbertura("exec_push")) { g_mandou = 0; goto cancelada; }
	for (i = 0; i < 100; ++i) {
		if (!esperar(100)) { registrar("abertura: módulo parou esperando confirmação"); return; }
		if (!existe(DADOS "tentativas.txt")) { registrar("abertura: Martini confirmou os primeiros quadros"); return; }
		if (vshmain_get_running_mode() != VSH_RUNNING_XMB) { registrar("abertura: transição de programa; aguardando confirmação do launcher"); return; }
	}
	registrar("abertura: sem confirmação em 10 s; não vai repetir exec_push");
	desfazer();
	return;
cancelada:
	g_vigiar = 0;
	if (g_recusou) apagar(DADOS "tentativas.txt");
	registrar("abertura: sequência cancelada; ficando no menu");
	desfazer();
}

/* O HEN carrega a lista de início de dentro do navegador, ainda aberto e no meio do desbloqueio. Até ele fechar, este
 * módulo só espera: não chama o menu nem lê o controle. A primeira espera (SILENCIO) vem antes até de tocar no disco. */
#define SILENCIO 10000
static int esperarHen(void)
{
	u32 calmo = 0;
	while (calmo < 5000) {
		if (!esperar(500)) return 0;
		if (vshmain_get_running_mode() != VSH_RUNNING_XMB) return 1;  /* a pessoa já abriu um programa: o HEN acabou */
		calmo = paf_view_find("webbrowser_plugin") || paf_view_find("webrender_plugin") || !paf_view_find("explore_plugin") ? 0 : calmo + 500;
	}
	return 1;
}

/* Menu parado, com usuário ligado e sem o navegador do HEN, por |t| ms seguidos. 0: outra coisa abriu. */
static void cuidarDoCalor(void);
static int menuPronto(u32 t, int vigia)
{
	u32 calmo = 0;
	const u64 inicio = ms();
	const char *motivo = "prontidão ainda não confirmada";
	registrar("abertura: esperando menu estável por %u ms; prazo 30000 ms", t);
	while (calmo < t) {
		if (ms() - inicio >= 30000) { g_vigiar = 0; registrar("abertura: prazo do menu esgotado: %s", motivo); return 0; }
		if (!esperar(200) || g_recusou || vshmain_get_running_mode() != VSH_RUNNING_XMB) {
			g_vigiar = 0;
			registrar("abertura: espera cancelada: %s", g_recusou ? "a pessoa cancelou" : vshPluginShouldStop(&g_tarefa) ? "módulo parando" : "outro programa abriu");
			return 0;
		}
		motivo = menuOcupado();
		calmo = motivo ? 0 : calmo + 200;
		if (!motivo) motivo = "menu ainda sem estabilidade contínua";
		g_vigiar = vigia && calmo;
		cuidarDoCalor();
	}
	registrar("abertura: menu estável; espera %u ms", (u32)(ms() - inicio));
	return 1;
}
static int padrao(void) { char t[4]; return ler(DADOS "padrao.txt", t, sizeof t) && t[0] == '1'; }
static int volta(void) { char t[4]; return !existe(DADOS "volta-travou.txt") && (!ler(DADOS "voltar.txt", t, sizeof t) || t[0] != '0'); }

/* Abre o Martini, a não ser que a pessoa recuse no caminho. */
static void abrirSozinho(u32 calma, int avisar)
{
	g_recusou = 0;
	if (menuPronto(calma, 0)) {
		if (avisar) vshNotify("Abrindo o Martini. Aperte R2 para ficar no menu do PS3.");
		if (!avisar || menuPronto(2500, 1)) abrir();
	}
	g_vigiar = 0;
	if (g_recusou) { desfazer(); vshNotify("Certo, ficando no menu do PS3."); }
}

/* Logo depois de um jogo. O modo já diz que o menu está no ar enquanto ele ainda se refaz, com a tela preta: mandar abrir
 * outro programa nessa hora é o que se suspeita que trava. Se travar mesmo assim, a marca que sobra impede a repetição. */
#define CALMA_DEPOIS_DE_JOGO 5000
static void voltarDoJogo(void)
{
	char t[12];
	snprintf(t, sizeof t, "%u", agora() - (u32)(ms() / 1000));  /* quando o console ligou: diz se a marca é desta vez */
	texto(DADOS "voltando.txt", t);
	g_mandou = 0;
	abrirSozinho(CALMA_DEPOIS_DE_JOGO, 0);
	/* Desistiu, até porque a pessoa abriu outro programa antes, ou mandou e o menu segue vivo: não travou. */
	if (!g_mandou || vshmain_get_running_mode() == VSH_RUNNING_XMB) apagar(DADOS "voltando.txt");
}

/* --- Sessão em curso --- */
static struct { char jogo[600]; u32 inicio; int pedido; u64 ms, gravado; } g_s;  /* pedido: aberto pelo Martini */

static void anotar(const char *arquivo, int juntar)
{
	static char l[700];
	const u32 seg = (u32)((ms() - g_s.ms) / 1000);
	const int n = snprintf(l, sizeof l, "%s\t%u\t%u\n", g_s.jogo, g_s.inicio, seg);
	if (n > 0 && n < (int)sizeof l) gravar(arquivo, l, n, juntar);
}
static void comecar(const char *jogo, int pedido)
{
	registrar("em jogo: %s", jogo);
	snprintf(g_s.jogo, sizeof g_s.jogo, "%s", jogo);
	g_s.pedido = pedido;
	g_s.inicio = agora();
	g_s.ms = g_s.gravado = ms();
}
static void terminar(void)
{
	if (g_s.jogo[0] && ms() - g_s.ms >= 10000) anotar(DADOS "sessoes.txt", 1);
	g_s.jogo[0] = 0;
	apagar(DADOS "atual.txt");
}
/* Código do que está aberto, ou "" enquanto o console não disse. */
static const char *titulo(void)
{
	static u8 info[0x120];
	u32 v, t, f;
	memset(info, 0, sizeof info);
	if (vshmain_get_running_mode() != VSH_RUNNING_GAME) return "";
	v = paf_view_find("game_plugin");
	if (!v || vshmain_get_running_mode() != VSH_RUNNING_GAME) return "";
	t = paf_plugin_get_interface(v, 1);
	f = t ? ((u32 *)(u64)t)[8] : 0;
	if (!f || vshmain_get_running_mode() != VSH_RUNNING_GAME || paf_view_find("game_plugin") != v) return "";
	chamar(f, (u64)info, 0, 0);
	info[14] = 0;
	return strlen((char *)info + 4) == 9 ? (char *)info + 4 : "";
}

/* --- Título que o launcher pediu ao console. Ele fecha, o menu aparece por alguns segundos e só então o jogo abre:
 * voltar ao Martini nesse intervalo atropelaria o jogo. --- */
static struct { char jogo[600], tipo; int tocou; u64 menu, em; } g_p;

static void tocarDisco(void)
{
	registrar("o disco não abriu sozinho: abrindo pelo ícone");
	menu("close_all_list");
	esperar(300);
	menu("focus_category game");
	esperar(300);
	menu("focus_segment_index seg_device");
	esperar(500);
	menu("exec_push");
}
/* 1: o jogo abriu. -1: desistiu. 0: ainda esperando. */
static int esperarPedido(int modo)
{
	const u64 t = ms();
	const char *id;
	if (modo == VSH_RUNNING_XMB) {
		g_p.em = 0;
		if (!g_p.menu) { g_p.menu = t; registrar("no menu, esperando o console abrir %s", g_p.jogo); }
		if (g_p.tipo == 'd' && !g_p.tocou && t - g_p.menu > 12000) { g_p.tocou = 1; tocarDisco(); }
		if (t - g_p.menu < (g_p.tipo == 'd' ? 35000 : 25000)) return 0;
		registrar("o console não abriu %s", g_p.jogo);
		g_p.jogo[0] = 0;
		return -1;
	}
	if (!g_p.em) g_p.em = t;
	id = modo == VSH_RUNNING_GAME && g_p.tipo != '!' ? titulo() : "";
	/* Outro código na tela, ou alguns segundos em jogo depois de ter passado pelo menu. */
	if (g_p.tipo != '!' && modo == VSH_RUNNING_GAME && !(id[0] && strcmp(id, "MARTINI00")) && !(g_p.menu && t - g_p.em > 3000)) return 0;
	comecar(g_p.jogo, 1);
	g_p.jogo[0] = 0;
	return 1;
}

/* --- Ventoinha e temperatura --- */
static struct { int modo, alvo, fixa, atual, quente; u64 vez; } g_v;

static int temperatura(u32 qual)
{
	u32 v = 0;
	lv2syscall2(383, qual, (u64)&v);
	return (s32)p1 == 0 ? (int)(v >> 24) : 0;
}
static void ventoinha(int porcento)
{
	/* Modo 1: o console decide. Modo 2: velocidade de 0 a 255. */
	lv2syscall3(389, 0, porcento ? 2 : 1, porcento ? porcento * 255 / 100 : 0);
	if (!porcento || !g_v.atual) registrar("ventoinha em %d%%: %08x", porcento, (u32)p1);
	g_v.atual = porcento;
}
/* Lê |n| números separados por espaço. */
static void numeros(const char *t, int *v, int n)
{
	while (n--) {
		for (*v = 0; *t >= '0' && *t <= '9'; ++t) *v = *v * 10 + *t - '0';
		while (*t == ' ' || *t == '\t') ++t;
		++v;
	}
}
static int entre(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static void lerDesempenho(void)
{
	static char t[64];
	int v[3] = {0, 0, 0};
	ler(DADOS "desempenho.txt", t, sizeof t);
	numeros(t, v, 3);
	g_v.modo = v[0] <= 2 ? v[0] : 0;
	g_v.alvo = entre(v[1], 55, 75);
	g_v.fixa = entre(v[2], 35, 95);
	g_v.vez = 0;
}

/* --- Relógio do RSX: só onde a LV1 aceita leitura e escrita, o que o HEN quase nunca oferece. --- */
#define NUCLEO  0x28000004028ULL  /* byte 6: x 50 MHz */
#define MEMORIA 0x28000004010ULL  /* byte 6: x 25 MHz */
#define MEMORI2 0x28000004020ULL  /* byte 2: x 25 MHz */
static int g_saindo;     /* o módulo está sendo descarregado: as esperas curtas têm de acontecer mesmo assim */
static int g_lv1 = -1;  /* syscall de leitura; 0: não há */
static struct { int nucleo, memoria, mudou; } g_c;  /* como o console ligou */

static u64 lerLv1(u64 e)
{
	if (g_lv1 < 0) {
		lv2syscall1(8, 0x1337);
		if ((s32)p1 != 0x1337) g_lv1 = 11;
		else { lv2syscall1(8, 0x250); g_lv1 = p1 == 0xddccbbaa44332211ULL ? 8 : 0; }
	}
	if (!g_lv1) return 0;
	{ lv2syscall1(g_lv1, e); return p1 >> 32 == 0xFFFFFFFF ? 0 : p1; }
}
static int nucleo(void) { const int m = (int)(lerLv1(NUCLEO) >> 8 & 0xFF) * 50; return m >= 200 && m <= 1200 ? m : 0; }
static int memoria(void) { const int m = (int)(lerLv1(MEMORIA) >> 8 & 0xFF) * 25; return m >= 200 && m <= 1200 ? m : 0; }
/* Um degrau por vez, como o webMAN MOD faz com a memória: saltos travam o vídeo. */
static void mudarByte(u64 e, int desloca, int alvo)
{
	int volta = 0;
	while (volta++ < 40) {
		const u64 v = lerLv1(e);
		const int m = (int)(v >> desloca & 0xFF);
		if (!v || m == alvo) return;
		{ lv2syscall2(9, e, (v & ~(0xFFULL << desloca)) | (u64)(m < alvo ? m + 1 : m - 1) << desloca); }
		__asm__ volatile("eieio; sync");
		if (g_saindo) sysUsleep(125000); else if (!esperar(125)) return;
	}
}
static void relogio(int n, int m)
{
	const int an = nucleo(), am = memoria();
	if (!an || !am) { registrar("relógio: não disponível"); return; }
	if (!g_c.nucleo) { g_c.nucleo = an; g_c.memoria = am; }
	n = n ? entre(n, 400, 650) : g_c.nucleo;
	m = m ? entre(m, 500, 750) : g_c.memoria;
	registrar("relógio: %d/%d para %d/%d", an, am, n, m);
	mudarByte(NUCLEO, 8, n / 50);
	mudarByte(MEMORIA, 8, m / 25);
	mudarByte(MEMORI2, 40, m / 25);
	g_c.mudou = n > g_c.nucleo || m > g_c.memoria;
}

/* A cada 5 s. Com o modo do PS3 e o relógio original, não encosta em nada. */
static void cuidarDoCalor(void)
{
	int c, r, t, v;
	if ((!g_v.modo && !g_v.atual && !g_c.mudou) || (g_v.vez && ms() - g_v.vez < 5000)) return;
	g_v.vez = ms();
	c = temperatura(0); r = temperatura(1); t = c > r ? c : r;
	if (g_c.mudou && (!t || t >= 80)) { relogio(0, 0); vshNotify("O console esquentou. O Martini voltou o RSX à velocidade original."); }
	if (!g_v.modo || t < 10 || t > 110) { if (g_v.atual) ventoinha(0); return; }  /* sem leitura confiável, o PS3 cuida */
	v = g_v.modo == 2 ? g_v.fixa : g_v.atual ? g_v.atual : 40;
	if (g_v.modo == 1) {
		if (t > g_v.alvo) v += (t - g_v.alvo) * 2;
		else if (t < g_v.alvo - 1) v -= 2;
		v = entre(v, 30, 95);
	}
	if (t >= 83) v = 95;
	else if (t >= 78 && v < 80) v = 80;
	if (v != g_v.atual) ventoinha(v);
}
static void medir(void)
{
	static char l[96];
	u8 st = 0, modo = 0, vel = 0, x = 0;
	lv2syscall5(409, 0, (u64)&st, (u64)&modo, (u64)&vel, (u64)&x);
	if ((s32)p1 != 0) vel = 0;
	snprintf(l, sizeof l, "%d %d %d %d %d %d", temperatura(0), temperatura(1), g_v.modo, (vel * 100 + 127) / 255, nucleo(), memoria());
	texto(DADOS "medidas.txt", l);
}

/* --- Opções do PS3 (rede, vídeo e som) ---
 * O menu do PS3 guarda cada opção num registro, com nomes como /setting/net/enable. As funções que leem e gravam não são
 * exportadas, e os números das opções mudam de um firmware para outro. O que é estável é o nome. Por isso, na primeira vez:
 *   1. as quatro primeiras funções da tabela de rede do menu (exportada) mostram, no próprio código, onde ficam a leitura
 *      e a gravação de número e de texto;
 *   2. a lista {número, nome, tipo} é achada na memória do menu pelo nome.
 * Se algo não estiver no formato esperado, nada é lido nem gravado, e o Martini esconde essas opções. */
#define VSH 0x10000
typedef struct { u32 id, nome, texto, resto[4]; } Chave;
static struct { int pronto; u32 texto, fimTexto, dados, fimDados, toc, objeto, poeNumero, leNumero, poeTexto, leTexto; const Chave *chaves; int n; } g_o;

static u32 p32(u32 e) { return *(volatile u32 *)(u64)e; }
static int naImagem(u32 e) { return (e >= g_o.texto && e < g_o.fimTexto - 4) || (e >= g_o.dados && e < g_o.fimDados - 4); }
static const char *str(u32 e) { return naImagem(e) ? (const char *)(u64)e : ""; }
static u64 chamarEm(u32 codigo, u64 a, u64 b, u64 c, u64 d) { u32 f[2]; f[0] = codigo; f[1] = g_o.toc; return chamar4((u32)(u64)f, a, b, c, d); }
/* Destino de um "bl"; 0 se a instrução for outra. */
static u32 destino(u32 e)
{
	const u32 i = p32(e);
	s32 d = i & 0x03FFFFFC;
	if ((i & 0xFC000003) != 0x48000001) return 0;
	if (d & 0x02000000) d -= 0x04000000;
	return naImagem(e + d) ? e + d : 0;
}
/* Função |vaga| da tabela: o 1º "bl" pega o registro, o 2º lê ou grava. |id|: número da opção, no meio dos dois. */
static u32 decifrar(u32 tabela, int vaga, u32 *objeto, u32 *id)
{
	const u32 f = p32(tabela + vaga * 4), c = naImagem(f) ? p32(f) : 0;
	u32 bl[2] = {0, 0};
	int i, n = 0;
	if (!naImagem(c)) return 0;
	*id = 0;
	for (i = 0; i < 40 && n < 2; ++i) {
		const u32 k = p32(c + i * 4), d = destino(c + i * 4);
		if (k == 0x4E800020) break;  /* blr */
		if (d) bl[n++] = d;
		if ((k & 0xFFFF0000) == 0x38800000) *id = k & 0xFFFF;  /* li r4, número */
	}
	if (n < 2 || (*objeto && *objeto != bl[0])) return 0;
	*objeto = bl[0];
	g_o.toc = p32(f + 4);
	return bl[1];
}
static int prepararOpcoes(void)
{
	u32 e, id[4], nome = 0, i;
	const u32 t = xsetting_rede();
	if (g_o.pronto) return g_o.pronto > 0;
	g_o.pronto = -1;
	if (p32(VSH) != 0x7F454C46 || p32(VSH + 0x24) > 0x1000 || !t) { registrar("opções: menu em formato desconhecido"); return 0; }
	for (i = 0; i < 2; ++i) {  /* os dois primeiros segmentos: código e dados */
		const u32 h = VSH + p32(VSH + 0x24) + i * 56, de = p32(h + 20), ate = de + p32(h + 36);
		if (i) { g_o.dados = de; g_o.fimDados = ate; } else { g_o.texto = de; g_o.fimTexto = ate; }
	}
	if (!naImagem(t)) return 0;
	g_o.poeNumero = decifrar(t, 0, &g_o.objeto, &id[0]);
	g_o.leNumero = decifrar(t, 1, &g_o.objeto, &id[1]);
	g_o.poeTexto = decifrar(t, 10, &g_o.objeto, &id[2]);
	g_o.leTexto = decifrar(t, 11, &g_o.objeto, &id[3]);
	if (!g_o.poeNumero || !g_o.leNumero || !g_o.poeTexto || !g_o.leTexto || id[0] != id[1] || id[2] != id[3]) { registrar("opções: funções não reconhecidas"); return 0; }
	for (e = g_o.dados; e < g_o.fimDados - 28 && !nome; e += 4) if (p32(e) == id[0] && !strcmp(str(p32(e + 4)), "/setting/net/enable")) nome = e;
	if (!nome) { registrar("opções: lista de nomes não achada"); return 0; }
	for (e = nome; e - 28 > g_o.dados && !strncmp(str(p32(e - 24)), "/setting/", 9); e -= 28) ;
	g_o.chaves = (const Chave *)(u64)e;
	for (; e < g_o.fimDados - 28 && !strncmp(str(p32(e + 4)), "/setting/", 9); e += 28) ++g_o.n;
	for (i = 0; i < (u32)g_o.n; ++i) if (g_o.chaves[i].id == id[2]) break;
	if (i == (u32)g_o.n || strcmp(str(g_o.chaves[i].nome), "/setting/net/ipAddress")) { registrar("opções: nomes não conferem"); return 0; }
	registrar("opções: %d nomes", g_o.n);
	g_o.pronto = 1;
	return 1;
}
/* Só o que as telas do Martini mostram, e só os valores que o PS3 conhece: com um estranho, o menu declara as configurações
 * corrompidas e restaura tudo de fábrica. A tabela é a mesma do launcher. */
enum { OpLista, OpAte, OpTexto, OpIdioma, OpPais, OpSenha, OpModo, OpFreq };
typedef struct { const char *chave; u8 tipo; u32 limite; } Regra;
static const Regra REGRAS[] = {
#define OPCAO(pagina, chave, tipo, limite, rotulo, explicacao, nomes) {chave, tipo, limite},
#include "../core/opcoes.def"
#undef OPCAO
};
static const char *const IDIOMAS[] = {
#define IDIOMA(nome, tres, dois) tres, dois,
#include "../core/opcoes.def"
#undef IDIOMA
};
static const Regra *regra(const char *c)
{
	u32 i;
	for (i = 0; i < sizeof REGRAS / sizeof *REGRAS; ++i) if (!strcmp(REGRAS[i].chave, c)) return &REGRAS[i];
	return 0;
}
static int aceito(const Regra *r, const char *v)
{
	const u32 n = strlen(v);
	u32 x = 0, i;
	if (r->tipo == OpTexto) {
		for (i = 0; i < n; ++i) if ((u8)v[i] < ' ') return 0;
		return n <= r->limite;
	}
	if (!n || n > 10) return 0;
	for (i = 0; i < n; ++i) { if (v[i] < '0' || v[i] > '9') return 0; x = x * 10 + (v[i] - '0'); }
	switch (r->tipo) {
	case OpLista: return x < 32 && (r->limite >> x & 1);
	case OpAte: return x <= r->limite;
	case OpSenha: return n == 4;
	case OpPais: return x >> 16 == 0 && (x >> 8) >= 'A' && (x >> 8) <= 'Z' && (x & 255) >= 'A' && (x & 255) <= 'Z';
	case OpModo: return x == 0x0FF87F7F || x == 0x7A7A || x == 0x3A3A || x == 0x2A2A || x == 0x0202;
	case OpFreq: return x == 0 || x == 6 || x == 94 || x == 126;
	case OpIdioma:
		for (i = 0; i < sizeof IDIOMAS / sizeof *IDIOMAS; ++i) {
			const char *c = IDIOMAS[i];
			u32 k = 0;
			if (strlen(c) != r->limite) continue;
			while (*c) k = k << 8 | (u8)*c++;
			if (k == x) return 1;
		}
	}
	return 0;
}
static const Chave *chave(const char *c)
{
	int i;
	if (!regra(c) || !prepararOpcoes()) return 0;
	for (i = 0; i < g_o.n; ++i) if (!strcmp(str(g_o.chaves[i].nome) + 9, c)) return &g_o.chaves[i];
	return 0;
}
static int secreta(const char *c) { return !strcmp(c, "net/wepKey") || !strcmp(c, "net/wpaKey") || !strcmp(c, "parental/passwordNumber"); }
#define REGISTRO chamarEm(g_o.objeto, 0, 0, 0, 0)
static int leOpcao(const Chave *k, char *d, int max)
{
	static char t[300];
	s32 v = 0, r;
	d[0] = 0;
	if (k->texto) {
		memset(t, 0, sizeof t);
		r = (s32)chamarEm(g_o.leTexto, REGISTRO, k->id, (u64)t, 256);
		if (r == 0) snprintf(d, max, "%s", t);
	} else {
		r = (s32)chamarEm(g_o.leNumero, REGISTRO, k->id, (u64)&v, 0);
		if (r == 0) snprintf(d, max, "%d", v);
	}
	return r == 0;
}
static int poeOpcao(const Chave *k, const char *v)
{
	s32 r;
	if (k->texto) {
		static char t[300];
		memset(t, 0, sizeof t);
		snprintf(t, 256, "%s", v);
		r = (s32)chamarEm(g_o.poeTexto, REGISTRO, k->id, (u64)t, strlen(t) + 1);
	} else {
		int x;
		numeros(v + (v[0] == '-'), &x, 1);
		r = (s32)chamarEm(g_o.poeNumero, REGISTRO, k->id, (u64)(s64)(v[0] == '-' ? -x : x), 0);
	}
	registrar("opção %s: %08x", str(k->nome) + 9, (u32)r);  /* o valor não vai para o registro */
	return r == 0;
}

/* --- Rede: as funções do menu que ligam e desligam a conexão ---
 * Achadas pela tabela de exportação "netctl_main", que fica no código do menu. */
#define N_DESLIGAR 0x5AB91391
#define N_LIGAR    0xFA020C41  /* tenta de novo sozinha */
#define N_ESTADO   0xEC73B49D
#define N_DADO     0x9A528B81
#define N_PROCURAR 0x61E363B0
#define N_ACHADAS  0x6F2521E0
static u32 exportada(u32 nid)
{
	static u32 nids, pontas, n;
	u32 e, i;
	if (!n) {
		if (!prepararOpcoes()) return 0;
		for (e = g_o.texto; e < g_o.fimTexto - 28; e += 4)
			if ((p32(e) & 0xFF00FFFF) == 0x1C000001 && !strcmp(str(p32(e + 16)), "netctl_main")) { n = p32(e + 4) & 0xFFFF; nids = p32(e + 20); pontas = p32(e + 24); break; }
		if (!n || !naImagem(nids) || !naImagem(pontas)) { registrar("rede: funções não achadas"); n = 0; return 0; }
	}
	for (i = 0; i < n; ++i) if (p32(nids + i * 4) == nid) return p32(pontas + i * 4);
	return 0;
}
/* O argumento de N_LIGAR é a configuração inteira, que o próprio menu monta ao ligar o console: pega a função de lá, no
 * único lugar que chama N_LIGAR (monta(&registro, área); se deu certo, liga(área)). */
static u32 montarRede(u32 *registro)
{
	static u32 f, r;
	const u32 l = exportada(N_LIGAR), alvo = l ? p32(l) : 0;
	u32 e, i;
	for (e = g_o.texto + 0x100; alvo && !f && e < g_o.fimTexto - 4; e += 4) {
		if ((p32(e) & 0xFC000003) != 0x48000001 || destino(e) != alvo) continue;
		const u32 poe = p32(e - 24);  /* addi r3, rX, meio */
		if (!destino(e - 16) || (poe & 0xFFE00000) != 0x38600000) break;
		for (i = 28; i < 0x200 && !r; i += 4)
			if ((p32(e - i) & 0xFFFF0000) == (0x3C000000 | (poe >> 16 & 31) << 21)) r = (p32(e - i) << 16) + (s32)(s16)(poe & 0xFFFF);
		if (r && naImagem(r)) f = destino(e - 16);
		else if (r >= g_o.dados && r < g_o.dados + 0x100000) f = destino(e - 16);  /* área zerada, depois dos dados */
		break;
	}
	*registro = r;
	return f;
}
static int estadoDaRede(void)
{
	s32 v = -1;
	const u32 f = exportada(N_ESTADO);
	return f && (s32)chamar(f, (u64)&v, 0, 0) == 0 ? v : -1;
}
static int desligarRede(void)
{
	const u32 f = exportada(N_DESLIGAR);
	int i;
	if (!f) return 0;
	chamar(f, 0, 0, 0);
	for (i = 0; i < 50 && estadoDaRede() > 0; ++i) if (!esperar(100)) return 0;
	return estadoDaRede() == 0;
}
static int ligarRede(void)
{
	static u32 area[1676 / 4 + 32];
	u32 registro = 0;
	const u32 monta = montarRede(&registro), f = exportada(N_LIGAR);
	s32 r;
	if (!monta || !f) { registrar("rede: só vale ao reiniciar"); return 0; }
	memset(area, 0, sizeof area);
	r = (s32)chamarEm(monta, registro, (u64)area, 0, 0);
	if (r == 0) r = (s32)chamar(f, (u64)area, 0, 0);
	memset(area, 0, sizeof area);  /* tem a senha */
	registrar("rede: ligar %08x", (u32)r);
	return r >= 0;
}
/* Procura redes sem fio. A conexão tem de estar desligada enquanto isso. */
static void procurarRedes(char *d, int max)
{
	static u32 area[2048];
	const u32 vai = exportada(N_PROCURAR), pega = exportada(N_ACHADAS);
	int n = 0, i;
	d[0] = 0;
	if (!vai || !pega || !desligarRede() || (s32)chamar(vai, 0, 0, 0) != 0) return;
	for (i = 0; i < 20; ++i) {
		u32 tam = 0, volta = 0;
		const u8 *p;
		if (!esperar(500)) return;
		if (i < 5 || (s32)chamar(pega, (u64)&tam, 0, 0) < 0 || !tam || tam > sizeof area) continue;
		memset(area, 0, sizeof area);
		if ((s32)chamar(pega, (u64)&tam, (u64)area, 0) < 0) continue;
		/* Lista encadeada: próxima, endereço do ponto (6), nome (32, em 12) e segurança (em 48). */
		for (p = (const u8 *)area; p && volta++ < 32;) {
			const u32 prox = *(const u32 *)p;
			char nome[33];
			memcpy(nome, p + 12, 32);
			nome[32] = 0;
			if (nome[0] && !strpbrk(nome, "\t\n") && n < max - 48) n += snprintf(d + n, max - n, "%s\t%u\n", nome, *(const u32 *)(p + 48));
			p = prox >= (u32)(u64)area && prox < (u32)(u64)area + sizeof area - 52 ? (const u8 *)(u64)prox : 0;
		}
		break;
	}
}

/* Pedido de opções, em opcoes.txt: a 1ª linha é o número do pedido; as outras, "?nome" para ler, "nome<TAB>valor" para gravar
 * (a resposta é "=nome<TAB>ok" ou "erro") e "!ligar", "!desligar", "!procurar" e "!rede" (estado e IP). O controle dos pais só
 * muda depois de "!senha<TAB>1234" no mesmo pedido. A resposta, em valores.txt, começa pelo mesmo número. */
static void atenderOpcoes(void)
{
	static char p[3000], r[4000];
	char *l, *prox, *a;
	int n, responsavel = 0;
	if (!ler(DADOS "opcoes.txt", p, sizeof p)) return;
	apagar(DADOS "opcoes.txt");  /* pode ter uma senha */
	l = strchr(p, '\n');
	if (!l) return;
	*l++ = 0;
	n = snprintf(r, sizeof r, "%s\n", p);
	for (; *l && n < (int)sizeof r - 700; l = prox) {
		static char v[300];
		const Chave *k;
		prox = strchr(l, '\n');
		if (prox) *prox++ = 0; else prox = l + strlen(l);
		if (l[0] == '?') {
			k = chave(l + 1);
			if (k && leOpcao(k, v, sizeof v)) n += snprintf(r + n, sizeof r - n, "%s\t%s\n", l + 1, secreta(l + 1) && v[0] ? "*" : v);
		} else if (!strcmp(l, "!rede")) {
			const u32 f = exportada(N_DADO);
			memset(v, 0, sizeof v);
			if (f) chamar(f, 16, (u64)v, 0);
			v[31] = 0;
			n += snprintf(r + n, sizeof r - n, "!rede\t%d\t%s\n", estadoDaRede(), v);
		} else if (!strcmp(l, "!ligar")) { desligarRede(); n += snprintf(r + n, sizeof r - n, "!ligar\t%d\n", ligarRede()); }
		else if (!strcmp(l, "!desligar")) n += snprintf(r + n, sizeof r - n, "!desligar\t%d\n", desligarRede());
		else if (!strcmp(l, "!procurar")) {
			static char d[1600];
			procurarRedes(d, sizeof d);
			ligarRede();
			n += snprintf(r + n, sizeof r - n, "!procurar\n%s", d);
		} else if ((a = strchr(l, '\t')) != 0) {
			*a++ = 0;
			if (!strcmp(l, "!senha")) {
				k = chave("parental/passwordNumber");
				responsavel = k && leOpcao(k, v, sizeof v) && !strcmp(v, a);
				memset(v, 0, sizeof v);
				n += snprintf(r + n, sizeof r - n, "=!senha\t%s\n", responsavel ? "ok" : "erro");
				continue;
			}
			k = chave(l);
			if (k && (!aceito(regra(l), a) || (!strncmp(l, "parental/", 9) && !responsavel))) { registrar("opção %s: recusada", l); k = 0; }
			n += snprintf(r + n, sizeof r - n, "=%s\t%s\n", l, k && poeOpcao(k, a) ? "ok" : "erro");
		}
	}
	memset(p, 0, sizeof p);
	gravar(DADOS "valores.tmp", r, n, 0);
	apagar(DADOS "valores.txt");
	sysLv2FsRename(DADOS "valores.tmp", DADOS "valores.txt");
}

/* --- Repouso: tira a imagem do HDMI ---
 * O PS3 não tem modo de repouso. O mais perto é cortar o sinal, para a TV se desligar ou trocar de entrada sozinha, com o
 * console em silêncio. Quem comanda a saída é o chip de vídeo, por uma porta que só programas do sistema podem usar. */
static struct { int cortado; u64 vez; } g_t;

static int mandarVideo(u32 comando, const void *dados, int n)
{
	static u8 q[64] __attribute__((aligned(8)));
	const u16 cab[2] = {0x205, (u16)(4 + n)};
	memcpy(q, cab, 4);
	memcpy(q + 4, &comando, 4);
	memcpy(q + 8, dados, n);
	{ lv2syscall3(369, (u64)q, 8 + n, 2); return (s32)p1; }
}
static void luz(int cor, int modo) { lv2syscall2(386, cor, modo); (void)p1; }
static void tela(int ligar)
{
	const u16 saida[2] = {0, 0};  /* HDMI */
	const u8 normal[4] = {0xFF, 0, 0, 0};
	int r;
	if (!ligar) {
		r = mandarVideo(0x00010003, saida, 4);  /* desliga o sinal */
		if (!g_t.cortado) { registrar("tela: cortada %08x", (u32)r); luz(1, 3); }
		g_t.cortado = 1;
		g_t.vez = ms();
		return;
	}
	if (!g_t.cortado) return;
	r = mandarVideo(0x00040001, normal, 4);  /* refaz a conversa com a TV; o menu reconfigura a imagem */
	luz(1, 1);
	registrar("tela: de volta %08x", (u32)r);
	g_t.cortado = 0;
}
/* Ninguém pode ficar sem imagem: o jogo ou o Martini terminou com a tela cortada. */
static void vigiarTela(int modo)
{
	if (!g_t.cortado) return;
	if (modo == VSH_RUNNING_XMB) apagar(DADOS "repouso.txt");
	if (!existe(DADOS "repouso.txt")) tela(1);
	else if (ms() - g_t.vez > 3000) tela(0);   /* a TV ligada de novo refaz o sinal */
}

/* --- Pedidos do launcher para o menu do PS3 --- */
static char g_pkg[600];
/* Roda na tarefa do próprio menu, que o chama com a página do instalador pronta. */
static void instalador(void)
{
	const u32 pagina = funcao("game_ext_plugin", 0), pkg = funcao("game_ext_plugin", 34), tema = funcao("game_ext_plugin", 13);
	const int n = strlen(g_pkg);
	if (!pagina || !pkg || !tema) return;
	chamar(pagina, 0, 0, 0);
	if (n > 4 && !strcmp(g_pkg + n - 4, ".p3t")) chamar(tema, (u64)g_pkg, (u64)"", 0);
	else chamar(pkg, (u64)g_pkg, 0, 0);
}
static void instalar(const char *arquivo)
{
	const u32 v = paf_view_find("xmb_plugin"), t = v ? paf_plugin_get_interface(v, 0x584D4D30) : 0, f = t ? ((u32 *)(u64)t)[3] : 0;
	int calmo = 0, i;
	registrar("instalar pelo PS3: %s", arquivo);
	if (!f || !existe(arquivo)) { vshNotify("O Martini não conseguiu abrir o instalador do PS3."); return; }
	snprintf(g_pkg, sizeof g_pkg, "%s", arquivo);
	chamar(f, 0x16, (u32)__get_opd32(instalador), 0);
	for (i = 0; i < 100 && !paf_view_find("game_ext_plugin") && !paf_view_find("game_plugin"); ++i) if (!esperar(100)) return;
	/* A pessoa acompanha e fecha a tela do instalador; depois disso, de volta ao Martini. */
	while (calmo < 4000) {
		if (!esperar(200)) return;
		cuidarDoCalor();
		calmo = vshmain_get_running_mode() == VSH_RUNNING_XMB && !paf_view_find("game_ext_plugin") && !paf_view_find("game_plugin") ? calmo + 200 : 0;
	}
	registrar("instalador fechado");
	if (volta()) abrirSozinho(1000, 0);
}
/* A página "Atualização do sistema", como o menu a abre: carrega o módulo dela e chama a primeira função. */
static void atualizador(void)
{
	const u32 f = funcao("software_update_plugin", 0);
	if (f) chamar(f, 0, 0, 0);
}
static void atualizarSistema(void)
{
	const u32 v = paf_view_find("xmb_plugin"), t = v ? paf_plugin_get_interface(v, 0x584D4D30) : 0, f = t ? ((u32 *)(u64)t)[3] : 0;
	int calmo = 0, i;
	if (!f) { vshNotify("O Martini não conseguiu abrir a atualização do PS3."); return; }
	chamar(f, 7, (u32)__get_opd32(atualizador), 0);
	for (i = 0; i < 100 && !paf_view_find("software_update_plugin"); ++i) if (!esperar(100)) return;
	registrar("atualização do sistema: %s", i < 100 ? "aberta" : "não abriu");
	while (calmo < 3000) {
		if (!esperar(200)) return;
		cuidarDoCalor();
		calmo = vshmain_get_running_mode() == VSH_RUNNING_XMB && !paf_view_find("software_update_plugin") ? calmo + 200 : 0;
	}
	registrar("atualização do sistema fechada");
	if (volta()) abrirSozinho(1000, 0);
}
static void energia(u32 op)
{
	registrar("energia %x", op);
	apagar("/dev_hdd0/tmp/turnoff");  /* sem isto o console acha que caiu a luz */
	lv2syscall4(379, op, 0, 0, 0);
	registrar("energia: %08x", (u32)p1);
}
/* reiniciar | desligar | reconstruir | ajustes | firmware | instalar<TAB>arquivo | relogio<TAB>núcleo memória */
static void atender(char *l)
{
	char *a = strchr(l, '\t');
	if (a) *a++ = 0; else a = l + strlen(l);
	registrar("pedido: %s %s", l, a);
	g_recusou = 0;  /* ter ficado no menu antes não vale para um pedido novo */
	if (!strcmp(l, "reiniciar")) energia(0x1200);
	else if (!strcmp(l, "desligar")) energia(0x1100);
	else if (!strcmp(l, "reconstruir")) {
		if (gravar("/dev_hdd0/mms/db.err", "\0\0\3\351", 4, 0)) energia(0x1200);
		else vshNotify("O Martini não conseguiu marcar o banco de dados para refazer.");
	} else if (!strcmp(l, "instalar")) { if (menuPronto(1000, 0)) instalar(a); }
	else if (!strcmp(l, "firmware")) { if (menuPronto(1000, 0)) atualizarSistema(); }
	else if (!strcmp(l, "ajustes") && menuPronto(600, 0)) {
		menu("close_all_list");
		esperar(300);
		menu("focus_category sysconf");
	}
}

/* Tira o fim de linha e devolve se sobrou algo. */
static int pegar(const char *arquivo, char *d, int max)
{
	int n = ler(arquivo, d, max);
	while (n && (u8)d[n - 1] <= ' ') d[--n] = 0;
	return n;
}

static void rodar(vsh_plugin_thread *t)
{
	static char linha[600];
	int antes = VSH_RUNNING_XMB, meu = 0;  /* meu: o que está aberto é o próprio Martini */
	u32 vistoUsuario = 0;
	u64 partida = 0;
	const int noMenu = vshmain_get_running_mode() == VSH_RUNNING_XMB;
	int falhou;
	if (noMenu && !esperar(SILENCIO)) return;
	falhou = noMenu && existe(DADOS "partida.txt");
	sysLv2FsMkdir(JOGO "/USRDIR/residente", 0777);
	if (noMenu) { texto(DADOS "partida.txt", "1"); partida = 1; }
	if (falhou) texto(DADOS "travou.txt", "1");
	apagar(DADOS "modulo-antes.log");  /* o registro da partida anterior fica: é ele que conta o que travou */
	sysLv2FsRename(DADOS "modulo.log", DADOS "modulo-antes.log");
	registrar("módulo " VERSAO ", %s%s", noMenu ? "com o HEN" : "pelo launcher", falhou ? ", a partida anterior não terminou" : "");
	if (noMenu && !esperarHen()) return;
	/* Sessão que a falta de luz interrompeu. */
	{
		const int n = ler(DADOS "atual.txt", linha, sizeof linha);
		if (n > 1 && linha[n - 1] == '\n') gravar(DADOS "sessoes.txt", linha, n, 1);
		apagar(DADOS "atual.txt");
	}
	apagar(DADOS "aberto.txt");
	apagar(DADOS "pedido.txt");   /* de antes de desligar */
	apagar(DADOS "opcoes.txt");
	apagar(DADOS "repouso.txt");
	apagar(DADOS "montado.txt");  /* disco montado não sobrevive a desligar o console */
	lerDesempenho();
	texto(DADOS "estado.txt", VERSAO);
	if (noMenu && existe(DADOS "voltando.txt")) {
		apagar(DADOS "voltando.txt");
		texto(DADOS "volta-travou.txt", "1");
		registrar("a volta depois de um jogo não terminou: desligada");
		vshNotify("A volta ao Martini não terminou da última vez e foi desligada. Ligue de novo em Ajustes, Jogos.");
	}
	if (falhou) vshNotify("A última partida do Martini não terminou. Desta vez ele não abre sozinho: abra pela coluna Jogo.");
	else if (noMenu && padrao()) abrirSozinho(2000, 1);
	if (!noMenu) antes = VSH_RUNNING_GAME, meu = 1;
	partida = partida && !falhou ? ms() : 0;  /* depois de uma falha, a marca só sai quando o launcher abrir */

	while (esperar(500)) {
		const int modo = vshmain_get_running_mode();
		if (existe(DADOS "chamada.txt")) {
			apagar(DADOS "chamada.txt");
			lerDesempenho();
			medir();
			texto(DADOS "estado.txt", VERSAO);  /* por último: é o que o launcher espera */
		}
		if (existe(DADOS "opcoes.txt")) atenderOpcoes();
		if (!g_t.cortado && modo != VSH_RUNNING_XMB && existe(DADOS "repouso.txt")) tela(0);
		vigiarTela(modo);
		if (partida && ms() - partida > 15000) { partida = 0; apagar(DADOS "partida.txt"); }
		cuidarDoCalor();
		if (modo == VSH_RUNNING_XMB) {
			const u32 u = usuario();
			if (u && u != vistoUsuario) { snprintf(linha, sizeof linha, "%08u", u); texto(DADOS "usuario.txt", linha); vistoUsuario = u; }
		}
		if (pegar(DADOS "pedido.txt", linha, sizeof linha)) {
			if (!strncmp(linha, "relogio\t", 8)) {  /* o único que não espera o menu */
				int v[2];
				apagar(DADOS "pedido.txt");
				numeros(linha + 8, v, 2);
				relogio(v[0], v[1]);
			} else if (modo == VSH_RUNNING_XMB) {
				apagar(DADOS "pedido.txt");
				atender(linha);
				antes = vshmain_get_running_mode() == VSH_RUNNING_XMB ? VSH_RUNNING_XMB : -1;
				meu = 0;
				continue;
			}
		}
		if (pegar(DADOS "aberto.txt", linha, sizeof linha)) {
			apagar(DADOS "aberto.txt");
			terminar();
			memset(&g_p, 0, sizeof g_p);
			g_p.tipo = linha[0];
			snprintf(g_p.jogo, sizeof g_p.jogo, "%s", linha + 1);
		}
		if (g_p.jogo[0]) {
			const int r = esperarPedido(modo);
			antes = modo;
			meu = 0;
			if (r < 0) {
				vshNotify("O PS3 não abriu este título.");
				if (volta()) abrirSozinho(1500, 0);
				antes = vshmain_get_running_mode() == VSH_RUNNING_XMB ? VSH_RUNNING_XMB : -1;
			}
			continue;
		}
		if (modo != antes) {
			const int jogava = antes == VSH_RUNNING_GAME || antes == VSH_RUNNING_EMULATOR;
			antes = modo;
			if (modo == VSH_RUNNING_XMB && jogava) {
				/* Quem abriu o jogo pelo menu do PS3 só volta para cá se o Martini é a tela inicial. */
				const int voltar = !meu && g_s.jogo[0] && volta() && (g_s.pedido || padrao());
				registrar("de volta ao menu, %s", voltar ? "abrindo o Martini" : "fica aqui");
				registrar("retorno: antes de encerrar sessão; jogo %u, instalador %u, tela cortada %d", paf_view_find("game_plugin"), paf_view_find("game_ext_plugin"), g_t.cortado);
				terminar();
				registrar("retorno: sessão encerrada");
				if (!voltar) desfazer();
				else voltarDoJogo();
				meu = 0;
				antes = vshmain_get_running_mode() == VSH_RUNNING_XMB ? VSH_RUNNING_XMB : -1;
				continue;
			}
			meu = 0;
			if (modo == VSH_RUNNING_EMULATOR && pegar(DADOS "montado.txt", linha, sizeof linha)) comecar(linha, 1);
		}
		/* Aberto por fora do Martini: o título vem do próprio menu do PS3. */
		if (modo == VSH_RUNNING_GAME && !g_s.jogo[0] && !meu) {
			const char *id = titulo();
			if (!strcmp(id, "MARTINI00")) meu = 1;
			else if (id[0]) { snprintf(linha, sizeof linha, "id:%s", id); comecar(linha, 0); }
		}
		if (g_s.jogo[0] && ms() - g_s.gravado >= 60000) { g_s.gravado = ms(); anotar(DADOS "atual.txt", 0); }
	}
	/* Descarregado com um jogo aberto (atualização do módulo): a sessão não se perde. */
	tela(1);
	if (g_v.atual) ventoinha(0);
	if (g_c.mudou) { g_saindo = 1; relogio(0, 0); }
	terminar();
	desfazer();
	apagar(DADOS "estado.txt");
}

/* O Cobra e o HEN criam uma tarefa só para chamar estas duas e ficam parados até ela acabar, na syscall 41. Se a função
 * voltar, a tarefa cai e o HEN não sai mais de "tentando desbloquear". Por isso nada aqui depende de perguntar ao HEN
 * (a syscall 8 pode responder erro no meio do desbloqueio): o módulo do próprio HEN e o webMAN MOD também encerram
 * sempre. Só no emulador quem chama é o menu, e aí é preciso voltar; quem diz que é o emulador é o arquivo do teste. */
static void encerrarTarefa(void)
{
	if (existe(DADOS "emulador.txt")) return;
	{ lv2syscall1(41, 0); (void)p1; }
}
int iniciar(size_t n, void *a) { vshPluginThreadStart(&g_tarefa, rodar, 3000, 0x4000, "martini"); encerrarTarefa(); return SYS_PRX_RESIDENT; }
int parar(size_t n, void *a) { vshPluginThreadStop(&g_tarefa); encerrarTarefa(); return SYS_PRX_STOP_OK; }
