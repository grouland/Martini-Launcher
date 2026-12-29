#include "sistema.hpp"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <sys/file.h>
#include <sysmodule/sysmodule.h>
#include <sys/systime.h>
#include <sys/thread.h>
#include "../core/cripto.hpp"
#include "../core/formatos.hpp"
#include "../core/texto.hpp"

namespace martini {

const char kPasta[] = "/dev_hdd0/game/" MARTINI_ID "/USRDIR";

namespace { Trava *g_registro = 0; }

// O console só carrega sozinho sysutil, gcm, audio, io e spurs. Função de qualquer outra biblioteca, sem isto,
// salta para um endereço inválido e trava com a tela preta. O emulador não acusa.
void IniciarSistema() {
    const s32 r = sysModuleLoad(SYSMODULE_FS);
    if(r != 0) Registrar("biblioteca de disco: %08x", (unsigned)r);
}

void Registrar(const char *formato, ...) {
    char t[600];
    va_list a;
    va_start(a, formato);
    vsnprintf(t, sizeof t - 2, formato, a);
    va_end(a);
    strcat(t, "\n");
    if(!g_registro) g_registro = new Trava;  // a primeira chamada é a do início, antes das tarefas
    Guarda g(*g_registro);
    printf("%s", t);
    static s32 fd = -1;
    static int linhas = 0;
    u64 n;
#ifdef MARTINI_TESTE
    const int modo = SYS_O_APPEND;  // o registro atravessa a reabertura
#else
    const int modo = SYS_O_TRUNC;
#endif
    if(fd < 0 && sysLv2FsOpen((std::string(kPasta) + "/martini.log").c_str(), SYS_O_WRONLY | SYS_O_CREAT | modo, &fd, 0666, 0, 0) != 0) { fd = -1; return; }
    sysLv2FsWrite(fd, t, strlen(t), &n);
    // As linhas da abertura vão ao disco na hora: se o console travar, dizem onde.
    if(linhas < 200) { ++linhas; sysLv2FsFsync(fd); }
}

Trava::Trava() {
    sys_mutex_attr_t a;
    sysMutexAttrInitialize(a);
    sysMutexCreate(&m_, &a);
}
void Trava::Pegar() { sysMutexLock(m_, 0); }
void Trava::Soltar() { sysMutexUnlock(m_); }

namespace {
void Entrar(void *p) {
    std::function<void()> *f = (std::function<void()> *)p;
    (*f)();
    delete f;
    sysThreadExit(0);
}
}

void CriarTarefa(const char *nome, std::function<void()> f, int prioridade) {
    sys_ppu_thread_t id;
    if(sysThreadCreate(&id, Entrar, new std::function<void()>(f), prioridade, 512 * 1024, 0, (char *)nome) != 0) Registrar("tarefa %s não abriu", nome);
}

void Dormir(unsigned ms) { sysUsleep(ms * 1000); }
u64 Agora() { u64 s = 0, n = 0; sysGetCurrentTime(&s, &n); return s; }
u64 Micros() { u64 s = 0, n = 0; sysGetCurrentTime(&s, &n); return s * 1000000 + n / 1000; }
u64 Milis() { u64 s = 0, n = 0; sysGetCurrentTime(&s, &n); return s * 1000 + n / 1000000; }

std::vector<Entrada> Listar(const std::string &pasta) {
    std::vector<Entrada> r;
    s32 fd;
    if(sysLv2FsOpenDir(pasta.c_str(), &fd) != 0) return r;
    sysFSDirent e;
    u64 n = 0;
    while(sysLv2FsReadDir(fd, &e, &n) == 0 && n > 0) {
        if(!strcmp(e.d_name, ".") || !strcmp(e.d_name, "..")) continue;
        Entrada x;
        x.nome = e.d_name;
        x.pasta = e.d_type == 1;
        r.push_back(x);
    }
    sysLv2FsCloseDir(fd);
    return r;
}

bool Existe(const std::string &c) { sysFSStat s; return sysLv2FsStat(c.c_str(), &s) == 0; }
u64 TamanhoDe(const std::string &c) { sysFSStat s; return sysLv2FsStat(c.c_str(), &s) == 0 ? u64(s.st_size) : 0; }

u64 DataDe(const std::string &c) { sysFSStat s; return sysLv2FsStat(c.c_str(), &s) == 0 ? u64(s.st_mtime) : 0; }

bool CriarPastas(const std::string &c) {
    for(std::size_t i = c.find('/', 1); i != std::string::npos; i = c.find('/', i + 1)) sysLv2FsMkdir(c.substr(0, i).c_str(), 0777);
    sysLv2FsMkdir(c.c_str(), 0777);
    return Existe(c);
}

bool ApagarArquivo(const std::string &c) { return ComecaCom(c, "/dev_hdd0/") && c.find("..") == std::string::npos && sysLv2FsUnlink(c.c_str()) == 0; }

bool ApagarTudo(const std::string &c) {
    // Exige /dev_hdd0/<pasta>/<algo>: um caminho vazio ou curto por engano não apaga o disco.
    if(!ComecaCom(c, "/dev_hdd0/") || c.find("..") != std::string::npos) return false;
    const auto b = c.find('/', 10);
    if(b == std::string::npos || b + 1 >= c.size()) return false;
    s32 fd;
    if(sysLv2FsOpenDir(c.c_str(), &fd) != 0) return sysLv2FsUnlink(c.c_str()) == 0;
    sysLv2FsCloseDir(fd);
    bool ok = true;
    for(const Entrada &e : Listar(c)) ok = (e.pasta ? ApagarTudo(c + "/" + e.nome) : sysLv2FsUnlink((c + "/" + e.nome).c_str()) == 0) && ok;
    return sysLv2FsRmdir(c.c_str()) == 0 && ok;
}

bool Renomear(const std::string &de, const std::string &para) { return sysLv2FsRename(de.c_str(), para.c_str()) == 0; }

bool LerArquivo(const std::string &c, std::string &saida, u64 limite) {
    Arquivo a;
    if(!a.AbrirLeitura(c) || a.Tamanho() > limite) return false;
    saida.resize(a.Tamanho());
    return saida.empty() || a.Ler(0, &saida[0], saida.size());
}

// O arquivo antigo sai antes de o novo assumir o nome: se faltou luz entre os dois, vale o ".novo", já completo.
bool LerGravado(const std::string &c, std::string &saida) { return LerArquivo(Existe(c) ? c : c + ".novo", saida); }

bool GravarArquivo(const std::string &c, const std::string &dados) {
    const std::string novo = c + ".novo";
    Arquivo a;
    if(!a.AbrirEscrita(novo, false) || !a.Gravar(dados.data(), dados.size()) || !a.Fechar()) return false;
    sysLv2FsUnlink(c.c_str());
    return Renomear(novo, c);
}

u64 EspacoLivre() {
    u32 bloco = 0;
    u64 livres = 0;
    return sysFsGetFreeSize("/dev_hdd0", &bloco, &livres) == 0 ? u64(bloco) * livres : 0;
}

std::string SomaDoArquivo(const std::string &c) {
    Arquivo a;
    if(!a.AbrirLeitura(c)) return "";
    Sha256 s;
    std::string b(256 * 1024, '\0');
    for(u64 p = 0; p < a.Tamanho(); p += b.size()) {
        const std::size_t n = std::size_t(a.Tamanho() - p < b.size() ? a.Tamanho() - p : b.size());
        if(!a.Ler(p, &b[0], n)) return "";
        s.Juntar(b.data(), n);
    }
    return s.Fechar();
}

std::string SomaDoPacoteOficial(const std::string &c) {
    Arquivo a;
    if(!a.AbrirLeitura(c) || a.Tamanho() <= 32) return "";
    const u64 fim = a.Tamanho() - 32;
    SomaSha1 s;
    std::string b(256 * 1024, '\0');
    for(u64 p = 0; p < fim; p += b.size()) {
        const std::size_t n = std::size_t(fim - p < b.size() ? fim - p : b.size());
        if(!a.Ler(p, &b[0], n)) return "";
        s.Juntar(b.data(), n);
    }
    return s.Fechar();
}

bool Arquivo::AbrirLeitura(const std::string &c) {
    Fechar();
    if(sysLv2FsOpen(c.c_str(), SYS_O_RDONLY, &fd_, 0, 0, 0) != 0) { fd_ = -1; return false; }
    sysFSStat s;
    tam_ = sysLv2FsFStat(fd_, &s) == 0 ? u64(s.st_size) : 0;
    return true;
}

bool Arquivo::AbrirEscrita(const std::string &c, bool continuar) {
    Fechar();
    if(sysLv2FsOpen(c.c_str(), SYS_O_WRONLY | SYS_O_CREAT | (continuar ? 0 : SYS_O_TRUNC), &fd_, 0666, 0, 0) != 0) { fd_ = -1; return false; }
    tam_ = 0;
    if(continuar) sysLv2FsLSeek64(fd_, 0, 2, &tam_);
    sysLv2FsChmod(c.c_str(), 0666);
    return true;
}

bool Arquivo::Ler(std::uint64_t pos, void *d, std::size_t n) {
    u64 x = 0, lidos = 0;
    if(fd_ < 0 || sysLv2FsLSeek64(fd_, pos, 0, &x) != 0) return false;
    return sysLv2FsRead(fd_, d, n, &lidos) == 0 && lidos == n;
}

bool Arquivo::Gravar(const void *d, std::size_t n) {
    u64 g = 0;
    if(fd_ < 0) return false;
    if(n && (sysLv2FsWrite(fd_, d, n, &g) != 0 || g != n)) return false;
    tam_ += n;
    return true;
}

bool Arquivo::Fechar() {
    if(fd_ < 0) return true;
    const bool ok = sysLv2FsClose(fd_) == 0;
    fd_ = -1;
    return ok;
}

std::vector<std::string> ArquivoDividido::Partes(const std::string &c) {
    std::vector<std::string> r;
    if(!TerminaCom(c, ".iso.0")) { r.push_back(c); return r; }
    for(int i = 0; i < 32; ++i) {
        char n[8];
        snprintf(n, sizeof n, "%d", i);
        const std::string p = c.substr(0, c.size() - 1) + n;
        if(!Existe(p)) break;
        r.push_back(p);
    }
    return r;
}
ArquivoDividido::~ArquivoDividido() { for(Arquivo *a : partes_) delete a; }
bool ArquivoDividido::Abrir(const std::string &c) {
    for(const std::string &p : Partes(c)) {
        partes_.push_back(new Arquivo);
        if(!partes_.back()->AbrirLeitura(p)) return false;
    }
    return !partes_.empty();
}
std::uint64_t ArquivoDividido::Tamanho() { u64 t = 0; for(Arquivo *a : partes_) t += a->Tamanho(); return t; }
bool ArquivoDividido::Ler(std::uint64_t pos, void *d, std::size_t n) {
    for(Arquivo *a : partes_) {
        const u64 t = a->Tamanho();
        if(pos >= t) { pos -= t; continue; }
        const std::size_t k = std::size_t(n < t - pos ? n : t - pos);
        if(!a->Ler(pos, d, k)) return false;
        d = (char *)d + k;
        n -= k;
        pos = 0;
        if(!n) return true;
    }
    return n == 0;
}

namespace {
struct NoDisco : DestinoPkg {
    std::string raiz;
    std::function<bool(u64, u64)> progresso;
    Arquivo a;
    bool Pasta(const std::string &n) { return CriarPastas(raiz + "/" + n); }
    bool Abrir(const std::string &n, std::uint64_t) {
        const auto b = n.rfind('/');
        if(b != std::string::npos && !Existe(raiz + "/" + n.substr(0, b))) CriarPastas(raiz + "/" + n.substr(0, b));
        return a.AbrirEscrita(raiz + "/" + n, false);
    }
    bool Gravar(const void *d, std::size_t n) { return a.Gravar(d, n); }
    bool Fechar() { return a.Fechar(); }
    bool Progresso(std::uint64_t f, std::uint64_t t) { return progresso(f, t); }
};
}

namespace {
volatile bool g_trocando = false;

// O antigo só é apagado com o novo no lugar; se o novo não entra, o antigo volta.
bool PorNoLugar(const std::string &novo, const std::string &c) {
    const std::string velho = c + ".velho";
    sysLv2FsUnlink(velho.c_str());
    const bool tinha = Renomear(c, velho);
    if(!Renomear(novo, c)) { if(tinha) Renomear(velho, c); return false; }
    if(tinha) sysLv2FsUnlink(velho.c_str());
    return true;
}

// Passa os arquivos novos para cima do título instalado. PARAM.SFO fica por último: até lá, a
// versão mostrada é a antiga.
bool Trocar(const std::string &de, const std::string &para, bool raiz) {
    if(!CriarPastas(para)) return false;
    bool sfo = false;
    for(const Entrada &e : Listar(de)) {
        const std::string a = de + "/" + e.nome, b = para + "/" + e.nome;
        if(e.pasta) { if(!Trocar(a, b, false)) return false; continue; }
        if(raiz && e.nome == "PARAM.SFO") { sfo = true; continue; }
        if(!PorNoLugar(a, b)) return false;
    }
    return !sfo || PorNoLugar(de + "/PARAM.SFO", para + "/PARAM.SFO");
}
}

bool TrocandoArquivos() { return g_trocando; }

Conferencia ConferirPacote(const std::string &pkg, std::string &titulo, std::string &erro, bool soLer) {
    Arquivo a;
    Pkg p;
    if(!a.AbrirLeitura(pkg)) { erro = "Não consegui abrir o pacote."; return PacoteSemComoSaber; }
    if(!p.Abrir(a, erro)) return PacoteInvalido;
    titulo = p.Titulo();
    if(soLer) return PacoteEntrou;
    std::size_t ha = 0, todos = 0;
    // As fichas não contam: o PS3 converte cada PARAM*.HIP em .HIS, e um complemento não troca a do jogo.
    for(const ItemPkg &i : p.Itens()) if(!i.pasta && i.nome.compare(0, 5, "PARAM")) { ++todos; const std::string c = "/dev_hdd0/game/" + titulo + "/" + i.nome; ha += Existe(c) && TamanhoDe(c) == i.tamanho; }
    Registrar("pacote de %s: %d de %d arquivos no lugar, tipo %u", titulo.c_str(), int(ha), int(todos), (unsigned)p.TipoDeConteudo());
    if(todos && ha == todos) return PacoteEntrou;
    // Jogo, dados de jogo e clássico de PS1 vão sempre para a pasta do título; tema, avatar e licença, não. Parte no lugar pode ser da versão anterior.
    return !ha && p.TipoDeConteudo() >= 4 && p.TipoDeConteudo() <= 6 ? PacoteNaoEntrou : PacoteSemComoSaber;
}

ResultadoPkg InstalarPkg(const std::string &pkg, std::function<bool(u64, u64)> progresso, std::string &titulo, std::string &erro, bool proprio) {
    Arquivo a;
    Pkg p;
    if(!a.AbrirLeitura(pkg)) { erro = "Não consegui abrir o pacote."; return PkgFalhou; }
    if(!p.Abrir(a, erro)) return PkgInvalido;
    titulo = p.Titulo();
    if(proprio && titulo != MARTINI_ID) { erro = "O pacote baixado não é do Martini."; return PkgInvalido; }
    if(!proprio && (p.TipoDeConteudo() == 9 || titulo == MARTINI_ID)) return PkgPeloMenu;  // tema, ou o próprio Martini
    if(EspacoLivre() < p.TamanhoDosDados() + 32 * 1024 * 1024) { erro = "Falta espaço. São precisos " + TamanhoLegivel(p.TamanhoDosDados()) + "."; return PkgFalhou; }
    // Sempre montado numa pasta à parte: cancelar, falhar ou desligar no meio não toca no que já está instalado.
    const std::string final = "/dev_hdd0/game/" + titulo, nova = "/dev_hdd0/game/_MARTINI_";
    if(Existe(nova)) ApagarTudo(nova);
    if(!CriarPastas(nova)) { erro = "Não consegui criar a pasta do título."; return PkgFalhou; }
    NoDisco d;
    d.raiz = nova;
    d.progresso = progresso;
    bool ok = p.Extrair(a, d, erro);
    if(ok) {
        g_trocando = true;
        // Um complemento traz a própria ficha: no lugar da do jogo, ele sumiria do menu do PS3.
        std::string velha, nova_;
        Sfo v, n;
        if(LerArquivo(final + "/PARAM.SFO", velha, 64 * 1024) && LerArquivo(nova + "/PARAM.SFO", nova_, 64 * 1024) && LerSfo(velha.data(), velha.size(), v) && LerSfo(nova_.data(), nova_.size(), n) && FicaAFicha(v, n)) ApagarTudo(nova + "/PARAM.SFO");
        ok = Existe(final) ? Trocar(nova, final, true) : Renomear(nova, final);
        g_trocando = false;
        if(!ok) erro = "Não consegui concluir a instalação. Tente de novo.";
    }
    if(Existe(nova)) ApagarTudo(nova);
    return ok ? PkgInstalado : PkgFalhou;
}

}
