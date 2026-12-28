// A sequência de montagem e os códigos da syscall 8 vêm do webMAN MOD (GPLv3), cobra.c.
#include "console.hpp"

#include <cstdio>
#include <cstring>
#include <ppu-lv2.h>
#include <sys/process.h>
#include "../core/base.hpp"
#include "../core/formatos.hpp"
#include "../core/residente.hpp"
#include "../core/texto.hpp"
#include "sistema.hpp"

namespace martini {
namespace {

enum {
    kVersao2 = 0x7001, kEhHen = 0x1337, kTipoDeDisco = 0x7020, kEventoFalso = 0x7022,
    kMontarPs3 = 0x7024, kMontarPs1 = 0x7027, kDesmontar = 0x702C, kMapear = 0x7964,
    kCarregarModulo = 0x1EE7, kDescarregarModulo = 0x364F, kPs3Mapi = 0x7777, kInfoDoModulo = 0x47
};
const u64 kLeitorBd = 0x0101000000000006ULL;

s32 Sc8(u64 op, u64 a = 0, u64 b = 0, u64 c = 0, u64 d = 0) {
    lv2syscall5(8, op, a, b, c, d);
    return_to_user_prog(s32);
}
inline u64 P(const void *p) { return u64(u32(uintptr_t(p))); }

InfoConsole g_info;

void Ejetar() { Sc8(kEventoFalso, 4, 0, kLeitorBd); Sc8(kEventoFalso, 8, 0, kLeitorBd); }
void Inserir() {
    u32 real = 0;
    Sc8(kTipoDeDisco, P(&real), 0, 0);
    Sc8(kEventoFalso, 7, 0, kLeitorBd);
    Sc8(kEventoFalso, 3, u64(real) << 32, kLeitorBd);
}
s32 Mapear(const char *de, const char *para) {
    u32 d[1] = {u32(P(de))}, p[1] = {u32(P(para))};
    return Sc8(kMapear, P(d), P(p), 1);
}

struct FaixaScsi { u8 r0, controle, numero, r1; u32 lba; } __attribute__((packed));

bool Esperar(const std::string &c, int seg) {
    for(int i = 0; i < seg * 10; ++i) { if(Existe(c)) return true; Dormir(100); }
    return false;
}

void Completar(Jogo &j, const std::string &sfo) {
    Sfo s;
    if(!LerSfo(sfo.data(), sfo.size(), s)) return;
    if(!s["TITLE"].empty()) j.nome = Aparar(s["TITLE"]);
    for(char &c : j.nome) if(c == '\n') c = ' ';
    if(!s["TITLE_ID"].empty()) j.id = s["TITLE_ID"];
    j.versao = s["APP_VER"].empty() ? s["VERSION"] : s["APP_VER"];
}

// O jogo guarda os troféus em TROPDIR/<conjunto>.
void AcharTrofeus(Jogo &j, const std::vector<std::string> &nomes) { for(const std::string &n : nomes) if(j.trofeus.empty() && ComecaCom(n, "NPWR") && n.size() == 12) j.trofeus = n; }

bool LerPasta(Jogo &j, const std::string &p) {
    std::string sfo;
    if(!LerArquivo(p + "/PARAM.SFO", sfo, 1 << 20)) return false;
    Completar(j, sfo);
    if(Existe(p + "/ICON0.PNG")) j.icone = p + "/ICON0.PNG";
    if(Existe(p + "/PIC1.PNG")) j.fundo = p + "/PIC1.PNG";
    std::vector<std::string> t;
    for(const Entrada &e : Listar(p + "/TROPDIR")) t.push_back(e.nome);
    AcharTrofeus(j, t);
    return true;
}

bool LerIso(Jogo &j) {
    ArquivoDividido a;
    ArquivoIso x;
    if(!a.Abrir(j.caminho)) return false;
    j.tamanho = a.Tamanho();
    if(!AcharNaIso(a, "PS3_GAME/PARAM.SFO", x) || x.tamanho > (1 << 20)) return false;
    std::string sfo(x.tamanho, '\0');
    if(!a.Ler(x.pos, &sfo[0], sfo.size())) return false;
    Completar(j, sfo);
    if(AcharNaIso(a, "PS3_GAME/ICON0.PNG", x)) { j.icone = j.caminho; j.iconePos = x.pos; j.iconeTam = x.tamanho; }
    if(AcharNaIso(a, "PS3_GAME/PIC1.PNG", x)) { j.fundo = j.caminho; j.fundoPos = x.pos; j.fundoTam = x.tamanho; }
    std::vector<std::string> t;
    if(ListarNaIso(a, "PS3_GAME/TROPDIR", t)) AcharTrofeus(j, t);
    return true;
}

// O código do disco de PS1 está no SYSTEM.CNF, tanto na ISO comum quanto no BIN de setores crus.
void LerPs1(Jogo &j) {
    std::string arq = j.caminho, cue, bin;
    std::vector<Faixa> f;
    if(Extensao(arq) == "cue") {
        if(!LerArquivo(arq, cue, 1 << 20)) return;
        LerCue(cue, bin, f);
        arq = arq.substr(0, arq.rfind('/') + 1) + bin;
    }
    Arquivo a;
    ArquivoIso x;
    if(!a.AbrirLeitura(arq)) return;
    j.tamanho = a.Tamanho();
    SetoresCrus cru(a);
    Leitor *l = &a;
    if(!AcharNaIso(a, "SYSTEM.CNF", x)) { l = &cru; if(!AcharNaIso(cru, "SYSTEM.CNF", x)) return; }
    std::string cnf(std::size_t(x.tamanho < 2048 ? x.tamanho : 2048), '\0');
    if(!cnf.empty() && l->Ler(x.pos, &cnf[0], cnf.size())) j.id = SerieDePs1(cnf);
}

void VarrerInstalados(std::vector<Jogo> &r) {
    for(const Entrada &e : Listar("/dev_hdd0/game")) {
        const std::string p = "/dev_hdd0/game/" + e.nome;
        std::string sfo;
        Sfo s;
        if(!e.pasta || e.nome == MARTINI_ID || e.nome[0] == '_' || !Existe(p + "/USRDIR/EBOOT.BIN")) continue;
        if(!LerArquivo(p + "/PARAM.SFO", sfo, 1 << 20) || !LerSfo(sfo.data(), sfo.size(), s)) continue;
        // GD é atualização ou dados de um jogo em disco: não abre sozinho.
        if(s["CATEGORY"] == "GD" || s["CATEGORY"] == "SD") continue;
        Jogo j;
        j.caminho = p;
        j.id = j.nome = e.nome;
        LerPasta(j, p);
        j.tipo = CodigoDeJogo(j.id) ? TipoPs3Hd : TipoApp;
        r.push_back(j);
    }
}

void VarrerDiscos(const std::string &raiz, std::vector<Jogo> &r) {
    const char *isos[] = {"/PS3ISO", "/PSXISO"};
    for(int k = 0; k < 2; ++k) {
        const std::string base = raiz + isos[k];
        std::vector<std::string> arq;
        for(const Entrada &e : Listar(base)) {
            if(!e.pasta) arq.push_back(e.nome);
            else for(const Entrada &f : Listar(base + "/" + e.nome)) if(!f.pasta) arq.push_back(e.nome + "/" + f.nome);
        }
        for(const std::string &n : arq) {
            const std::string x = Extensao(n);
            if(k == 0 ? !(x == "iso" || TerminaCom(n, ".iso.0")) : !(x == "iso" || x == "cue")) continue;
            Jogo j;
            j.tipo = k == 0 ? TipoPs3Iso : TipoPs1;
            j.caminho = base + "/" + n;
            j.nome = TituloDoArquivo(n.substr(n.rfind('/') + 1));
            if(k == 0) LerIso(j); else LerPs1(j);
            const std::string sem = j.caminho.substr(0, j.caminho.rfind('.'));
            if(j.icone.empty()) for(const char *img : {".PNG", ".png", ".JPG", ".jpg"}) if(Existe(sem + img)) { j.icone = sem + img; break; }
                r.push_back(j);
        }
    }
    for(const char *p : {"/GAMES", "/GAMEZ"}) for(const Entrada &e : Listar(raiz + p)) {
        Jogo j;
        j.tipo = TipoPs3Pasta;
        j.caminho = raiz + p + "/" + e.nome;
        j.nome = e.nome;
        if(e.pasta && LerPasta(j, j.caminho + "/PS3_GAME")) r.push_back(j);
    }
}

void RegistroIso(u8 *d, u32 o) {
    d[o] = 0x28;
    d[o + 2] = d[o + 9] = 0x18;
    d[o + 0x0B] = d[o + 0x10] = 8;
    d[o + 0x12] = 0x6F; d[o + 0x13] = 7; d[o + 0x14] = 0x16; d[o + 0x15] = 2; d[o + 0x16] = 0x2B;
    d[o + 0x17] = d[o + 0x19] = 2;
    d[o + 0x1C] = d[o + 0x1F] = d[o + 0x20] = 1;
}

// Disco vazio com o código do jogo, para o console aceitar uma pasta como se fosse disco.
// Cópia fiel de build_blank_iso, do webMAN MOD: não resuma os campos.
bool CriarDiscoVazio(const std::string &id) {
    std::string b(128 * 1024, '\0');
    u8 *d = (u8 *)&b[0];
    d[3] = 2; d[0x17] = 0x3F;
    memcpy(d + 0x800, "PlayStation3", 12);
    memcpy(d + 0x810, id.data(), 4); d[0x814] = '-'; memcpy(d + 0x815, id.data() + 4, 5);
    memset(d + 0x81A, ' ', 0x16);
    d[0x8000] = 1; memcpy(d + 0x8001, "CD001", 5); d[0x8006] = 1;
    memset(d + 0x8008, ' ', 0x40); memcpy(d + 0x8028, "PS3VOLUME", 9);
    d[0x8050] = d[0x8057] = 0x40;
    d[0x8078] = d[0x807B] = d[0x807C] = d[0x807F] = 1;
    d[0x8081] = d[0x8082] = 8; d[0x8084] = d[0x808B] = 0x0A; d[0x808C] = 0x14; d[0x8097] = 0x15;
    RegistroIso(d, 0x809C); d[0x809C] = 0x22;
    memcpy(d + 0x80BE, "PS3VOLUME", 9);
    memset(d + 0x80C7, ' ', 0x266);
    memcpy(d + 0x832D, "20131111050513", 14);
    memset(d + 0x833B, '0', 0x35);
    d[0x833D] = d[0x834E] = d[0x835F] = 0;
    d[0x8371] = 1;
    d[0x8800] = 2; memcpy(d + 0x8801, "CD001", 5); d[0x8806] = 1;
    for(int i = 0; i < 9; ++i) d[0x8829 + 2 * i] = u8("PS3VOLUME"[i]);
    d[0x8850] = d[0x8857] = d[0x885A] = 0x40; d[0x8858] = 0x25; d[0x8859] = 0x2F;
    d[0x8878] = d[0x887B] = d[0x887C] = d[0x887F] = 1;
    d[0x8881] = d[0x8882] = 8; d[0x8884] = d[0x888B] = 0x0A; d[0x888C] = 0x16; d[0x8897] = 0x17;
    RegistroIso(d, 0x889C); d[0x889C] = 0x22; d[0x889E] = d[0x88A5] = 0x19;
    memcpy(d + 0x88BF, d + 0x8829, 17);
    memcpy(d + 0x8B2D, d + 0x832D, 0x43);
    d[0x8B71] = 1;
    d[0x9000] = 0xFF; memcpy(d + 0x9001, "CD001", 5);
    d[0xA000] = d[0xA006] = d[0xA800] = d[0xA807] = 1; d[0xA002] = d[0xA805] = 0x18;
    d[0xB000] = d[0xB006] = d[0xB800] = d[0xB807] = 1; d[0xB002] = d[0xB805] = 0x19;
    RegistroIso(d, 0xC000); RegistroIso(d, 0xC028); d[0xC049] = 1;
    memcpy(d + 0xC800, d + 0xC000, 0x50);
    return GravarArquivo("/dev_hdd0/tmp/martini-disco.iso", b);
}

}

const InfoConsole &Console() { return g_info; }

namespace {
const char kListaDeInicio[] = "/dev_hdd0/boot_plugins.txt";
volatile EstadoModulo g_modulo = ModuloDesligado;
bool g_simulado = false;  // na versão de teste: o emulador não tem HEN

std::string Dados(const char *arquivo) { return std::string(kPasta) + "/residente/" + arquivo; }
std::string ArquivoDoModulo() { return std::string(kPasta) + "/martini.sprx"; }

// Chama o módulo e espera ele responder. |versao| recebe a dele.
bool Responde(int ms, std::string &versao) {
    if(g_simulado) { versao = MARTINI_VERSAO; return true; }
    ApagarTudo(Dados("estado.txt"));
    GravarArquivo(Dados("chamada.txt"), "?");
    for(int t = 0; t < ms; t += 100) {
        Dormir(100);
        if(LerArquivo(Dados("estado.txt"), versao, 64) && !versao.empty()) return true;
    }
    ApagarTudo(Dados("chamada.txt"));
    return false;
}

void Descarregar() {
    for(int v = 0; v < 7; ++v) {
        char nome[64] = "", arquivo[300] = "";
        Sc8(kPs3Mapi, kInfoDoModulo, v, P(nome), P(arquivo));
        if(strcmp(nome, "martini_residente")) continue;
        const s32 r = Sc8(kDescarregarModulo, v);
        Registrar("módulo: saiu da vaga %d (%08x)", v, (unsigned)r);
    }
}
}

// A luz caiu no meio da gravação da lista: o HEN não lê o ".novo", e os módulos de todo mundo sumiriam.
namespace {
void RecuperarLista() {
    const std::string l = kListaDeInicio;
    if(!Existe(l) && Existe(l + ".novo")) Registrar("lista de início recuperada: %d", int(Renomear(l + ".novo", l)));
}
}

EstadoModulo Modulo() { return g_modulo; }

void LigarModulo(bool insistir) {
    g_modulo = ModuloCarregando;
    CriarPastas(std::string(kPasta) + "/residente");
    if(!g_info.cobra) { g_modulo = ModuloSemHen; return; }
    RecuperarLista();
    const std::string marca = Dados("carregando.txt");
    std::string versao;
    bool ok = Responde(2000, versao);
    if(ok && Existe(marca)) ApagarTudo(marca);  // o Martini foi fechado durante a carga, mas ela deu certo
    // Se o console travou na última carga, a marca ficou: não repete sozinho.
    if(!ok && Existe(marca) && !insistir) { Registrar("módulo: a última carga não terminou"); g_modulo = ModuloTravou; return; }
    if(ok && versao != MARTINI_VERSAO) { Descarregar(); ok = false; }  // o Martini foi atualizado
    if(!ok) {
        GravarArquivo(marca, MARTINI_VERSAO);
        const std::string arq = ArquivoDoModulo();
        s32 r = -1;
        for(int v = 6; v >= 1 && r != 0; --v) r = Sc8(kCarregarModulo, v, P(arq.c_str()));  // as primeiras vagas são da lista do HEN
        ok = r == 0 && Responde(4000, versao);
        Registrar("módulo: carga %08x, %s", (unsigned)r, ok ? "respondeu" : "sem resposta");
        ApagarTudo(marca);
    }
    g_modulo = ok ? ModuloAtivo : ModuloFalhou;
}

void DesligarModulo() {
    std::string e;
    MudarTelaInicial(false, e);
    if(g_info.cobra && !g_simulado) Descarregar();
    g_modulo = ModuloDesligado;
}

bool ListaDeInicioEmDia() {
    std::string t;
    return LerGravado(kListaDeInicio, t) && TemPlugin(t, ArquivoDoModulo());
}

bool MudarTelaInicial(bool liga, std::string &erro) {
    if(liga && g_modulo != ModuloAtivo) { erro = "O módulo do Martini não está rodando neste console."; return false; }
    for(const char *u : {"/dev_usb000/boot_plugins.txt", "/dev_usb001/boot_plugins.txt"}) if(liga && Existe(u)) {
        erro = "Há um boot_plugins.txt no pendrive, e o HEN usa só ele. Tire o pendrive ou apague esse arquivo e tente de novo.";
        return false;
    }
    // Ao desligar, isto vem primeiro: mesmo que a lista não mude, o módulo deixa de abrir o Martini.
    if(!liga && !GravarArquivo(Dados("padrao.txt"), "0")) { erro = "Não consegui gravar a configuração."; return false; }
    RecuperarLista();
    std::string t;
    const bool havia = LerArquivo(kListaDeInicio, t, 64 * 1024);
    if(!havia && Existe(kListaDeInicio)) { erro = "Não consegui ler o boot_plugins.txt. Nada foi mudado nele."; return false; }
    if(havia || liga) {
        int outras = 0;
        const std::string novo = EditarPlugins(t, ArquivoDoModulo(), liga, outras);
        if(liga && outras >= 6) { erro = "O HEN carrega até 6 módulos, e a lista já tem " + std::string(1, char('0' + (outras > 9 ? 9 : outras))) + ". Tire um deles do boot_plugins.txt."; return false; }
        if(liga != TemPlugin(t, ArquivoDoModulo()) && !GravarArquivo(kListaDeInicio, novo)) { erro = "Não consegui gravar a lista de início do HEN."; return false; }
    }
    ApagarTudo(Dados("tentativas.txt"));
    if(liga && !GravarArquivo(Dados("padrao.txt"), "1")) { erro = "Não consegui gravar a configuração."; return false; }
    Registrar("tela inicial: %s", liga ? "ligada" : "desligada");
    return true;
}

void ConfirmarAbertura() { if(Existe(Dados("tentativas.txt"))) ApagarTudo(Dados("tentativas.txt")); }

std::string RecolherSessoes() {
    std::string t;
    return LerArquivo(Dados("sessoes.txt"), t, 1 << 20) ? t : "";
}
void EsquecerSessoes() { ApagarTudo(Dados("sessoes.txt")); }

namespace {
const char kUsuarios[] = "/dev_hdd0/home";

// Quem está ligado: o módulo pergunta ao menu do PS3. Sem ele, o usuário que mexeu em troféus por último.
std::string PastaDeTrofeus() {
    std::string u;
    if(LerArquivo(Dados("usuario.txt"), u, 64) && u.size() == 8 && Existe(std::string(kUsuarios) + "/" + u)) return std::string(kUsuarios) + "/" + u + "/trophy";
    std::string melhor;
    u64 quando = 0;
    for(const Entrada &e : Listar(kUsuarios)) {
        const std::string p = std::string(kUsuarios) + "/" + e.nome + "/trophy";
        if(!e.pasta || !Existe(p)) continue;
        u64 q = 1;
        for(const Entrada &t : Listar(p)) { const u64 d = DataDe(p + "/" + t.nome + "/TROPUSR.DAT"); if(d > q) q = d; }
        if(q > quando) { quando = q; melhor = p; }
    }
    return melhor;
}
}

std::vector<Conjunto> LerTrofeus() {
    std::vector<Conjunto> r;
    const std::string base = PastaDeTrofeus();
    if(base.empty()) return r;
    for(const Entrada &e : Listar(base)) {
        std::string d;
        Conjunto c;
        c.codigo = e.nome;
        c.pasta = base + "/" + e.nome;
        if(!e.pasta || !ComecaCom(e.nome, "NPWR") || !LerArquivo(c.pasta + "/TROPCONF.SFM", d, 4 << 20) || !LerListaDeTrofeus(d, c)) continue;
        if(LerArquivo(c.pasta + "/TROPUSR.DAT", d, 4 << 20)) LerTrofeusGanhos(d, c);
        r.push_back(c);
    }
    return r;
}

void DetectarConsole() {
    g_info.firmware = "desconhecido";
    std::string v;
    if(LerArquivo("/dev_flash/vsh/etc/version.txt", v, 1 << 20) && ComecaCom(v, "release:") && v.size() > 13)
        g_info.firmware = v.substr(v[8] == '0' ? 9 : 8, v[8] == '0' ? 4 : 5);
    u16 c = 0;
    g_info.cobra = Sc8(kVersao2, P(&c)) == 0 ? c : 0;
    g_info.hen = Sc8(kEhHen) == 0x1337;
#ifdef MARTINI_TESTE
    if(Existe(std::string(kPasta) + "/simular-hen.txt")) { g_simulado = g_info.hen = true; g_info.cobra = 0x0850; }
#endif
    Registrar("console: firmware %s, cobra %x, hen %d", g_info.firmware.c_str(), g_info.cobra, g_info.hen);
}

std::vector<Jogo> VarrerBiblioteca() {
    std::vector<Jogo> r;
    VarrerInstalados(r);
    VarrerDiscos("/dev_hdd0", r);
    for(int i = 0; i < 8; ++i) {
        char u[16];
        snprintf(u, sizeof u, "/dev_usb%03d", i);
        if(Existe(u)) VarrerDiscos(u, r);
    }
    return r;
}

namespace {
bool MontarDisco(const Jogo &j, std::string &erro) {
    Mapear("/dev_bdvd", 0);
    Mapear("//dev_bdvd", 0);
    Ejetar();
    Sc8(kDesmontar);
    Dormir(20);
    s32 r = -1;
    if(j.tipo == TipoPs3Iso) {
        const std::vector<std::string> p = ArquivoDividido::Partes(j.caminho);
        u32 lista[32];
        for(std::size_t i = 0; i < p.size(); ++i) lista[i] = u32(P(p[i].c_str()));
        r = Sc8(kMontarPs3, p.size(), P(lista));
    } else if(j.tipo == TipoPs1) {
        std::string arq = j.caminho, cue, bin;
        std::vector<Faixa> f;
        if(Extensao(arq) == "cue") {
            if(!LerArquivo(arq, cue, 1 << 20)) { erro = "Não consegui ler o arquivo CUE."; return false; }
            if(!LerCue(cue, bin, f)) { erro = "Este jogo tem um arquivo BIN para cada faixa. Junte tudo em um só BIN."; return false; }
            arq = arq.substr(0, arq.rfind('/') + 1) + bin;
        } else LerCue("", bin, f);
        if(!Existe(arq)) { erro = "Não achei o arquivo " + bin + ", citado no CUE."; return false; }
        std::vector<FaixaScsi> s(f.size());
        for(std::size_t i = 0; i < f.size(); ++i) { s[i].r0 = s[i].r1 = 0; s[i].controle = f[i].audio ? 0x10 : 0x14; s[i].numero = u8(i + 1); s[i].lba = f[i].lba; }
        r = Sc8(kMontarPs1, P(arq.c_str()), s.size(), P(&s[0]));
    } else if(j.tipo == TipoPs3Pasta) {
        if(j.id.size() != 9 || !CriarDiscoVazio(j.id)) { erro = "Não consegui preparar o disco deste jogo."; return false; }
        r = Mapear("/dev_bdvd", j.caminho.c_str());
        if(r == 0) {
            Mapear("//dev_bdvd", j.caminho.c_str());
            const u32 lista[1] = {u32(P("/dev_hdd0/tmp/martini-disco.iso"))};
            r = Sc8(kMontarPs3, 1, P(lista));
        }
    }
    Registrar("montar %s: %08x", j.caminho.c_str(), (unsigned)r);
    if(r != 0) { char t[64]; snprintf(t, sizeof t, "O console recusou o disco (erro %08X).", (unsigned)r); erro = t; return false; }
    Inserir();
    if(j.tipo != TipoPs1 && !Esperar("/dev_bdvd/PS3_GAME/PARAM.SFO", 6)) { erro = "O disco foi montado, mas o console não o abriu."; return false; }
    return true;
}

}

bool Montar(const Jogo &j, std::string &erro) {
    if(!g_info.cobra) { erro = "Para abrir jogos em ISO ou pasta, ative o HEN antes de abrir o Martini."; return false; }
    if(Existe(Dados("montado.txt"))) ApagarTudo(Dados("montado.txt"));  // era o disco anterior
    if(MontarDisco(j, erro)) { if(j.tipo == TipoPs1 && Modulo() == ModuloAtivo) GravarArquivo(Dados("montado.txt"), j.Chave()); return true; }
    // Devolve o leitor como estava, com o disco de verdade se houver um.
    Mapear("/dev_bdvd", 0);
    Mapear("//dev_bdvd", 0);
    Ejetar();
    Sc8(kDesmontar);
    Dormir(20);
    Inserir();
    return false;
}

bool Iniciar(const Jogo &j, std::string &erro) {
    const bool hd = j.tipo == TipoApp || j.tipo == TipoPs3Hd;
    const std::string e = hd ? j.caminho + "/USRDIR/EBOOT.BIN" : std::string("/dev_bdvd/PS3_GAME/USRDIR/EBOOT.BIN");
    if(!Existe(e)) { erro = "Não achei o programa principal deste título."; return false; }
    Registrar("iniciar %s", e.c_str());
    if(Existe(Dados("montado.txt"))) ApagarTudo(Dados("montado.txt"));
    // Reabrir o próprio Martini não é jogar.
    if(Modulo() == ModuloAtivo && j.caminho != "/dev_hdd0/game/" MARTINI_ID) GravarArquivo(Dados("aberto.txt"), j.Chave());
    sysProcessExitSpawn2(e.c_str(), 0, 0, 0, 0, 1001, SYS_PROCESS_SPAWN_STACK_SIZE_1M);
    return true;
}

}
