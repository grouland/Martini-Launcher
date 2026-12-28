/* Módulo residente do Martini: fica no menu do PS3 (VSH), abre o Martini quando o HEN liga e quando
 * um jogo termina, e mede o tempo de cada jogo. O HEN o carrega pelo /dev_hdd0/boot_plugins.txt.
 *
 * Conversa com o launcher só por arquivos, na pasta DADOS (o outro lado está em src/ps3/console.cpp):
 *   padrao.txt     "1": abrir o Martini sozinho e voltar para ele
 *   aberto.txt     o launcher vai abrir este título: caminho (identifica o jogo na biblioteca)
 *   montado.txt    disco de PS1 montado, que a pessoa abre pelo menu do PS3: caminho
 *   sessoes.txt    uma linha por sessão terminada: jogo, início e segundos, separados por tabulação
 *   atual.txt      a sessão em curso, regravada a cada minuto: vale se faltar luz
 *   tentativas.txt aberturas sem o launcher confirmar; com duas, para de tentar
 *   chamada.txt    o launcher pergunta se há alguém aqui; a resposta é regravar o estado.txt
 *   estado.txt     versão deste módulo
 *   usuario.txt    número do usuário ligado
 *
 * Os comandos do menu e a leitura do título em curso vêm do webMAN MOD e do Prism (GPLv3).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <io/pad.h>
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
extern u64 chamar(u32 descritor, u64 a, u64 b, u64 c);
__asm__(
	"\t.section \".text.chamar\",\"ax\",@progbits\n\t.align 2\n\t.globl .chamar\n.chamar:\n"
	"\tmflr 0\n\tstd 0, 16(1)\n\tstdu 1, -128(1)\n\tstd 2, 40(1)\n"
	"\tmr 12, 3\n\tmr 3, 4\n\tmr 4, 5\n\tmr 5, 6\n"
	"\tlwz 0, 0(12)\n\tlwz 2, 4(12)\n\tmtctr 0\n\tbctrl\n"
	"\tld 2, 40(1)\n\taddi 1, 1, 128\n\tld 0, 16(1)\n\tmtlr 0\n\tblr\n\t.previous\n"
	"\t.section \".opd\",\"aw\",@progbits\n\t.align 3\n\t.globl chamar\nchamar:\n"
	"\t.quad .chamar, .TOC.@tocbase, 0\n\t.previous\n");

extern u32 xsetting_usuarios(void);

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
	const u32 f = funcao("explore_plugin", 6);
	if (!f || vshmain_get_running_mode() != VSH_RUNNING_XMB) return 0;
	chamar(f, (u64)comando, 0, 0);
	return 1;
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
			menu("reload_category_items game");
			esperar(1500);
			r = "focus_segment_index seg_martini";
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

static int tentativas(void) { char t[4]; return ler(DADOS "tentativas.txt", t, sizeof t) ? t[0] - '0' : 0; }

static void abrir(void)
{
	const char *foco;
	int volta, i;
	char t[4];
	if (!existe(JOGO "/USRDIR/EBOOT.BIN")) return;
	i = tentativas();
	if (i >= 2) { vshNotify("O Martini não abriu nas últimas vezes. Abra pelo menu para tentar de novo."); return; }
	t[0] = '1' + i; t[1] = 0;
	texto(DADOS "tentativas.txt", t);
	foco = preparar();
	for (volta = 0; foco && volta < 2; ++volta) {
		const u32 passo = 200 + volta * 400;
		g_vigiar = 1;
		menu("close_all_list");
		if (!esperar(passo)) return;
		menu("focus_category game");
		if (!esperar(passo)) return;
		menu(foco);
		if (!esperar(passo + 100)) return;
		if (g_recusou) { apagar(DADOS "tentativas.txt"); break; }
		menu("exec_push");
		g_vigiar = 0;
		for (i = 0; i < 100; ++i) {
			if (!esperar(100)) return;
			if (vshmain_get_running_mode() != VSH_RUNNING_XMB) return;
		}
	}
	desfazer();
}

/* Menu parado, com usuário ligado e sem o navegador do HEN, por |t| ms seguidos. 0: outra coisa abriu. */
static int menuPronto(u32 t, int vigia)
{
	u32 calmo = 0;
	while (calmo < t) {
		if (!esperar(200) || g_recusou || vshmain_get_running_mode() != VSH_RUNNING_XMB) return 0;
		calmo = funcao("explore_plugin", 6) && usuario() && !paf_view_find("webbrowser_plugin") && !paf_view_find("webrender_plugin") ? calmo + 200 : 0;
		g_vigiar = vigia && calmo;
	}
	return 1;
}
static int padrao(void) { char t[4]; return ler(DADOS "padrao.txt", t, sizeof t) && t[0] == '1'; }

/* Abre o Martini, a não ser que a pessoa recuse no caminho. */
static void abrirSozinho(u32 calma, int avisar)
{
	if (!padrao()) return;
	g_recusou = 0;
	if (menuPronto(calma, !avisar)) {
		if (avisar) vshNotify("Abrindo o Martini. Aperte R2 para ficar no menu do PS3.");
		if (!avisar || menuPronto(2500, 1)) abrir();
	}
	g_vigiar = 0;
	if (g_recusou) { desfazer(); vshNotify("Certo, ficando no menu do PS3."); }
}

/* --- Sessão em curso --- */
static struct { char jogo[600]; u32 inicio; u64 ms, gravado; } g_s;

static void anotar(const char *arquivo, int juntar)
{
	static char l[700];
	const u32 seg = (u32)((ms() - g_s.ms) / 1000);
	const int n = snprintf(l, sizeof l, "%s\t%u\t%u\n", g_s.jogo, g_s.inicio, seg);
	if (n > 0 && n < (int)sizeof l) gravar(arquivo, l, n, juntar);
}
static void comecar(const char *jogo)
{
	snprintf(g_s.jogo, sizeof g_s.jogo, "%s", jogo);
	g_s.inicio = agora();
	g_s.ms = g_s.gravado = ms();
}
static void terminar(void)
{
	if (g_s.jogo[0] && ms() - g_s.ms >= 10000) anotar(DADOS "sessoes.txt", 1);
	g_s.jogo[0] = 0;
	apagar(DADOS "atual.txt");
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
	static u8 info[0x120];
	int antes = VSH_RUNNING_XMB, meu = 0;  /* meu: o que está aberto é o próprio Martini */
	u32 vistoUsuario = 0;
	sysLv2FsMkdir(JOGO "/USRDIR/residente", 0777);
	/* Sessão que a falta de luz interrompeu. */
	{
		const int n = ler(DADOS "atual.txt", linha, sizeof linha);
		if (n > 1 && linha[n - 1] == '\n') gravar(DADOS "sessoes.txt", linha, n, 1);
		apagar(DADOS "atual.txt");
	}
	apagar(DADOS "aberto.txt");
	apagar(DADOS "montado.txt");  /* disco montado não sobrevive a desligar o console */
	texto(DADOS "estado.txt", VERSAO);
	if (vshmain_get_running_mode() == VSH_RUNNING_XMB) {
		/* Carregado pelo HEN. Com um programa aberto, quem carregou foi o launcher. */
		abrirSozinho(3000, 1);
	} else antes = VSH_RUNNING_GAME, meu = 1;

	while (esperar(500)) {
		const int modo = vshmain_get_running_mode();
		if (existe(DADOS "chamada.txt")) { apagar(DADOS "chamada.txt"); texto(DADOS "estado.txt", VERSAO); }
		if (modo == VSH_RUNNING_XMB) {
			const u32 u = usuario();
			if (u && u != vistoUsuario) { snprintf(linha, sizeof linha, "%08u", u); texto(DADOS "usuario.txt", linha); vistoUsuario = u; }
		}
		if (modo == VSH_RUNNING_GAME && pegar(DADOS "aberto.txt", linha, sizeof linha)) {
			apagar(DADOS "aberto.txt");
			terminar();
			comecar(linha);
			meu = 0;
		}
		if (modo != antes) {
			const int jogava = antes == VSH_RUNNING_GAME || antes == VSH_RUNNING_EMULATOR;
			antes = modo;
			if (modo == VSH_RUNNING_XMB && jogava) {
				const int voltar = !meu && g_s.jogo[0];
				terminar();
				if (!voltar) desfazer();
				else abrirSozinho(1500, 0);
				meu = 0;
				antes = vshmain_get_running_mode() == VSH_RUNNING_XMB ? VSH_RUNNING_XMB : -1;
				continue;
			}
			meu = 0;
			if (modo == VSH_RUNNING_EMULATOR && pegar(DADOS "montado.txt", linha, sizeof linha)) comecar(linha);
		}
		/* Aberto por fora do Martini: o título vem do próprio menu do PS3. */
		if (modo == VSH_RUNNING_GAME && !g_s.jogo[0] && !meu) {
			const u32 f = funcao("game_plugin", 8);
			memset(info, 0, sizeof info);
			if (f) chamar(f, (u64)info, 0, 0);
			info[14] = 0;
			if (strlen((char *)info + 4) == 9) {
				if (!strcmp((char *)info + 4, "MARTINI00")) meu = 1;
				else { snprintf(linha, sizeof linha, "id:%s", (char *)info + 4); comecar(linha); }
			}
		}
		if (g_s.jogo[0] && ms() - g_s.gravado >= 60000) { g_s.gravado = ms(); anotar(DADOS "atual.txt", 0); }
	}
	/* Descarregado com um jogo aberto (atualização do módulo): a sessão não se perde. */
	terminar();
	desfazer();
	apagar(DADOS "estado.txt");
}

int iniciar(size_t n, void *a) { vshPluginThreadStart(&g_tarefa, rodar, 1500, 0x4000, "martini"); return SYS_PRX_RESIDENT; }
int parar(size_t n, void *a) { vshPluginThreadStop(&g_tarefa); return SYS_PRX_STOP_OK; }
