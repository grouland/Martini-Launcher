#include "rede.hpp"

#include <cstdio>
#include <cstdlib>
#include <vector>
#include <curl/curl.h>
#include <net/net.h>
#include <sysmodule/sysmodule.h>
#include "../core/cripto.hpp"
#include "../core/texto.hpp"
#include "sistema.hpp"

namespace martini {
namespace {

volatile bool g_tentou = false, g_pronta = false;

// A rede liga em uma tarefa, para não atrasar a abertura; quem precisar dela antes espera aqui.
bool Pronta() { while(!g_tentou) Dormir(20); return g_pronta; }

// Conexões de Buscar que terminaram bem. Abrir uma conexão segura custa mais ao PS3 que baixar uma capa; a próxima ao
// mesmo servidor continua nela. O cURL descarta sozinho a que o servidor já fechou.
struct Livre { std::string servidor; CURL *c; };
std::vector<Livre> g_livres;
const std::size_t kLivres = 5;
Trava &TravaDasLivres() { static Trava t; return t; }

CURL *Reusar(const std::string &url) {
    Guarda g(TravaDasLivres());
    const std::string s = ServidorDe(url);
    for(std::size_t i = 0; i < g_livres.size(); ++i) if(g_livres[i].servidor == s) { CURL *c = g_livres[i].c; g_livres.erase(g_livres.begin() + i); curl_easy_reset(c); return c; }
    return 0;
}
void Devolver(const std::string &url, CURL *c) {
    CURL *velha = 0;
    {
        Guarda g(TravaDasLivres());
        const Livre l = {ServidorDe(url), c};
        g_livres.push_back(l);
        if(g_livres.size() > kLivres) { velha = g_livres[0].c; g_livres.erase(g_livres.begin()); }
    }
    if(velha) curl_easy_cleanup(velha);
}

CURL *Novo(const std::string &url, bool reusar = false) {
    CURL *c = reusar ? Reusar(url) : 0;
    if(!c) c = curl_easy_init();
    if(!c) return 0;
    static const std::string ca = std::string(kPasta) + "/cacert.pem";
    // A lista oficial de atualizações usa um certificado da própria Sony; a raiz dele está em todo PS3 e vale só para ela.
    const bool sony = ComecaCom(url, "https://a0.ww.np.dl.playstation.net/");
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_USERAGENT, "MartiniLauncher/" MARTINI_VERSAO);
    curl_easy_setopt(c, CURLOPT_CAINFO, sony ? "/dev_flash/data/cert/CA05.cer" : ca.c_str());
    curl_easy_setopt(c, CURLOPT_SSLVERSION, CURL_SSLVERSION_TLSv1_2);
    curl_easy_setopt(c, CURLOPT_PROTOCOLS, CURLPROTO_HTTP | CURLPROTO_HTTPS);
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS, CURLPROTO_HTTP | CURLPROTO_HTTPS);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, sony ? 0L : 1L);
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 10L);
    curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 20L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 1L);   // desiste após 30 s sem receber nada
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 30L);
    curl_easy_setopt(c, CURLOPT_BUFFERSIZE, 128 * 1024L);
    return c;
}

std::string Explicar(CURL *c, CURLcode r) {
    long http = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &http);
    char t[96];
    switch(r) {
        case CURLE_HTTP_RETURNED_ERROR:
            if(http == 404) return "O arquivo não existe mais neste endereço (404).";
            if(http == 401 || http == 403) return "O servidor negou o acesso.";
            snprintf(t, sizeof t, "O servidor respondeu com erro %ld.", http);
            return t;
        case CURLE_COULDNT_RESOLVE_HOST: return "Servidor não encontrado. Confira o endereço e a internet do PS3.";
        case CURLE_COULDNT_CONNECT: return "Não consegui conectar ao servidor.";
        case CURLE_OPERATION_TIMEDOUT: return "O servidor parou de responder.";
        case CURLE_PEER_FAILED_VERIFICATION: return "Certificado recusado. Confira a data e a hora do PS3.";
        default: break;
    }
    snprintf(t, sizeof t, "Falha na conexão (código %d).", int(r));
    return t;
}

struct EmTexto { std::string *s; u32 limite; };
size_t JuntarTexto(void *d, size_t a, size_t b, void *p) {
    EmTexto *t = (EmTexto *)p;
    if(t->s->size() + a * b > t->limite) return 0;
    t->s->append((const char *)d, a * b);
    return a * b;
}

struct EmArquivo {
    Arquivo a; Sha256 *sha; u64 inicio; std::function<bool(u64, u64)> progresso; bool cancelado, disco, marcado;
    std::string marca, info;  // identidade do arquivo no servidor, e onde ela é guardada
    u64 total;                // do cabeçalho "bytes */N"
};
size_t JuntarArquivo(void *d, size_t a, size_t b, void *p) {
    EmArquivo *t = (EmArquivo *)p;
    if(!t->marcado) { t->marcado = true; if(!t->inicio) GravarArquivo(t->info, t->marca); }
    if(!t->a.Gravar(d, a * b)) { t->disco = true; return 0; }
    if(t->sha) t->sha->Juntar(d, a * b);
    return a * b;
}
size_t Cabecalho(char *d, size_t a, size_t b, void *p) {
    EmArquivo *t = (EmArquivo *)p;
    const std::string l = Aparar(std::string(d, a * b)), m = Minusculas(l);
    if(ComecaCom(m, "http/")) t->marca.clear();  // depois de um redirecionamento vale a última resposta
    else if(ComecaCom(m, "etag:") && l.find("W/") == std::string::npos) t->marca = Aparar(l.substr(5));
    else if(ComecaCom(m, "last-modified:") && t->marca.empty()) t->marca = Aparar(l.substr(14));
    else if(ComecaCom(m, "content-range: bytes */")) t->total = strtoull(l.c_str() + 23, 0, 10);
    return a * b;
}
int Andamento(void *p, curl_off_t total, curl_off_t feito, curl_off_t, curl_off_t) {
    EmArquivo *t = (EmArquivo *)p;
    if(t->progresso(t->inicio + feito, total > 0 ? t->inicio + total : 0)) return 0;
    t->cancelado = true;
    return 1;
}

}

void IniciarRede() {
    sysModuleLoad(SYSMODULE_NET);
    const s32 r = netInitialize();
    g_pronta = r >= 0 && curl_global_init(CURL_GLOBAL_ALL) == 0;
    Registrar("rede: %08x, %s", (unsigned)r, g_pronta ? "pronta" : "fora");
    g_tentou = true;
}

bool Buscar(const std::string &url, std::string &corpo, std::string &urlFinal, std::string &erro, u32 limite, int *http) {
    CURL *c = Pronta() ? Novo(url, true) : 0;
    if(!c) { erro = "A rede do PS3 não está disponível."; return false; }
    corpo.clear();
    EmTexto t = {&corpo, limite};
    // Lista e ícone são pequenos: um servidor que só pinga bytes não pode prender a tarefa.
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 120L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 500L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 15L);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, JuntarTexto);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &t);
    const CURLcode r = curl_easy_perform(c);
    char *f = 0;
    curl_easy_getinfo(c, CURLINFO_EFFECTIVE_URL, &f);
    urlFinal = f ? f : url;
    long codigo = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &codigo);
    if(http) *http = int(codigo);
    if(r != CURLE_OK) { erro = r == CURLE_WRITE_ERROR ? "A lista é grande demais." : Explicar(c, r); if(codigo != 404) Registrar("buscar %s: curl %d, http %ld", ServidorDe(url).c_str(), int(r), codigo); }
    // Um 404 também deixa a conexão inteira.
    if(r == CURLE_OK || r == CURLE_HTTP_RETURNED_ERROR) Devolver(url, c); else curl_easy_cleanup(c);
    return r == CURLE_OK;
}

namespace {
struct Pedaco { CURL *c; std::string *d; std::size_t limite; u64 total; };
size_t JuntarPedaco(void *d, size_t a, size_t b, void *p) {
    Pedaco *t = (Pedaco *)p;
    long http = 0;
    curl_easy_getinfo(t->c, CURLINFO_RESPONSE_CODE, &http);
    // 200: o servidor ignorou o pedido parcial e mandaria o arquivo inteiro.
    if(http != 206 || t->d->size() + a * b > t->limite) return 0;
    t->d->append((const char *)d, a * b);
    return a * b;
}
size_t CabecalhoDoPedaco(char *d, size_t a, size_t b, void *p) {
    const std::string l = Minusculas(std::string(d, a * b));
    const std::size_t barra = l.find('/');
    if(ComecaCom(l, "content-range:") && barra != std::string::npos) ((Pedaco *)p)->total = strtoull(l.c_str() + barra + 1, 0, 10);
    return a * b;
}
const std::size_t kBlocoRemoto = 64 * 1024;
const u64 kLimiteRemoto = 12 * 1024 * 1024;
}

LeitorRemoto::LeitorRemoto(const std::string &url) : c_(Pronta() ? Novo(url) : 0), tam_(0), gasto_(0) {
    if(!c_) return;
    curl_easy_setopt((CURL *)c_, CURLOPT_TIMEOUT, 60L);
    curl_easy_setopt((CURL *)c_, CURLOPT_LOW_SPEED_LIMIT, 500L);
    curl_easy_setopt((CURL *)c_, CURLOPT_LOW_SPEED_TIME, 15L);
}
LeitorRemoto::~LeitorRemoto() { if(c_) curl_easy_cleanup((CURL *)c_); }

bool LeitorRemoto::Pedir(u64 pos, std::size_t n, std::string &d) {
    if(!c_ || (gasto_ += n) > kLimiteRemoto) return false;
    CURL *c = (CURL *)c_;
    char faixa[48];
    snprintf(faixa, sizeof faixa, "%llu-%llu", (unsigned long long)pos, (unsigned long long)(pos + n - 1));
    d.clear();
    Pedaco t = {c, &d, n, 0};
    curl_easy_setopt(c, CURLOPT_RANGE, faixa);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, JuntarPedaco);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &t);
    curl_easy_setopt(c, CURLOPT_HEADERFUNCTION, CabecalhoDoPedaco);
    curl_easy_setopt(c, CURLOPT_HEADERDATA, &t);
    if(curl_easy_perform(c) != CURLE_OK) { curl_easy_cleanup(c); c_ = 0; return false; }
    if(!tam_) {
        tam_ = t.total;
        // Os próximos pedidos vão direto ao endereço final, sem repetir os redirecionamentos.
        char *f = 0;
        curl_easy_getinfo(c, CURLINFO_EFFECTIVE_URL, &f);
        const std::string fim = f ? f : "";
        if(!fim.empty()) curl_easy_setopt(c, CURLOPT_URL, fim.c_str());
    }
    return !d.empty();
}

std::uint64_t LeitorRemoto::Tamanho() {
    std::uint8_t b[1];
    if(!tam_) Ler(0, b, 1);
    return tam_;
}

bool LeitorRemoto::Ler(std::uint64_t pos, void *destino, std::size_t n) {
    char *d = (char *)destino;
    if(n > 2 * kBlocoRemoto) {
        std::string s;
        if(!Pedir(pos, n, s) || s.size() != n) return false;
        s.copy(d, n);
        return true;
    }
    while(n) {
        const u64 b = pos / kBlocoRemoto;
        const std::size_t dentro = std::size_t(pos % kBlocoRemoto);
        std::map<u64, std::string>::iterator i = blocos_.find(b);
        if(i == blocos_.end()) {
            std::string s;
            if(!Pedir(b * kBlocoRemoto, kBlocoRemoto, s)) return false;
            if(blocos_.size() >= 24) blocos_.erase(blocos_.begin());
            i = blocos_.insert(std::make_pair(b, s)).first;
        }
        if(i->second.size() <= dentro) return false;
        const std::size_t k = n < i->second.size() - dentro ? n : i->second.size() - dentro;
        i->second.copy(d, k, dentro);
        d += k; pos += k; n -= k;
    }
    return true;
}

std::string CaminhoDeEspera(const std::string &url) {
    // O nome vem do endereço: dois arquivos de mesmo nome, de lojas diferentes, não podem
    // continuar um sobre o pedaço do outro.
    Sha256 id;
    id.Juntar(url.data(), url.size());
    return std::string(kPastaParciais) + "/" + id.Fechar().substr(0, 16);
}

bool Baixar(const std::string &url, const std::string &destino, const std::string &sha256, std::function<bool(u64, u64)> progresso, std::string &erro) {
    const std::string parcial = CaminhoDeEspera(url) + ".parcial", info = parcial + ".info";
    CriarPastas(kPastaParciais);
    for(int tentativa = 0; tentativa < 2; ++tentativa) {
        CURL *c = Pronta() ? Novo(url) : 0;
        if(!c) { erro = "A rede do PS3 não está disponível."; return false; }
        EmArquivo t;
        Sha256 sha;
        t.cancelado = t.disco = false;
        t.progresso = progresso;
        t.sha = sha256.empty() ? 0 : &sha;
        t.marcado = false;
        t.total = 0;
        t.info = info;
        // Só continua se der para provar que o arquivo no servidor ainda é o mesmo.
        std::string marca;
        if(Existe(parcial) && (!LerGravado(info, marca) || marca.empty())) ApagarTudo(parcial);
        t.inicio = TamanhoDe(parcial);
        curl_slist *cab = t.inicio ? curl_slist_append(0, ("If-Range: " + marca).c_str()) : 0;
        if(t.sha && t.inicio) {  // a soma precisa do começo do arquivo também
            Arquivo a;
            std::string b(256 * 1024, '\0');
            bool ok = a.AbrirLeitura(parcial);
            for(u64 p = 0; ok && p < t.inicio; p += b.size()) {
                const std::size_t n = std::size_t(t.inicio - p < b.size() ? t.inicio - p : b.size());
                ok = a.Ler(p, &b[0], n);
                if(ok) sha.Juntar(b.data(), n);
            }
        }
        if(!t.a.AbrirEscrita(parcial, true)) { curl_easy_cleanup(c); curl_slist_free_all(cab); erro = "Não consegui criar o arquivo no disco."; return false; }
        curl_easy_setopt(c, CURLOPT_RESUME_FROM_LARGE, (curl_off_t)t.inicio);
        curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, JuntarArquivo);
        curl_easy_setopt(c, CURLOPT_WRITEDATA, &t);
        curl_easy_setopt(c, CURLOPT_HTTPHEADER, cab);
        curl_easy_setopt(c, CURLOPT_HEADERFUNCTION, Cabecalho);
        curl_easy_setopt(c, CURLOPT_HEADERDATA, &t);
        curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, Andamento);
        curl_easy_setopt(c, CURLOPT_XFERINFODATA, &t);
        curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
        const CURLcode r = curl_easy_perform(c);
        long http = 0;
        curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &http);
        const bool fechou = t.a.Fechar();
        const std::string motivo = r == CURLE_OK ? "" : Explicar(c, r);
        curl_easy_cleanup(c);
        curl_slist_free_all(cab);
        Registrar("baixar de %s: curl %d, http %ld, a partir de %llu", ServidorDe(url).c_str(), int(r), http, (unsigned long long)t.inicio);
        // 416 numa retomada: ou já estava completo, ou o arquivo mudou. O cURL trata os dois como sucesso.
        const bool completo = !t.inicio || http == 206 || (http == 416 && t.total == t.inicio);
        if(r == CURLE_OK && fechou && completo) {
            ApagarTudo(info);
            if(t.sha && sha.Fechar() != sha256) { ApagarTudo(parcial); erro = "O arquivo veio diferente do anunciado. Tente de novo."; return false; }
            ApagarTudo(destino);
            if(Renomear(parcial, destino)) return true;
            erro = "Não consegui concluir o arquivo no disco.";
            return false;
        }
        if(t.cancelado) { ApagarTudo(parcial); ApagarTudo(info); erro = "Cancelado."; return false; }
        if(t.disco) { erro = "Falha ao gravar. Confira o espaço livre."; return false; }
        // O arquivo mudou, ou o servidor não sabe continuar: começa do zero, uma vez.
        if(t.inicio && (r == CURLE_OK || r == CURLE_RANGE_ERROR || http == 416)) { ApagarTudo(parcial); continue; }
        erro = motivo;
        return false;
    }
    erro = "O servidor recusou o download.";
    return false;
}

}
