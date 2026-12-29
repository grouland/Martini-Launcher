#include "controle.hpp"

#include <cstdlib>
#include <vector>
#include <io/pad.h>
#include <sysutil/sysutil.h>
#include "../core/texto.hpp"
#include "sistema.hpp"

namespace martini {
namespace {

volatile bool g_sair = false, g_menu = false;
bool g_xConfirma = true, g_edicao = false;
int g_segurando = 0;
u32 g_antes = 0;

void Evento(u64 s, u64, void *) {
    switch(u32(s)) {
        case SYSUTIL_EXIT_GAME: g_sair = true; break;
        case SYSUTIL_MENU_OPEN: g_menu = true; break;
        case SYSUTIL_MENU_CLOSE: g_menu = false; break;
    }
}

#ifdef MARTINI_TESTE
// Roteiro de teste: uma ordem por linha em USRDIR/roteiro.txt.
//   espera 60 | x | o | quadrado | triangulo | cima | baixo | esq | dir | l1 | r1 | l2 | r2 | start | select | l3
//   segura x 40 (aperta e mantém por 40 quadros) | texto <o que o teclado devolve> | foto <nome> | sair
//   filme (liga e desliga a gravação de todos os quadros em USRDIR/filme.rgb.000, .001...) | legenda <texto do vídeo a partir daqui>
std::vector<std::string> g_roteiro;
std::size_t g_linha = 0;
int g_espera = 0;
u32 g_presoNoRoteiro = 0;
std::string g_foto;
bool g_filmando = false;
int g_filmados = 0;

u32 DoRoteiro() {
    g_foto.clear();
    if(g_espera > 0) { --g_espera; return 0; }
    g_presoNoRoteiro = 0;
    while(g_linha < g_roteiro.size()) {
        const std::string l = g_roteiro[g_linha++];
        std::string cmd = l.substr(0, l.find(' ')), arg = l.find(' ') == std::string::npos ? "" : l.substr(l.find(' ') + 1);
        static const char *nomes[] = {"cima", "baixo", "esq", "dir", "x", "o", "quadrado", "triangulo", "l1", "r1", "l2", "r2", "start", "select", "l3"};
        const bool segura = cmd == "segura";
        if(segura) cmd = arg.substr(0, arg.find(' '));
        if(cmd == "espera") { g_espera = std::atoi(arg.c_str()); return 0; }
        if(cmd == "foto") { g_foto = arg; g_espera = 2; return 0; }
        if(cmd == "filme") { g_filmando = !g_filmando; continue; }
        if(cmd == "legenda") { Registrar("legenda %d %s", g_filmados, arg.c_str()); continue; }
        if(cmd == "sair") { g_sair = true; return 0; }
        for(int i = 0; i < 15; ++i) if(cmd == nomes[i]) {
            g_espera = segura ? std::atoi(arg.c_str() + cmd.size()) : 3;
            if(segura) g_presoNoRoteiro = 1u << i;
            return 1u << i;
        }
        Registrar("roteiro: não entendi \"%s\"", l.c_str());
    }
    return 0;
}
#endif

}

void IniciarControle() {
    ioPadInit(7);
    s32 v = 1;
    if(sysUtilGetSystemParamInt(SYSUTIL_SYSTEMPARAM_ID_ENTER_BUTTON_ASSIGN, &v) == 0) g_xConfirma = v != 0;
    sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, Evento, 0);
#ifdef MARTINI_TESTE
    std::string t;
    // Depois de se atualizar, a versão nova segue o roteiro dela.
    if(LerArquivo(std::string(kPasta) + "/roteiro-" MARTINI_VERSAO ".txt", t) || LerArquivo(std::string(kPasta) + "/roteiro.txt", t)) for(std::size_t i = 0; i < t.size();) {
        std::size_t f = t.find('\n', i);
        if(f == std::string::npos) f = t.size();
        const std::string l = Aparar(t.substr(i, f - i));
        if(!l.empty() && l[0] != '#') g_roteiro.push_back(l);
        i = f + 1;
    }
    Registrar("roteiro: %d ordens", int(g_roteiro.size()));
#endif
}

void RepetirEdicao(bool liga) { g_edicao = liga; }
u32 BotoesSegurados() {
#ifdef MARTINI_TESTE
    if(g_presoNoRoteiro) return g_presoNoRoteiro;
#endif
    return g_antes;
}
bool Repetindo() { return g_segurando > 0; }
bool PediuSair() { return g_sair; }
bool MenuDoSistemaAberto() { return g_menu; }

int MinutosDoFuso() {
    s32 fuso = 0, verao = 0;
    sysUtilGetSystemParamInt(SYSUTIL_SYSTEMPARAM_ID_TIMEZONE, &fuso);
    sysUtilGetSystemParamInt(SYSUTIL_SYSTEMPARAM_ID_SUMMERTIME, &verao);
    return fuso + (verao ? 60 : 0);
}

u32 LerControle() {
    sysUtilCheckCallback();
#ifdef MARTINI_TESTE
    const u32 r = DoRoteiro();
    if(r) return r;
#endif
    padInfo info;
    padData d;
    static padData ultimo[7];
    ioPadGetInfo(&info);
    u32 b = 0;
    for(int p = 0; p < 7; ++p) {
        if(!info.status[p]) { ultimo[p].len = 0; continue; }
        // Sem novidade o console devolve tamanho zero; vale o que foi lido por último.
        if(ioPadGetData(p, &d) == 0 && d.len > 0) ultimo[p] = d;
        if(ultimo[p].len < 8) continue;
        const u16 a = ultimo[p].button[2], c = ultimo[p].button[3], h = ultimo[p].button[6], v = ultimo[p].button[7];
        if((a & 0x10) || v < 0x30) b |= BCima;
        if((a & 0x40) || v > 0xD0) b |= BBaixo;
        if((a & 0x80) || h < 0x30) b |= BEsq;
        if((a & 0x20) || h > 0xD0) b |= BDir;
        if(a & 0x08) b |= BStart;
        if(a & 0x01) b |= BSelect;
        if(a & 0x02) b |= BL3;
        if(a & 0x04) b |= BR3;
        if(c & 0x40) b |= g_xConfirma ? BX : BO;
        if(c & 0x20) b |= g_xConfirma ? BO : BX;
        if(c & 0x80) b |= BQuadrado;
        if(c & 0x10) b |= BTriangulo;
        if(c & 0x04) b |= BL1;
        if(c & 0x08) b |= BR1;
        if(c & 0x01) b |= BL2;
        if(c & 0x02) b |= BR2;
    }
    u32 novo = b & ~g_antes;
    // Repetem enquanto seguradas: as direções e, no teclado, apagar e mover o cursor.
    const u32 repete = BCima | BBaixo | BEsq | BDir | (g_edicao ? BQuadrado | BL1 | BR1 : 0), r2 = b & repete;
    if(r2 && r2 == (g_antes & repete)) {
        ++g_segurando;
        const int passo = g_segurando > 90 ? 3 : 6;
        if(g_segurando > 22 && g_segurando % passo == 0) novo |= r2;
    } else g_segurando = 0;
    g_antes = b;
    return g_menu ? 0 : novo;
}

#ifdef MARTINI_TESTE
std::string FotoPedida() { return g_foto; }
bool Filmando(bool gravou) { if(gravou) ++g_filmados; return g_filmando; }
bool TextoDoRoteiro(std::string &t) {
    if(g_linha >= g_roteiro.size() || !ComecaCom(g_roteiro[g_linha], "texto ")) return false;
    t = g_roteiro[g_linha++].substr(6);
    return true;
}
#endif

}
