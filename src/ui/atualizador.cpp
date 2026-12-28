#include "atualizador.hpp"

#include <algorithm>
#include <new>
#include <vector>
#include "../core/cripto.hpp"
#include "../core/json.hpp"
#include "../core/texto.hpp"
#include "../ps3/console.hpp"
#include "../ps3/rede.hpp"
#include "servicos.hpp"

namespace martini {
namespace {

const char kReleases[] = "https://api.github.com/repos/grouland/Martini-Launcher/releases?per_page=30";
const char kOrigem[] = "https://github.com/grouland/Martini-Launcher/releases/download/";

enum Ordem { Nenhuma, Procurar, Baixar_, Trocar_ };
Trava *g_t = 0;
Atualizacao g_a;
Ordem g_ordem = Nenhuma;
bool g_quieta = false;             // procura da abertura: sem rede, não incomoda
bool g_agora = false;              // a pessoa mandou atualizar: baixou, troca
volatile bool g_cancelar = false;
struct Aviso { std::string titulo, texto; bool erro; };
std::vector<Aviso> g_avisos;

std::string Local(const char *n) { return std::string(kPasta) + "/" + n; }
std::string Pacote() { return Local("atualizacao.pkg"); }
std::string Marca() { return Local("atualizacao.json"); }      // o pacote está completo e espera a próxima abertura
std::string Resultado() { return Local("atualizado.txt"); }    // a versão que deveria estar rodando agora

void Descartar() { ApagarTudo(Marca()); ApagarTudo(Marca() + ".novo"); ApagarTudo(Pacote()); }

std::string EnderecoDeTeste() {
    std::string s;
#ifdef MARTINI_TESTE
    if(LerArquivo(Local("teste_atualizacao.txt"), s)) return Aparar(s);
#endif
    return s;
}

// Daqui até IniciarAtualizador: só a tarefa chama, sem a trava na mão.
void Passar(Fase f) { Guarda g(*g_t); g_a.fase = f; }
void Falhar(const std::string &erro) {
    Registrar("atualização: %s", erro.c_str());
    Guarda g(*g_t);
    g_agora = false;
    if(g_quieta) { g_a.fase = g_a.nova.versao.empty() ? FaseParada : FaseDisponivel; return; }
    g_a.fase = FaseFalhou;
    const Aviso a = {"Não consegui atualizar", erro, true};
    g_avisos.push_back(a);
}

void FazerProcura() {
    const bool beta = g_config.versoesBeta;
    const std::string teste = EnderecoDeTeste();
    std::string corpo, fim, erro;
    int http = 0;
    Descartar();
    const bool ok = Buscar(teste.empty() ? kReleases : teste, corpo, fim, erro, 2 * 1024 * 1024, &http);
    Release nova;
    Procura p = ReleaseNenhuma;
    if(ok) p = EscolherRelease(corpo, MARTINI_VERSAO, beta, teste.empty() ? kOrigem : "http://", nova);
    { Guarda g(*g_t); if(g_ordem != Nenhuma) return; }  // trocaram o canal no meio: esta resposta não vale mais
    if(!ok && http != 404) { Falhar(http == 403 || http == 429 ? "O GitHub limitou as consultas desta rede. Tente de novo em uma hora." : erro); return; }
    if(p == ReleaseIlegivel) { Falhar("Não entendi a resposta do GitHub. Tente mais tarde."); return; }
    if(p == ReleaseSemPacote) { Falhar("A versão nova ainda não tem o pacote para baixar. Tente mais tarde."); return; }
    if(p == ReleaseNenhuma && !g_quieta) { Falhar(beta ? "Ainda não há versão publicada." : "Ainda não há versão estável publicada."); return; }
    Registrar("atualização: %s%s", p == ReleaseNova ? "há a " : "nada novo", nova.versao.c_str());
    Guarda g(*g_t);
    g_a.nova = nova;
    g_a.fase = p == ReleaseNova ? FaseDisponivel : FaseEmDia;
    if(p != ReleaseNova) return;
    if(g_config.atualizarSozinho) { g_quieta = true; g_ordem = Baixar_; }
    else if(g_quieta) { const Aviso a = {"", "Martini " + nova.versao + " disponível em Ajustes", false}; g_avisos.push_back(a); }
}

void FazerDownload() {
    Release r;
    { Guarda g(*g_t); r = g_a.nova; g_a.fase = FaseBaixando; g_a.feito = 0; }
    std::string erro;
    if(EspacoLivre() < r.tamanho * 3 + 32 * 1024 * 1024) { Falhar("Falta espaço no disco para atualizar."); return; }
    const bool ok = Baixar(r.url, Pacote(), r.sha256, [](u64 feito, u64) { Guarda g(*g_t); g_a.feito = feito; return !g_cancelar; }, erro);
    if(g_cancelar) {
        Descartar();
        Guarda g(*g_t);
        g_agora = false;
        if(g_ordem == Nenhuma) g_a.fase = FaseDisponivel;
        return;
    }
    if(!ok) { Falhar(erro); return; }
    Json j = Json::NovoObjeto();
    j.Por("versao", r.versao);
    j.Por("sha256", r.sha256);
    j.Por("beta", Json::DeLogico(r.beta));
    GravarArquivo(Marca(), j.Escrever());
    Registrar("atualização: %s baixada", r.versao.c_str());
    Guarda g(*g_t);
    if(g_ordem != Nenhuma) return;
    g_a.fase = g_agora ? FaseTrocando : FasePronta;
    if(g_agora) g_ordem = Trocar_;
    else { const Aviso a = {"", "Martini " + r.versao + " entra na próxima abertura", false}; g_avisos.push_back(a); }
}

bool Conferir(const std::string &soma) {
    Arquivo a;
    if(!a.AbrirLeitura(Pacote())) return false;
    Sha256 s;
    std::string b(256 * 1024, '\0');
    for(u64 p = 0; p < a.Tamanho(); p += b.size()) {
        const std::size_t n = std::size_t(std::min<u64>(b.size(), a.Tamanho() - p));
        if(!a.Ler(p, &b[0], n)) return false;
        s.Juntar(b.data(), n);
    }
    return s.Fechar() == soma;
}

bool Instalar(const std::string &versao, const std::string &soma, std::string &erro) {
    if(!Conferir(soma)) { Descartar(); erro = "O pacote baixado está estragado. Tente de novo."; return false; }
    std::string titulo;
    const ResultadoPkg r = InstalarPkg(Pacote(), [](u64, u64) { return true; }, titulo, erro, true);
    Registrar("atualização: troca para a %s %s", versao.c_str(), r == PkgInstalado ? "feita" : erro.c_str());
    if(r == PkgInstalado) GravarArquivo(Resultado(), versao);
    else if(r == PkgFalhou && CriarPastas("/dev_hdd0/packages")) {
        const std::string fora = "/dev_hdd0/packages/MartiniLauncher.pkg";
        ApagarTudo(fora);
        if(Renomear(Pacote(), fora)) erro += " O pacote ficou em /dev_hdd0/packages: instale pelo Package Manager do PS3.";
    }
    Descartar();
    return r == PkgInstalado;
}

void FazerTroca() {
    Release r;
    { Guarda g(*g_t); r = g_a.nova; }
    if(!PausarInstalacoes(true)) { Guarda g(*g_t); g_agora = false; g_a.fase = FasePronta; const Aviso a = {"Espere a instalação terminar", "A versão " + r.versao + " já foi baixada. Depois da instalação, escolha atualizar de novo.", true}; g_avisos.push_back(a); return; }
    std::string erro;
    if(Instalar(r.versao, r.sha256, erro)) { Passar(FaseFeita); return; }  // as instalações seguem paradas até reabrir
    PausarInstalacoes(false);
    Falhar(erro);
}

void Tarefa() {
    for(;;) {
        Ordem o;
        { Guarda g(*g_t); o = g_ordem; g_ordem = Nenhuma; if(o != Nenhuma) g_cancelar = false; }
        try {
            if(o == Procurar) FazerProcura();
            else if(o == Baixar_) FazerDownload();
            else if(o == Trocar_) FazerTroca();
            else Dormir(100);
        } catch(const std::bad_alloc &) { Falhar("Faltou memória para atualizar."); }
    }
}

// Com a trava na mão.
bool Ocupada() { return g_a.fase == FaseTrocando || g_a.fase == FaseFeita || g_ordem == Trocar_; }
void Pedir(bool quieta) {
    g_quieta = quieta;
    g_agora = false;
    g_cancelar = true;  // o que estiver em curso não serve mais
    g_a.nova = Release();
    g_a.fase = FaseProcurando;
    g_ordem = Procurar;
}

}

Atualizacao AtualizacaoAtual() { Guarda g(*g_t); return g_a; }
bool HaVersaoNova() { Guarda g(*g_t); return !g_a.nova.versao.empty(); }
bool PrecisaReabrir() { Guarda g(*g_t); return g_a.fase == FaseFeita; }
std::string UrlDaAtualizacao() { Guarda g(*g_t); return g_a.nova.url; }

void ProcurarAtualizacao() { Guarda g(*g_t); if(!Ocupada()) Pedir(false); }

void AtualizarAgora() {
    Guarda g(*g_t);
    if(Ocupada() || g_a.nova.versao.empty()) return;
    g_quieta = false;
    g_agora = true;
    if(g_a.fase == FaseBaixando) return;  // já vinha sozinha; ao terminar, troca
    const bool pronta = g_a.fase == FasePronta;
    g_a.fase = pronta ? FaseTrocando : FaseBaixando;
    g_a.feito = 0;
    g_ordem = pronta ? Trocar_ : Baixar_;
}

void CancelarAtualizacao() {
    Guarda g(*g_t);
    if(g_a.fase != FaseBaixando) return;
    if(g_ordem == Baixar_) { g_ordem = Nenhuma; g_a.fase = FaseDisponivel; }  // a tarefa ainda nem começou
    else g_cancelar = true;
}

void MudarVersoesBeta() {
    { Guarda g(*g_t); if(Ocupada()) return; }
    g_config.versoesBeta = !g_config.versoesBeta;
    SalvarConfig();
    ProcurarAtualizacao();
}

void MudarAtualizacaoAutomatica() {
    { Guarda g(*g_t); if(Ocupada()) return; }
    g_config.atualizarSozinho = !g_config.atualizarSozinho;
    SalvarConfig();
    Guarda g(*g_t);
    if(!g_config.atualizarSozinho) return;
    if(g_a.fase == FaseDisponivel || g_a.fase == FaseFalhou) {
        if(g_a.nova.versao.empty()) { Pedir(true); return; }
        g_quieta = true;
        g_a.fase = FaseBaixando;
        g_ordem = Baixar_;
    } else if(g_a.fase == FaseParada) Pedir(true);
}

bool AvisoDaAtualizacao(std::string &titulo, std::string &texto, bool &erro) {
    Guarda g(*g_t);
    if(g_avisos.empty()) return false;
    titulo = g_avisos[0].titulo; texto = g_avisos[0].texto; erro = g_avisos[0].erro;
    g_avisos.erase(g_avisos.begin());
    return true;
}

void Reabrir() {
    Jogo j;
    j.caminho = "/dev_hdd0/game/" MARTINI_ID;
    std::string erro;
    if(!Iniciar(j, erro)) Registrar("reabrir: %s", erro.c_str());
}

bool AplicarPendente() {
    std::string s, erro;
    Json j;
    const bool tem = LerGravado(Marca(), s) && Json::Ler(s, j, erro);
    // A marca sai antes: aconteça o que acontecer, não tenta de novo a cada abertura.
    ApagarTudo(Marca());
    ApagarTudo(Marca() + ".novo");
    const std::string v = j["versao"].Str();
    if(!tem || !g_config.atualizarSozinho || (j["beta"].Log() && !g_config.versoesBeta) || CompararVersoes(v, MARTINI_VERSAO) <= 0) { ApagarTudo(Pacote()); return false; }
    if(Instalar(v, j["sha256"].Str(), erro)) return true;
    const Aviso a = {"Não consegui atualizar", erro, true};
    g_avisos.push_back(a);
    return false;
}

void IniciarAtualizador() {
    g_t = new Trava;
    std::string v;
    if(LerGravado(Resultado(), v)) {
        const bool ok = v == MARTINI_VERSAO;
        const Aviso a = {"", ok ? "Martini atualizado para a versão " + v : "A atualização para a versão " + v + " não entrou", !ok};
        g_avisos.push_back(a);
        ApagarTudo(Resultado());
        ApagarTudo(Resultado() + ".novo");
    }
    Pedir(true);
    CriarTarefa("atualizador", Tarefa);
}

}
