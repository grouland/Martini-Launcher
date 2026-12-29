#include "webman.hpp"

#include "texto.hpp"

namespace martini {
namespace {
const char kInicio[] = "# --- Martini Launcher: inicio ---", kFim[] = "# --- Martini Launcher: fim ---";
const char kMenu[] = "/dev_flash/vsh/resource/explore/xmb/category_game.xml";
const char kMarca[] = "webman-abrindo.txt";
// Onde o trecho começa e onde acaba, já com o fim de linha. Sem a linha do fim, que alguém apagou à mão, vale o último comando com a marca.
bool Achar(const std::string &t, std::size_t &a, std::size_t &b) {
    a = t.find(kInicio);
    if(a == std::string::npos) return false;
    const std::size_t outro = t.find(kInicio, a + 1), fim = t.find(kFim, a);
    const bool inteiro = fim != std::string::npos && fim < outro;
    b = inteiro ? fim : t.rfind(kMarca, outro);
    b = t.find('\n', b == std::string::npos || b < a ? a : b);
    b = b == std::string::npos ? t.size() : b + 1;
    if(!inteiro && t.compare(b, 6, "end if") == 0) { b = t.find('\n', b); b = b == std::string::npos ? t.size() : b + 1; }
    return true;
}
}

bool PecaDoWebman(const std::string &id) {
    for(const char *p : {kInstaladorDoWebman, "PKGLAUNCH", "RELOADXMB", "PS2CONFIG", "XMBMANPLS"}) if(id == p) return true;
    return false;
}

std::string PluginDoWebman(const std::string &t) {
    for(std::size_t i = 0; i < t.size();) {
        std::size_t e = t.find('\n', i);
        if(e == std::string::npos) e = t.size();
        const std::string l = Aparar(t.substr(i, e - i));
        if(!l.empty() && l[0] == '/' && Minusculas(l).find("webftp_server") != std::string::npos) return l;
        i = e + 1;
    }
    return "";
}

// Sem acentos nos avisos e sem ponto e vírgula: ele separa comandos. A marca "webman-abrindo.txt" fica se o console travar, e aí a
// próxima partida não tenta; quem a apaga é o Martini ao desenhar, ou o próprio trecho se o menu continuou vivo. Ela nasce pelo "log", que cria
// o arquivo com a data de agora: o "copy" dentro do HD só dá outro nome ao original, com a data dele.
std::string TrechoDoWebman(const std::string &p, bool pelaCopia) {
    const std::string marca = p + "/USRDIR/residente/" + kMarca, titulo = p.substr(p.rfind('/') + 1);
    std::string r = std::string(kInicio) + "\n# Feito pelo Martini. Para tirar: Ajustes, HEN.\nwait user\nwait 8\n";
    r += "if exist " + marca + "\npopup O Martini nao terminou de abrir da ultima vez. Abra pela coluna Jogo.\nend if\n";
    r += "abort if exist " + marca + "\nabort if not exist " + p + "/USRDIR/EBOOT.BIN\n";
    r += "popup Abrindo o Martini. Segure R1 para ficar no menu do PS3.\nwait 5\nabort if R1\n";
    r += "logfile " + marca + "\nlog abrindo\n";
    if(pelaCopia) {
        r += std::string("map ") + kMenu + "=" + p + "/USRDIR/residente/menu-webman.xml\n";
        r += "/xmb.ps3$reload_category_items game\nwait 3\n/play.ps3?col=game&seg=seg_martini\n";
    } else r += "/play.ps3?" + titulo + "\n";
    r += "wait 20\n";
    if(pelaCopia) r += std::string("unmap ") + kMenu + "\n";
    return r + "if xmb\ndel " + marca + "\nend if\n" + kFim + "\n";
}

std::string EditarAutoexec(const std::string &texto, const std::string &trecho) {
    std::string t = texto;
    std::size_t a, b;
    while(Achar(t, a, b)) t.erase(a, b - a);
    if(trecho.empty()) return t;
    if(!t.empty() && t[t.size() - 1] != '\n') t += "\n";
    return t + trecho;
}
bool TemTrecho(const std::string &t) { std::size_t a, b; return Achar(t, a, b); }

bool MenuTemIcone(const std::string &xml) { const std::size_t p = xml.find("\"seg_gamedebug\""); return p != std::string::npos && p < 8000; }
std::string MenuComItem(const std::string &xml, const std::string &titulo) {
    static const char marca[] = "<Items>";
    std::size_t p = xml.find(marca);
    if(p == std::string::npos) return "";
    if(xml.find("\"seg_martini\"") != std::string::npos) return xml;
    p += sizeof marca - 1;
    return xml.substr(0, p) + "\n\t\t\t<Query class=\"type:x-xmb/folder-pixmap\" key=\"seg_martini\" "
        "src=\"xcb://localhost/query?limit=1&table=MMS_MEDIA_TYPE_HDD&cond=Ae+Game:Game.titleId " + titulo + "\"/>" + xml.substr(p);
}

}
