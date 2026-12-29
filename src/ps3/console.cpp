// A sequência de montagem e os códigos da syscall 8 vêm do webMAN MOD (GPLv3), cobra.c. Abrir títulos pelo
// cellGameExecGame e os argumentos do emulador de PS1 vêm do Prism (GPLv3), launch.c.
#include "console.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <set>
#include <lv2/systime.h>
#include <ppu-lv2.h>
#include <sys/process.h>
#include <sysmodule/sysmodule.h>
#include "../core/base.hpp"
#include "../core/formatos.hpp"
#include "../core/residente.hpp"
#include "../core/texto.hpp"
#include "../core/webman.hpp"
#include "sistema.hpp"
#include "som.hpp"

// Importação da biblioteca cellGameExec, que o PSL1GHT não traz: o mesmo formato que o sprxlinker espera das outras.
// Quem chama precisa antes carregar o módulo 0x37; sem isso o salto vai para um endereço inválido.
extern "C" int martini_abrir_titulo(u32 tipo, const char *pasta, u32 opcoes, u32 memoria, void *tamanho, void *dados);
__asm__(
    ".pushsection .rodata.sceFNID,\"a\"\n .align 2\nmartini_ge_fnid:\n .long 0xca872c41\n .popsection\n"
    ".pushsection .rodata.sceResident,\"a\"\n .align 2\n .long 0\nmartini_ge_nome:\n .asciz \"cellGameExec\"\n .align 2\n .popsection\n"
    ".pushsection .data.sceFStub.cellGameExec,\"aw\"\n .align 2\nmartini_ge_vaga:\n .long .martini_abrir_titulo\n .popsection\n"
    ".pushsection .lib.stub,\"aw\"\n .align 2\n .long 0x2c000001\n .short 9, 0\n .long 0, 0, martini_ge_nome, martini_ge_fnid, martini_ge_vaga, 0, 0, 0, 0\n .popsection\n"
    ".pushsection .sceStub.text,\"ax\"\n .align 2\n .globl .martini_abrir_titulo\n.martini_abrir_titulo:\n"
    " mflr 0\n std 0,16(1)\n std 2,40(1)\n stdu 1,-128(1)\n lis 12,martini_ge_vaga@ha\n lwz 12,martini_ge_vaga@l(12)\n"
    " lwz 0,0(12)\n lwz 2,4(12)\n mtctr 0\n bctrl\n addi 1,1,128\n ld 2,40(1)\n ld 0,16(1)\n mtlr 0\n blr\n .popsection\n"
    ".pushsection .opd,\"aw\"\n .align 3\n .globl martini_abrir_titulo\nmartini_abrir_titulo:\n .quad .martini_abrir_titulo, .TOC.@tocbase, 0\n .popsection\n");

namespace martini {
namespace {

enum {
    kVersao2 = 0x7001, kEhHen = 0x1337, kTipoDeDisco = 0x7020, kEventoFalso = 0x7022,
    kMontarPs3 = 0x7024, kMontarPs1 = 0x7027, kDesmontar = 0x702C, kMapear = 0x7964,
    kCarregarModulo = 0x1EE7, kDescarregarModulo = 0x364F, kPs3Mapi = 0x7777, kInfoDoModulo = 0x47, kRevisaoDoHen = 0x1339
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

}
// Os nomes das licenças que as contas deste console têm. Só os nomes: o conteúdo delas não é lido.
std::set<std::string> LicencasDoConsole() {
    std::set<std::string> r;
    for(const Entrada &u : Listar("/dev_hdd0/home")) if(u.pasta) for(const Entrada &e : Listar("/dev_hdd0/home/" + u.nome + "/exdata")) if(e.nome.size() > 4) r.insert(e.nome.substr(0, e.nome.size() - 4));
    return r;
}
namespace {

// O menu do PS3 lista os títulos do banco dele, e não da pasta: extrair um pacote em /dev_hdd0/game não basta.
// O título que acabou de entrar fica primeiro no diário dele (metadata_db_hdd.log e .log1), e só depois no arquivo principal.
bool LerBancoDoMenu(const std::set<std::string> &codigos, std::set<std::string> &achados) {
    for(const Entrada &e : Listar("/dev_hdd0/mms/db")) {
        Arquivo a;
        if(e.nome.compare(0, 15, "metadata_db_hdd") || e.nome.find(".idx") != std::string::npos) continue;
        if(!a.AbrirLeitura("/dev_hdd0/mms/db/" + e.nome) || a.Tamanho() > 128 * 1024 * 1024) return false;  // sem um deles, a lista sairia incompleta
        std::string d;
        for(u64 p = 0; p < a.Tamanho() && achados.size() < codigos.size();) {
            d.resize(std::size_t(std::min(u64(256 * 1024), a.Tamanho() - p)));
            if(!a.Ler(p, &d[0], d.size())) return false;
            TitulosNoBanco(d, codigos, achados);
            if(p + d.size() >= a.Tamanho()) break;
            p += d.size() - 9;
        }
    }
    return !achados.empty();  // nenhum: o formato não é o que se conhece, e é melhor não dizer nada
}

void VarrerInstalados(std::vector<Jogo> &r) {
    const std::set<std::string> licencas = LicencasDoConsole();
    std::set<std::string> codigos, noMenu;
    for(const Entrada &e : Listar("/dev_hdd0/game")) {
        const std::string p = "/dev_hdd0/game/" + e.nome;
        std::string sfo;
        Sfo s;
        if(!e.pasta || e.nome == MARTINI_ID || e.nome[0] == '_') continue;
        if(!LerArquivo(p + "/PARAM.SFO", sfo, 1 << 20) || !LerSfo(sfo.data(), sfo.size(), s)) continue;
        Jogo j;
        // Os de PS1, PS2 e PSP são abertos pelo emulador do console, e nem todos têm EBOOT.BIN.
        if(!TipoDaCategoria(s["CATEGORY"], e.nome, j.tipo) || (j.tipo < TipoPs1Hd && !Existe(p + "/USRDIR/EBOOT.BIN"))) continue;
        j.caminho = p;
        j.id = j.nome = e.nome;
        LerPasta(j, p);
        if(j.tipo < TipoPs1Hd) j.tipo = CodigoDeJogo(j.id) ? TipoPs3Hd : TipoApp;
        Arquivo programa;
        std::string comeco, conteudo;
        // A licença costuma estar perto do byte 1.100; com folga, em 4 KB.
        if(programa.AbrirLeitura(p + "/USRDIR/EBOOT.BIN")) comeco.resize(std::size_t(std::min(u64(4096), programa.Tamanho())));
        if(comeco.size() >= 1024 && programa.Ler(0, &comeco[0], comeco.size())) {
            j.livre = !ExigeLicenca(LicencaDoPrograma(comeco, conteudo));
            j.semLicenca = !j.livre && !licencas.count(conteudo);
        }
        codigos.insert(e.nome);
        r.push_back(j);
    }
    codigos.insert(MARTINI_ID);  // este está sempre no menu: se não for achado, o banco não foi entendido
    if(!LerBancoDoMenu(codigos, noMenu) || !noMenu.count(MARTINI_ID)) return;
    for(Jogo &j : r) {
        const std::string c = j.caminho.substr(j.caminho.rfind('/') + 1);
        j.foraDoMenu = c.size() == 9 && !noMenu.count(c);  // TitulosNoBanco só procura códigos de 9 letras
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

bool NaVaga() {
    for(int v = 0; v < 7 && !g_simulado; ++v) {
        char nome[64] = "", arquivo[300] = "";
        Sc8(kPs3Mapi, kInfoDoModulo, v, P(nome), P(arquivo));
        if(!strcmp(nome, "martini_residente")) return true;
    }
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

namespace { bool g_veioDoInicio = false; }  // o HEN carregou este módulo ao ligar, e a versão nova dele, assim, fica calada
void AnunciarCarga() { g_modulo = ModuloCarregando; }

void LigarModulo(bool insistir) {
    g_modulo = ModuloCarregando;
    CriarPastas(std::string(kPasta) + "/residente");
    if(!g_info.cobra) { g_modulo = ModuloSemHen; return; }
    const std::string marca = Dados("carga.txt");
    std::string versao;
    bool ok = Responde(2000, versao);
    if(!ok && NaVaga()) ok = Responde(10000, versao);  // pode estar terminando outra coisa
    if(ok && Existe(marca)) ApagarTudo(marca);  // o Martini foi fechado durante a carga, mas ela deu certo
    // Se o console travou na última carga, a marca ficou: não repete sozinho.
    if(!ok && Existe(marca) && !insistir) { Registrar("módulo: a última carga não terminou"); g_modulo = ModuloTravou; return; }
    if(ok && versao != MARTINI_VERSAO) { Descarregar(); versao.clear(); ok = false; }  // o Martini foi atualizado
    // O que veio do HEN não tem tarefa nenhuma: sai sem risco. Um que travou só sai se a pessoa insistir.
    if(!ok && NaVaga() && (g_veioDoInicio || insistir)) { Registrar("módulo: calado na memória, trocando"); Descarregar(); }
    if(!ok && NaVaga()) { Registrar("módulo: está na memória, mas não responde"); g_modulo = ModuloFalhou; return; }  // dois brigariam pelo menu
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
    if(g_info.cobra && !g_simulado) Descarregar();
    g_modulo = ModuloDesligado;
}

bool SairDoInicio(std::string &erro) {
    RecuperarLista();
    std::string t;
    for(const char *u : {"/dev_usb000/boot_plugins.txt", "/dev_usb001/boot_plugins.txt"}) if(LerArquivo(u, t, 64 * 1024) && TemPlugin(t, ArquivoDoModulo())) g_veioDoInicio = true;
    t.clear();
    if(!LerArquivo(kListaDeInicio, t, 64 * 1024)) { if(Existe(kListaDeInicio)) erro = "Não consegui ler o boot_plugins.txt."; return false; }
    if(!TemPlugin(t, ArquivoDoModulo())) return false;
    g_veioDoInicio = true;
    int outras = 0;
    if(!GravarArquivo(kListaDeInicio, EditarPlugins(t, ArquivoDoModulo(), false, outras))) { erro = "Não consegui gravar o boot_plugins.txt."; return false; }
    Registrar("lista de início do HEN: linha do Martini retirada, %d de outros programas mantidas", outras);
    return true;
}

namespace {
const char kAutoexec[] = "/dev_hdd0/autoexec.bat";
Webman g_webman;

EdicaoDoWebman AcharWebman() {
    std::string t;
    LerArquivo(kListaDeInicio, t, 64 * 1024);
    u64 n = 0;
    for(const std::string &a : {PluginDoWebman(t), std::string("/dev_flash/vsh/module/webftp_server.sprx")}) if(!a.empty() && !n) n = TamanhoDe(a);
    return !n ? SemWebman : n < 250000 ? WebmanLite : WebmanCompleto;  // na 1.47.50: 140 e 153 KB as que não servem, 331 e 354 KB as completas
}

// Ao abrir: o trecho de uma versão anterior é trocado, a cópia do menu acompanha o menu, e a marca diz se a última abertura parou o console.
void LerWebman() {
    std::string t, erro;
    const std::string novo = std::string(kAutoexec) + ".novo";
    if(Existe(novo)) { if(Existe(kAutoexec)) ApagarArquivo(novo); else Renomear(novo, kAutoexec); }  // a luz caiu no meio da gravação
    g_webman.edicao = AcharWebman();
    g_webman.abre = LerArquivo(kAutoexec, t, 64 * 1024) && TemTrecho(t);
    const std::string marca = Dados("webman-abrindo.txt");
    if(Existe(marca)) {
        const s64 ligou = s64(Agora()) - s64(sysGetSystemTime() / 1000000);
        g_webman.travou = g_webman.abre && s64(DataDe(marca)) + 5 < ligou;
        ApagarTudo(marca);
    }
    if(g_webman.abre && !MudarAbertura(!g_webman.travou, erro)) Registrar("webMAN: %s", erro.c_str());
    Registrar("webMAN: %s, %s%s", g_webman.edicao == SemWebman ? "não está aqui" : g_webman.edicao == WebmanLite ? "edição Lite" : "completo",
              g_webman.abre ? "abre o Martini" : "não abre o Martini", g_webman.travou ? "; a última abertura travou" : "");
    g_webman.lido = true;
}
}
const Webman &WebmanDaqui() { return g_webman; }

bool MudarAbertura(bool liga, std::string &erro) {
    std::string t, xml, antes, trecho;
    if(!LerArquivo(kAutoexec, t, 64 * 1024) && Existe(kAutoexec)) { erro = "Não consegui ler o autoexec.bat do webMAN MOD. Nada foi mudado nele."; return false; }
    if(liga) {
        LerArquivo("/dev_flash/vsh/resource/explore/xmb/category_game.xml", xml, 512 * 1024);
        const bool icone = MenuTemIcone(xml);
        CriarPastas(Dados(""));
        if(!icone) {
            xml = MenuComItem(xml, MARTINI_ID);
            LerArquivo(Dados("menu-webman.xml"), antes, 512 * 1024);
            if(xml.empty() || (xml != antes && !GravarArquivo(Dados("menu-webman.xml"), xml))) { erro = "Não consegui preparar o item do Martini no menu do PS3."; return false; }
        }
        trecho = TrechoDoWebman("/dev_hdd0/game/" MARTINI_ID, !icone);
    }
    const std::string novo = EditarAutoexec(t, trecho);
    if(novo != t && !(novo.empty() ? ApagarArquivo(kAutoexec) : GravarArquivo(kAutoexec, novo))) { erro = "Não consegui gravar o autoexec.bat do webMAN MOD."; return false; }
    if(liga) g_webman.travou = false;
    else if(Existe(Dados("menu-webman.xml"))) ApagarTudo(Dados("menu-webman.xml"));
    g_webman.abre = liga;
    return true;
}

void MudarVolta(bool liga) { GravarArquivo(Dados("voltar.txt"), liga ? "1" : "0"); }

// Trava na volta de um jogo só se resolve desligando o console: a marca que ficou é de outra ligação dele.
namespace { bool g_voltaTravou = false; }  // guardado: a tela de Ajustes pergunta a cada quadro
bool VoltaTravou() { return g_voltaTravou; }
void EsquecerVolta() { if(g_voltaTravou) ApagarTudo(Dados("volta-travou.txt")); g_voltaTravou = false; }

void ConfirmarAbertura() {
    std::string v;
    if(LerArquivo(Dados("voltando.txt"), v, 64)) {
        const s64 ligou = s64(Agora()) - s64(sysGetSystemTime() / 1000000), marca = s64(strtoull(v.c_str(), 0, 10));
        const bool travou = marca - ligou > 60 || ligou - marca > 60;
        if(travou) GravarArquivo(Dados("volta-travou.txt"), "1");
        Registrar("volta de um jogo: %s", travou ? "travou da última vez, e foi desligada" : "deu certo");
        ApagarTudo(Dados("voltando.txt"));
    }
    g_voltaTravou = Existe(Dados("volta-travou.txt"));
    LerWebman();
    for(const char *n : {"tentativas.txt", "partida.txt", "travou.txt", "padrao.txt"}) if(Existe(Dados(n))) ApagarTudo(Dados(n));
}

bool Medir(Medidas &m) {
    std::string v, t;
    if(g_modulo != ModuloAtivo || !Responde(2000, v)) return false;
#ifdef MARTINI_TESTE
    if(g_simulado) GravarArquivo(Dados("medidas.txt"), "61 58 1 42 500 650");
#endif
    if(!LerArquivo(Dados("medidas.txt"), t, 128)) return false;
    int modo = 0;
    return sscanf(t.c_str(), "%d %d %d %d %d %d", &m.cpu, &m.rsx, &modo, &m.ventoinha, &m.nucleo, &m.memoria) == 6;
}

void MudarVentoinha(int modo, int alvo, int porcento) {
    char t[40];
    snprintf(t, sizeof t, "%d %d %d", modo, alvo, porcento);
    GravarArquivo(Dados("desempenho.txt"), t);
    if(g_modulo == ModuloAtivo && !g_simulado) GravarArquivo(Dados("chamada.txt"), "?");  // ele relê ao responder
}

bool PedirInstalacao(const std::vector<std::string> &pacotes) {
    std::string t;
    for(const std::string &p : pacotes) t += p + "\n";
    if(t.empty() || t.size() > kMaxListaDeInstalacao || g_modulo != ModuloAtivo || !GravarArquivo(Dados("instalar.txt"), t)) return false;
    return PedirAoMenu("instalar\t*");
}

bool PedirAoMenu(const std::string &pedido) {
    if(g_modulo != ModuloAtivo) return false;
    Registrar("pedido ao menu: %s", pedido.c_str());
    return GravarArquivo(Dados("pedido.txt"), pedido);
}

#ifdef MARTINI_TESTE
namespace {
// No emulador não há módulo: um registro de mentira, com os valores de fábrica, para ver as telas funcionando.
std::string Simular(const std::string &linhas) {
    static Opcoes r;
    if(r.empty()) {
        for(const OpcaoDoPs3 &o : OpcoesDoPs3()) r[o.chave] = o.nomes.empty() ? "" : o.nomes[0].valor;
        const char *v[][2] = {{"net/enable", "1"}, {"net/device", "1"}, {"net/ssid", "Casa"}, {"net/authProto", "7"}, {"net/wpaKey", "*"}, {"net/howToSetupIp", "0"}, {"net/dnsFlag", "0"}, {"net/httpProxyFlag", "0"},
            {"net/upnpFlag", "1"}, {"dlna/dlnaFlag", "1"}, {"display/0/port", "1"}, {"display/0/type", "1"}, {"display/0/setting", "0"}, {"display/0/modeid", "267943807"}, {"display/screenSaver/startTime", "20"},
            {"sound/0/port", "1"}, {"sound/0/setting", "0"}, {"system/soundEffect", "1"}, {"music/codec", "0"}, {"music/bitRateAac", "2"}, {"music/crossFadePlay", "3"}, {"system/nickname", "PS3-898"}, {"system/notification", "1"},
            {"system/notificationTrophy", "1"}, {"system/discBootFirst", "1"}, {"dateTime/timeZone", "22"}, {"system/autoPowerOff", "4"}, {"system/autoPowerOffEx", "1"}, {"pad/vibrationEnable", "1"}, {"parental/gameLevel", "9"},
            {"parental/bdPc", "0"}, {"parental/bdPcAge", "0"}, {"parental/dvdRegion", "21843"}, {"parental/passwordNumber", "0000"}};
        for(const auto &x : v) r[x[0]] = x[1];
        for(int q = 0; q < 3; ++q) for(const std::string &l : LinhasDoIdioma(q, 0)) r[l.substr(0, l.find('\t'))] = l.substr(l.find('\t') + 1);
    }
    std::string s;
    bool senha = false;
    for(std::size_t i = 0; i < linhas.size();) {
        const std::size_t f = std::min(linhas.find('\n', i), linhas.size()), t = linhas.find('\t', i);
        const std::string l = linhas.substr(i, f - i), n = t < f ? linhas.substr(i, t - i) : l, v = t < f ? linhas.substr(t + 1, f - t - 1) : "";
        i = f + 1;
        if(l[0] == '?') s += l.substr(1) + "\t" + r[l.substr(1)] + "\n";
        else if(n == "!senha") s += std::string("=!senha\t") + ((senha = v == r["parental/passwordNumber"]) ? "ok\n" : "erro\n");
        else if(l == "!rede") s += r["net/enable"] == "1" ? "!rede\t3\t192.168.0.21\n" : "!rede\t0\t\n";
        else if(l == "!procurar") { Dormir(1500); s += "!procurar\nCasa\t7\nCasa 5G\t6\nVizinho\t3\nCafé da esquina\t0\n"; }
        else if(l[0] == '!') { Dormir(1000); s += l + "\t1\n"; }
        else { const bool ok = !ComecaCom(n, "parental/") || senha; if(ok) r[n] = v; s += "=" + n + (ok ? "\tok\n" : "\terro\n"); }
    }
    Dormir(200);
    return s;
}
}
#endif

bool ConversarComMenu(const std::string &linhas, int segundos, Opcoes &o, std::vector<RedeSemFio> &redes) {
    static u32 vez = 0;
    if(g_modulo != ModuloAtivo) return false;
    const std::string numero = Numeral(u32(Milis())) + "." + Numeral(++vez);
#ifdef MARTINI_TESTE
    if(g_simulado) return LerResposta(numero + "\n" + Simular(linhas), numero, o, redes);
#endif
    ApagarTudo(Dados("valores.txt"));
    if(!GravarArquivo(Dados("opcoes.txt"), numero + "\n" + linhas)) return false;
    std::string t;
    for(int i = 0; i < segundos * 10; ++i) {
        Dormir(100);
        if(!LerArquivo(Dados("valores.txt"), t, 8192) || !LerResposta(t, numero, o, redes)) continue;
        ApagarTudo(Dados("valores.txt"));
        return true;
    }
    ApagarTudo(Dados("opcoes.txt"));  // pode ter uma senha
    Registrar("configurações do PS3: o módulo não respondeu em %d s", segundos);
    return false;
}

bool CortarTela(bool corta) {
    if(!corta) { if(Existe(Dados("repouso.txt"))) ApagarTudo(Dados("repouso.txt")); return true; }
    return g_modulo == ModuloAtivo && !g_simulado && GravarArquivo(Dados("repouso.txt"), "1");
}

std::string FirmwareNoPendrive() {
    for(int i = 0; i < 8; ++i) {
        char c[48];
        snprintf(c, sizeof c, "/dev_usb%03d/PS3/UPDATE/PS3UPDAT.PUP", i);
        Arquivo a;
        if(Existe(c) && a.AbrirLeitura(c)) { const std::string v = VersaoDoPup(a); if(!v.empty()) return v; }
    }
    return "";
}

void MudarRelogio(int nucleo, int memoria) {
    char t[40];
    snprintf(t, sizeof t, "relogio\t%d %d", nucleo, memoria);
    PedirAoMenu(t);
}

bool MudarEnergia(Energia e) {
    if(PedirAoMenu(e == Reiniciar ? "reiniciar" : e == Desligar ? "desligar" : "reconstruir")) return true;
    if(e == ReconstruirBanco && !GravarArquivo("/dev_hdd0/mms/db.err", std::string("\0\0\3\351", 4))) return false;
    if(Existe("/dev_hdd0/tmp/turnoff")) ApagarTudo("/dev_hdd0/tmp/turnoff");  // sem isto o console acha que caiu a luz
    lv2syscall4(379, e == Desligar ? 0x1100 : 0x1200, 0, 0, 0);
    Registrar("energia: %08x", (unsigned)p1);
    return false;
}

const std::vector<OpcaoDoHen> &OpcoesDoHen() {
    static const std::vector<OpcaoDoHen> v = {
        {"Procurar atualizações do HEN", "O HEN confere na internet, ao ser ativado, se há versão nova dele.", "/dev_hdd0/hen_updater.off", false},
        {"Atalhos ao ativar", "Segurar R2 desde antes de Enable HEN ativa sem os módulos de início; L2, sem os arquivos trocados.", "/dev_hdd0/hen/toggles/hotkey_polling.off", false},
        {"Correção de áudio", "Troca a biblioteca de som do console. Só ligue se um jogo ficar sem som.", "/dev_hdd0/hen/toggles/patch_libaudio.on", true},
        {"Limpar histórico do navegador", "Apaga o histórico do navegador do PS3 toda vez que o HEN é ativado.", "/dev_hdd0/hen/toggles/clear_web_history.on", true},
        {"Limpar cache do navegador", "Apaga o que o navegador guardou de sites com senha.", "/dev_hdd0/hen/toggles/clear_web_auth_cache.on", true},
        {"Limpar cookies do navegador", "Apaga os cookies do navegador do PS3 toda vez que o HEN é ativado.", "/dev_hdd0/hen/toggles/clear_web_cookie.on", true},
    };
    return v;
}
bool LigadaNoHen(const OpcaoDoHen &o) { return Existe(o.arquivo) == o.ligaComArquivo; }
bool MudarNoHen(const OpcaoDoHen &o, bool liga) {
    const std::string a = o.arquivo;
    if(liga != o.ligaComArquivo) return !Existe(a) || ApagarArquivo(a);
    CriarPastas(a.substr(0, a.rfind('/')));
    return GravarArquivo(a, "1");
}
std::string VersaoDoHen() {
    if(g_simulado) return "3.4.0";
    const u32 v = g_info.hen ? u32(Sc8(kRevisaoDoHen)) : 0;
    char t[16];
    snprintf(t, sizeof t, "%x.%x.%x", (unsigned)(v >> 8 & 15), (unsigned)(v >> 4 & 15), (unsigned)(v & 15));
    return v && v < 0x10000 ? t : "";
}
int ModulosDeInicio() {
    std::string t;
    int outras = 0;
    if(!LerArquivo(kListaDeInicio, t, 64 * 1024)) return 0;
    EditarPlugins(t, "", false, outras);
    return outras;
}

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

namespace {
// Avisa o módulo do que vai abrir: "!" já está abrindo; "d" disco e "t" título do HD, que passam antes pelo menu.
void Anunciar(char tipo, const Jogo &j) {
    if(Existe(Dados("montado.txt"))) ApagarTudo(Dados("montado.txt"));
    if(g_modulo == ModuloAtivo) GravarArquivo(Dados("aberto.txt"), tipo + j.Chave());
}

// 0: aceito; o console abre o título quando o Martini fechar. |tipo| 1 disco, 2 título do HD.
s32 AbrirPeloConsole(u32 tipo, const std::string &pasta) {
    const s32 m = sysModuleLoad((sysModuleId)0x37);
    if(m != 0 && u32(m) != 0x80012001) { Registrar("biblioteca de abrir títulos: %08x", (unsigned)m); return m; }
    const s32 r = martini_abrir_titulo(tipo, pasta.c_str(), 0, 0xFFFFFFFF, 0, 0);
    Registrar("abrir %u \"%s\": %08x", (unsigned)tipo, pasta.c_str(), (unsigned)r);
    return r;
}

// O emulador recebe o nome do cartão, não o caminho. Usa o cartão mexido por último, seja de que programa for.
std::string CartaoDeMemoria() {
    const std::string p = "/dev_hdd0/savedata/vmc";
    std::string melhor;
    u64 quando = 0;
    for(const Entrada &e : Listar(p)) {
        const u64 d = DataDe(p + "/" + e.nome);
        if(!e.pasta && Extensao(e.nome) == "vm1" && (melhor.empty() || d > quando)) { melhor = e.nome; quando = d; }
    }
    if(!melhor.empty()) return melhor;
    CriarPastas(p);
    return GravarArquivo(p + "/MARTINI.VM1", CartaoDePs1()) ? "MARTINI.VM1" : "";
}
}

bool Iniciar(const Jogo &j, std::string &erro) {
    if(j.tipo == TipoPs1) {
        const char emulador[] = "/dev_flash/ps1emu/ps1_emu.self";
        if(!Existe(emulador)) { erro = "Não achei o emulador de PS1 do console."; return false; }
        const std::string cartao = CartaoDeMemoria();
        // Cartões 1 e 2, região, descanso de tela, ampliação e suavização.
        const char *a[] = {cartao.c_str(), "", "0082", "1200", "1", "0", 0};
        Registrar("iniciar PS1, cartão \"%s\"", cartao.c_str());
        Anunciar('!', j);
        EncerrarSom();
        sysProcessExitSpawn2(emulador, a, 0, 0, 0, 1001, SYS_PROCESS_SPAWN_STACK_SIZE_1M);
        return true;
    }
    const bool proprio = j.caminho == "/dev_hdd0/game/" MARTINI_ID;
    if(!proprio) {
        s32 r = -1;
        if(j.DeDisco()) {
            std::string id = j.id, sfo;
            Sfo s;
            if(id.empty() && LerArquivo("/dev_bdvd/PS3_GAME/PARAM.SFO", sfo, 1 << 20) && LerSfo(sfo.data(), sfo.size(), s)) id = s["TITLE_ID"];
            if(!id.empty()) r = AbrirPeloConsole(1, id);
            if(r != 0) r = AbrirPeloConsole(1, "");
        } else if(!j.foraDoMenu || !j.livre) r = AbrirPeloConsole(2, j.caminho.substr(j.caminho.rfind('/') + 1));  // fora do menu, o console aceita o pedido e não abre nada
        if(r == 0) { Anunciar(j.DeDisco() ? 'd' : 't', j); return true; }
        if(j.DeDisco() || j.tipo >= TipoPs1Hd) {
            char t[80];
            snprintf(t, sizeof t, "O console recusou abrir este título (erro %08X).", (unsigned)r);
            erro = t;
            return false;
        }
    }
    // Plano B, e o caminho para reabrir o próprio Martini: trocar de programa sem passar pelo menu.
    const std::string e = j.caminho + "/USRDIR/EBOOT.BIN";
    if(!Existe(e)) { erro = "Não achei o programa principal deste título."; return false; }
    Registrar("iniciar %s", e.c_str());
    if(!proprio) Anunciar('!', j);
    EncerrarSom();
    sysProcessExitSpawn2(e.c_str(), 0, 0, 0, 0, 1001, SYS_PROCESS_SPAWN_STACK_SIZE_1M);
    return true;
}

}
