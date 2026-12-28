// Regras do núcleo, sem rede e sem PS3. Uso: nucleo [pacote.pkg ...]
#include <cstdio>
#include <cstring>
#include <map>
#include "../src/core/base.hpp"
#include "../src/core/biblioteca.hpp"
#include "../src/core/catalogo.hpp"
#include "../src/core/cripto.hpp"
#include "../src/core/formatos.hpp"
#include "../src/core/json.hpp"
#include "../src/core/pkg.hpp"
#include "../src/core/residente.hpp"
#include "../src/core/texto.hpp"
#include "../src/core/trofeus.hpp"
#include "../src/core/versao.hpp"

using namespace martini;

static int g_falhas = 0, g_total = 0;
#define CONFERE(c) do { ++g_total; if(!(c)) { ++g_falhas; std::printf("FALHOU %s:%d  %s\n", __FILE__, __LINE__, #c); } } while(0)
static void Igual(const std::string &a, const std::string &b, int linha) {
    ++g_total;
    if(a != b) { ++g_falhas; std::printf("FALHOU linha %d: veio \"%s\", esperava \"%s\"\n", linha, a.c_str(), b.c_str()); }
}
#define IGUAL(a, b) Igual(a, b, __LINE__)

struct Memoria : Leitor {
    std::vector<std::uint8_t> d;
    bool Ler(std::uint64_t p, void *x, std::size_t n) { if(p + n > d.size()) return false; std::memcpy(x, &d[p], n); return true; }
    std::uint64_t Tamanho() { return d.size(); }
};

static std::string Hex(const std::uint8_t *p, int n) { std::string r; char t[3]; for(int i = 0; i < n; ++i) { std::snprintf(t, 3, "%02x", p[i]); r += t; } return r; }

static void Cripto() {
    std::uint8_t k[16], e[16], s[20];
    for(int i = 0; i < 16; ++i) { k[i] = i; e[i] = i * 0x11; }
    Aes128(k).Cifrar(e, s);
    IGUAL(Hex(s, 16), "69c4e0d86a7b0430d8cdb78070b4c55a");  // FIPS 197
    Sha1("abc", 3, s);
    IGUAL(Hex(s, 20), "a9993e364706816aba3e25717850c26c9cd0d89d");
    Sha1("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, s);
    IGUAL(Hex(s, 20), "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
    Sha256 a; a.Juntar("abc", 3);
    IGUAL(a.Fechar(), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    Sha256 m; const std::string mil(1000, 'a');
    for(int i = 0; i < 1000; ++i) m.Juntar(mil.data(), 1000);
    IGUAL(m.Fechar(), "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

static void Texto() {
    IGUAL(ParaBusca("Ação É ÇÃO"), "acao e cao");
    IGUAL(TamanhoLegivel(0), "0 B"); IGUAL(TamanhoLegivel(6590080), "6,3 MB"); IGUAL(TamanhoLegivel(25ull << 30), "25,0 GB");
    IGUAL(DuracaoLegivel(200), "3 min 20 s");
    IGUAL(ResolverUrl("a b.pkg", "http://x.com/loja/index.json"), "http://x.com/loja/a%20b.pkg");
    IGUAL(ResolverUrl("a.pkg", "http://x.com/loja"), "http://x.com/loja/a.pkg");
    IGUAL(ResolverUrl("/a.pkg", "http://x.com:80/loja/i.json"), "http://x.com:80/a.pkg");
    IGUAL(ResolverUrl("//y.com/a", "https://x.com/"), "https://y.com/a");
    IGUAL(ResolverUrl("gdrive:abc", "http://x.com/"), ""); IGUAL(ResolverUrl("file:///etc", "http://x.com/"), "");
    IGUAL(UrlDireta("https://github.com/a/b/blob/main/x.json"), "https://github.com/a/b/raw/main/x.json");
    IGUAL(UrlDireta("https://github.com/a/b/releases/download/v1/x.pkg"), "https://github.com/a/b/releases/download/v1/x.pkg");
    IGUAL(NomeDoArquivo("http://x.com/p/a%20b.pkg?x=1"), "a b.pkg");
    IGUAL(NomeDoArquivo("http://x.com/d?id=3#Jogo [v1].pkg"), "Jogo [v1].pkg");
    IGUAL(NomeDoArquivo("http://x.com/..%2F..%2Fa.pkg"), "a.pkg"); IGUAL(NomeDoArquivo("http://x.com/.."), ""); IGUAL(NomeDoArquivo("http://x.com"), "");
    IGUAL(TituloDoArquivo("Meu_Jogo (USA) [BLUS00000].iso"), "Meu Jogo"); IGUAL(TituloDoArquivo("Disco.iso.0"), "Disco"); IGUAL(TituloDoArquivo("(x).iso"), "(x)");
}

static void JsonECatalogo() {
    Json j; std::string e;
    CONFERE(Json::Ler("{\"a\":[1,-2,\"\\u00e9\\n\"],\"b\":{\"c\":true},}", j, e));
    CONFERE(j["a"].Itens().size() == 3 && j["a"].Itens()[0].Num() == 1); IGUAL(j["a"].Itens()[2].Str(), "é\n"); CONFERE(j["b"]["c"].Log()); CONFERE(j["x"]["y"].Num(7) == 7);
    Json k; CONFERE(Json::Ler(j.Escrever(), k, e)); IGUAL(k.Escrever(), j.Escrever());
    CONFERE(!Json::Ler("{\"a\":\n\n!}", j, e)); CONFERE(e.find("linha 3") != std::string::npos);
    CONFERE(!Json::Ler(std::string(100, '['), j, e)); CONFERE(!Json::Ler("[1", j, e)); CONFERE(!Json::Ler("\"abc", j, e)); CONFERE(!Json::Ler("", j, e));

    std::vector<ItemLoja> v;
    CONFERE(LerCatalogo("{\"files\":[{\"url\":\"b.pkg\",\"name\":\"Beta\",\"size\":10,\"title_id\":\"UP0001-NP0APOLLO_00-0000000000000000\"},\"http://y.com/Alfa.pkg\",\"1f:x\"],\"directories\":[\"mais/\"]}", "https://x.com/i.json", v, e));
    CONFERE(v.size() == 3 && v[0].pasta && v[2].tamanho == 10); IGUAL(v[0].url, "https://x.com/mais/"); IGUAL(v[1].nome, "Alfa"); IGUAL(v[2].url, "https://x.com/b.pkg"); IGUAL(v[2].titulo_id, "NP0APOLLO");
    CONFERE(LerCatalogo("UP0001-NP00PKGI3_00-0000000000000000,1,PKGi,\"baixa, instala\",,http://x.com/p.pkg,1234,\n", "http://x.com/pkgi.txt", v, e));
    CONFERE(v.size() == 1 && v[0].tamanho == 1234); IGUAL(v[0].descricao, "baixa, instala"); IGUAL(v[0].titulo_id, "NP00PKGI3");
    CONFERE(LerCatalogo("# lista\r\nhttp://x.com/a.pkg\r\nhttp://x.com/b.iso\r\n", "http://x.com/l.txt", v, e) && v.size() == 2);
    CONFERE(LerCatalogo("[{\"url\":\"http://x.com/a.pkg\",\"icon\":\"loja/a.png\",\"banner\":\"../../b.png\"}]", "/dev_hdd0/m/l.json", v, e));
    IGUAL(v[0].icone, "/dev_hdd0/m/loja/a.png"); IGUAL(v[0].fundo, "");
    CONFERE(!LerCatalogo("<html>", "http://x.com/", v, e)); CONFERE(!LerCatalogo("", "http://x.com/", v, e)); CONFERE(!LerCatalogo("{\"error\":\"fechada\"}", "http://x.com/", v, e)); IGUAL(e, "fechada");
}

static void Le(std::vector<std::uint8_t> &d, std::size_t p, std::uint32_t v) { for(int i = 0; i < 4; ++i) d[p + i] = v >> (8 * i); }
static std::size_t Registro(std::vector<std::uint8_t> &d, std::size_t p, const char *nome, std::uint32_t setor, std::uint32_t tam, bool pasta) {
    const std::size_t n = std::strlen(nome), t = (33 + n + 1) & ~1u;
    d[p] = t; Le(d, p + 2, setor); Le(d, p + 10, tam); d[p + 25] = pasta ? 2 : 0; d[p + 32] = n; std::memcpy(&d[p + 33], nome, n);
    return p + t;
}

static void Formatos() {
    Memoria m; m.d.resize(30 * 2048);
    std::memcpy(&m.d[16 * 2048 + 1], "CD001", 5); Le(m.d, 16 * 2048 + 158, 20); Le(m.d, 16 * 2048 + 166, 2048);
    std::size_t p = Registro(m.d, 20 * 2048, "PS3_DISC.SFB;1", 25, 5, false); Registro(m.d, p, "PS3_GAME", 21, 2048, true);
    Registro(m.d, 21 * 2048, "PARAM.SFO;1", 22, 99, false);
    ArquivoIso a;
    CONFERE(AcharNaIso(m, "PS3_GAME/PARAM.SFO", a) && a.pos == 22 * 2048 && a.tamanho == 99);
    CONFERE(!AcharNaIso(m, "PS3_GAME/PIC1.PNG", a)); CONFERE(!AcharNaIso(m, "PS3_DISC.SFB/x", a));

    std::vector<std::string> nomes;
    CONFERE(ListarNaIso(m, "PS3_GAME", nomes) && nomes.size() == 1); IGUAL(nomes[0], "PARAM.SFO"); CONFERE(!ListarNaIso(m, "PS3_GAME/TROPDIR", nomes) && nomes.empty()); CONFERE(!ListarNaIso(m, "PS3_DISC.SFB", nomes));
    Memoria cru; cru.d.resize(3 * 2352);
    for(int k = 0; k < 3; ++k) std::memset(&cru.d[k * 2352 + 24], 'a' + k, 2048);
    SetoresCrus sc(cru); char pedaco[2052];
    CONFERE(sc.Tamanho() == 6144 && sc.Ler(2046, pedaco, 2052)); IGUAL(std::string(pedaco, 3), "aab"); CONFERE(pedaco[2049] == 'b' && pedaco[2050] == 'c'); CONFERE(!sc.Ler(6000, pedaco, 2000));

    std::string b; std::vector<Faixa> f;
    LerCue("FILE \"Jogo (USA).bin\" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n  TRACK 02 AUDIO\n    INDEX 00 10:00:00\n    INDEX 01 10:02:05\n", b, f);
    IGUAL(b, "Jogo (USA).bin"); CONFERE(f.size() == 2 && !f[0].audio && f[1].audio && f[1].lba == (602 * 75 + 5));
    CONFERE(!LerCue("FILE \"a.bin\" BINARY\nTRACK 01 MODE2/2352\nINDEX 01 00:00:00\nFILE \"b.bin\" BINARY\nTRACK 02 AUDIO\nINDEX 01 00:02:00\n", b, f)); IGUAL(b, "a.bin");
    CONFERE(LerCue("", b, f)); CONFERE(f.size() == 1 && f[0].lba == 0 && !f[0].audio);
    CONFERE(CodigoDeJogo("BLES01234") && CodigoDeJogo("NPEB00001") && !CodigoDeJogo("NP0APOLLO") && !CodigoDeJogo("MARTINI00"));
    Sfo s; CONFERE(!LerSfo("abc", 3, s));
    std::vector<std::uint8_t> ruim(40, 0xFF); std::memcpy(&ruim[0], "\0PSF", 4); CONFERE(!LerSfo(&ruim[0], 40, s));
}

static void Bib() {
    std::vector<Jogo> v(3); v[0].nome = "Zeta"; v[0].tipo = TipoPs3Iso; v[0].caminho = "/z"; v[1].nome = "Ágata"; v[1].caminho = "/a"; v[2].nome = "beta"; v[2].tipo = TipoPs1; v[2].caminho = "/b";
    Usos u; u["/b"].ultima = 5; u["/z"].ultima = 9; u["/a"].favorito = true;
    std::vector<int> r = Selecionar(v, u, FiltroTodos, "", false); CONFERE(r.size() == 3 && r[0] == 1 && r[1] == 2 && r[2] == 0);
    r = Selecionar(v, u, FiltroTodos, "", true); CONFERE(r[0] == 0 && r[1] == 2 && r[2] == 1);
    r = Selecionar(v, u, FiltroFavoritos, "", false); CONFERE(r.size() == 1 && r[0] == 1);
    r = Selecionar(v, u, FiltroTodos, "aga", false); CONFERE(r.size() == 1); CONFERE(Selecionar(v, u, FiltroPs3, "", false).size() == 1);
    Usos w; LerUsos(EscreverUsos(u), w); CONFERE(w.size() == 3 && w["/z"].ultima == 9 && w["/a"].favorito); LerUsos("lixo", w); CONFERE(w.empty());
    IGUAL(QuandoLegivel(0, 100), "Nunca aberto"); IGUAL(QuandoLegivel(1000, 1000 + 3 * 86400), "Há 3 dias"); IGUAL(QuandoLegivel(500, 100), "Há pouco");
}

static std::string Be(std::uint64_t v, int n) { std::string r; for(int i = n - 1; i >= 0; --i) r += char(v >> (8 * i)); return r; }
static void TrofeusESessoes() {
    Conjunto c;
    const std::string sfm = std::string(64, '\x01') + "<?xml?><trophyconf version=\"1.1\"><npcommid>NPWR00001_00</npcommid><title-name>Jogo &amp; Cia</title-name>"
        "<trophy id=\"000\" hidden=\"no\" ttype=\"P\" pid=\"-1\"><name>Tudo</name><detail>Todos</detail></trophy><trophy id=\"001\" hidden=\"yes\" ttype=\"B\"><name>A</name><detail>x\ny</detail></trophy>"
        "<trophy id=\"002\" ttype=\"S\"><name>B</name></trophy><trophy id=\"003\" ttype=\"G\"/><group id=\"001\"><name>Extra</name></group></trophyconf>";
    CONFERE(LerListaDeTrofeus(sfm, c)); IGUAL(c.nome, "Jogo & Cia"); IGUAL(c.codigo, "NPWR00001_00");
    CONFERE(c.itens.size() == 4 && c.itens[0].grau == Platina && c.itens[1].oculto && c.itens[2].id == 2 && c.itens[3].grau == Ouro); IGUAL(c.itens[1].detalhe, "x y"); IGUAL(c.itens[3].nome, "");
    CONFERE(c.Porcento() == 0 && c.Total() == 4);
    std::string dat = Be(0x818F54AD00010000ull, 8) + Be(2, 4) + std::string(36, 0);
    dat += Be(4, 4) + Be(80, 4) + Be(1, 4) + Be(4, 4) + Be(112, 8) + Be(0, 8) + Be(6, 4) + Be(96, 4) + Be(1, 4) + Be(4, 4) + Be(112, 8) + Be(0, 8);
    for(int i = 0; i < 4; ++i) dat += Be(6, 4) + Be(96, 4) + Be(i, 4) + Be(0, 4) + Be(i, 4) + Be(i == 1 || i == 3, 4) + Be(0, 8) + Be((62135596800ull + 1000 * i) * 1000000, 8) + Be(0, 8) + std::string(64, 0);
    CONFERE(LerTrofeusGanhos(dat, c)); CONFERE(c.Ganhos() == 2 && c.Ganhos(Ouro) == 1 && c.itens[3].quando == 3000 && c.Ultimo() == 3000);
    CONFERE(c.Porcento() == 105 * 100 / 135);
    for(std::size_t n = 0; n < dat.size(); n += 7) { Conjunto d = c; LerTrofeusGanhos(dat.substr(0, n), d); }  // cortado em qualquer ponto não lê fora
    for(std::size_t n = 0; n < sfm.size(); n += 3) { Conjunto d; LerListaDeTrofeus(sfm.substr(0, n), d); }
    CONFERE(!LerTrofeusGanhos("lixo", c)); CONFERE(!LerListaDeTrofeus("<html>", c));

    int outras = 0;
    const std::string m = "/dev_hdd0/m.sprx";
    IGUAL(EditarPlugins("", m, true, outras), m + "\n"); CONFERE(outras == 0);
    const std::string velho = "# nota\r\n/dev_hdd0/a.sprx\r\n" + m + "\r\n/dev_hdd0/b.sprx";
    IGUAL(EditarPlugins(velho, m, true, outras), "# nota\n/dev_hdd0/a.sprx\n/dev_hdd0/b.sprx\n" + m + "\n"); CONFERE(outras == 2);
    IGUAL(EditarPlugins(velho, m, false, outras), "# nota\n/dev_hdd0/a.sprx\n/dev_hdd0/b.sprx\n"); CONFERE(TemPlugin(velho, m) && !TemPlugin("/dev_hdd0/m.sprx2", m) && !TemPlugin("", m));

    Usos u; u["/z"].vezes = 3;
    CONFERE(SomarSessoes("/z\t1000\t3600\nid:BLES00001\t2000\t60\n/z\t500\t60\nlixo\n\t1\t2\n/z\t1\t99999999\n/z\t9", u) == 3);
    CONFERE(u.size() == 2 && u["/z"].segundos == 3660 && u["/z"].ultima == 1000 && u["/z"].vezes == 3 && u["id:BLES00001"].vezes == 1);
    std::vector<Jogo> v(1); v[0].id = "BLES00001"; v[0].caminho = "/g";
    CONFERE(LigarSessoes(v, u) && !LigarSessoes(v, u)); CONFERE(u.count("id:BLES00001") == 0 && u["/g"].segundos == 60 && u["/g"].ultima == 2000);
    Usos w; LerUsos(EscreverUsos(u), w); CONFERE(w["/z"].segundos == 3660);
    IGUAL(TempoDeJogo(0), "Ainda não jogado"); IGUAL(TempoDeJogo(59), "Menos de 1 min"); IGUAL(TempoDeJogo(3599), "59 min"); IGUAL(TempoDeJogo(7200), "2 h"); IGUAL(TempoDeJogo(9000), "2 h 30 min"); IGUAL(TempoDeJogo(400000), "111 h");

    Ficha f;
    const std::string b = "BLES00001\tUm\tEst\tEd\t2007\tAção, Corrida\t2\t18\nBLES00005\tDois\t\tEd\t\t\t1\t\nBLUS30001\tTrês";
    CONFERE(AcharNaBase(b, "BLES00001", f)); IGUAL(f.nome, "Um"); IGUAL(ResumoDaFicha(f), "Ação, Corrida   2007   Est   Até 2 jogadores"); IGUAL(f.idade, "18");
    CONFERE(AcharNaBase(b, "BLES00005", f)); IGUAL(ResumoDaFicha(f), "Ed   1 jogador"); CONFERE(AcharNaBase(b, "BLUS30001", f)); IGUAL(f.nome, "Três"); IGUAL(ResumoDaFicha(f), "");
    CONFERE(!AcharNaBase(b, "BLES00003", f) && !AcharNaBase(b, "AAAA00000", f) && !AcharNaBase(b, "ZZZZ00000", f) && !AcharNaBase("", "BLES00001", f) && !AcharNaBase(b, "BLES", f));
    CONFERE(CapasDoCodigo("BLES00001").find("/EN/BLES00001.jpg\n") != std::string::npos); IGUAL(CapasDoCodigo("NP0APOLLO"), ""); CONFERE(CapasDoCodigo("SCUS-94163").find("SCUS-94163.jpg") != std::string::npos);
    IGUAL(SerieDePs1("BOOT = cdrom:\\SCUS_941.63;1\r\nTCB = 4"), "SCUS-94163"); IGUAL(SerieDePs1("BOOT=cdrom:\\EXE\\SLES_000.01"), "SLES-00001"); IGUAL(SerieDePs1("BOOT = cdrom:\\PSX.EXE;1"), ""); IGUAL(SerieDePs1(""), "");
}

static std::string Rel(const char *tag, bool previa, const char *url = "https://o/", const char *arquivo = "MartiniLauncher.pkg", const char *soma = "sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef") {
    return std::string("{\"tag_name\":\"") + tag + "\",\"prerelease\":" + (previa ? "true" : "false") + ",\"body\":\"## Novo\\r\\n- **Um** `a`\",\"assets\":[{\"name\":\"" + arquivo +
        "\",\"size\":7,\"digest\":\"" + soma + "\",\"browser_download_url\":\"" + url + tag + "\"}]}";
}
static void Versoes() {
    const char *ordem[] = {"0.1.0", "0.2.0-beta.1", "0.2.0-beta.2", "0.2.0-beta.10", "0.2.0", "0.2.1-beta.1", "0.2.1", "0.10.0", "1.0"};
    for(int i = 0; i < 9; ++i) for(int k = 0; k < 9; ++k) { const int c = CompararVersoes(ordem[i], ordem[k]); CONFERE(i < k ? c < 0 : i > k ? c > 0 : c == 0); }
    Release r;
    const auto ve = [&r](const std::string &l, const char *atual, bool beta) { return EscolherRelease("[" + l + "]", atual, beta, "https://o/", r); };
    const std::string l = Rel("v0.2.0", false) + "," + Rel("v0.3.0-beta.2", true) + "," + Rel("v0.3.0-beta.10", true) + "," + Rel("v0.2.1", false);
    CONFERE(ve(l, "0.2.0", false) == ReleaseNova); IGUAL(r.versao, "0.2.1"); CONFERE(!r.beta && r.tamanho == 7); IGUAL(r.url, "https://o/v0.2.1"); IGUAL(r.notas, "Novo\n- Um a"); CONFERE(r.sha256.size() == 64);
    CONFERE(ve(l, "0.2.0", true) == ReleaseNova); IGUAL(r.versao, "0.3.0-beta.10"); CONFERE(r.beta);
    CONFERE(ve(l, "0.3.0-beta.10", true) == ReleaseEmDia && r.versao.empty());
    CONFERE(ve(l, "0.3.0-beta.2", false) == ReleaseEmDia);  // desligou o beta: fica no que tem
    CONFERE(ve(l + "," + Rel("v0.3.0", false), "0.3.0-beta.10", false) == ReleaseNova); IGUAL(r.versao, "0.3.0");
    CONFERE(ve("", "0.2.0", true) == ReleaseNenhuma); CONFERE(ve(Rel("v0.9.0", true), "0.2.0", false) == ReleaseNenhuma);
    CONFERE(ve(Rel("v0.9.0-beta.1", false), "0.2.0", false) == ReleaseNenhuma);  // beta publicado sem a marca
    CONFERE(ve(Rel("v0.9.0", false, "https://mal/"), "0.2.0", false) == ReleaseSemPacote);
    CONFERE(ve(Rel("v0.9.0", false, "https://o/", "outro.zip"), "0.2.0", false) == ReleaseSemPacote);
    CONFERE(ve(Rel("v0.9.0", false, "https://o/", "MartiniLauncher.pkg", ""), "0.2.0", false) == ReleaseSemPacote);
    CONFERE(ve(Rel("v0.9.0", false, "https://mal/") + "," + Rel("v0.3.0", false), "0.2.0", false) == ReleaseNova); IGUAL(r.versao, "0.3.0");
    CONFERE(ve(Rel("x0.9.0", false) + "," + Rel("v../..", false) + "," + Rel("", false), "0.2.0", false) == ReleaseNenhuma);
    CONFERE(EscolherRelease("{\"message\":\"Not Found\"}", "0.2.0", false, "https://o/", r) == ReleaseIlegivel); CONFERE(EscolherRelease("<html>", "0.2.0", false, "https://o/", r) == ReleaseIlegivel);
}

struct Disco : Leitor {
    FILE *f; explicit Disco(const char *n) : f(std::fopen(n, "rb")) {} ~Disco() { if(f) std::fclose(f); }
    bool Ler(std::uint64_t p, void *x, std::size_t n) { return f && !std::fseek(f, long(p), SEEK_SET) && std::fread(x, 1, n, f) == n; }
    std::uint64_t Tamanho() { if(!f) return 0; std::fseek(f, 0, SEEK_END); return std::ftell(f); }
};
struct EmMemoria : DestinoPkg {
    std::map<std::string, std::string> a; std::string atual, ultimo; std::uint64_t feito = 0;
    bool Pasta(const std::string &) { return true; }
    bool Abrir(const std::string &n, std::uint64_t) { atual = ultimo = n; a[n]; return true; }
    bool Gravar(const void *d, std::size_t n) { a[atual].append((const char *)d, n); return true; }
    bool Fechar() { return true; }
    bool Progresso(std::uint64_t f, std::uint64_t) { feito = f; return true; }
};

static void Pacote(const char *n) {
    Disco d(n); Pkg p; std::string e; EmMemoria m; Sfo s;
    const bool ok = p.Abrir(d, e) && p.Extrair(d, m, e);
    ++g_total; if(!ok) { ++g_falhas; std::printf("FALHOU %s: %s\n", n, e.c_str()); return; }
    const std::string &sfo = m.a["PARAM.SFO"];
    CONFERE(LerSfo(sfo.data(), sfo.size(), s)); IGUAL(s["TITLE_ID"], p.Titulo()); IGUAL(m.ultimo, "PARAM.SFO");
    std::string um;
    for(std::size_t i = 0; i < p.Itens().size(); ++i) if(p.Itens()[i].nome == "ICON0.PNG") CONFERE(p.LerItem(d, i, um) && um == m.a["ICON0.PNG"]);
    CONFERE(!um.empty() && !p.LerItem(d, 99999, um));
    CONFERE(m.a["ICON0.PNG"].compare(0, 4, "\x89PNG") == 0); CONFERE(m.a["USRDIR/EBOOT.BIN"].compare(0, 4, std::string("SCE\0", 4)) == 0); CONFERE(m.feito == p.TamanhoDosDados());
    std::printf("%s: %s \"%s\", tipo %u, %u itens, %s\n", n, p.Titulo().c_str(), s["TITLE"].c_str(), p.TipoDeConteudo(), (unsigned)p.Itens().size(), TamanhoLegivel(p.TamanhoDosDados()).c_str());
}

int main(int argc, char **argv) {
    Cripto(); Texto(); JsonECatalogo(); Formatos(); Bib(); TrofeusESessoes(); Versoes();
    for(int i = 1; i < argc; ++i) Pacote(argv[i]);
    std::printf("%d de %d verificações passaram\n", g_total - g_falhas, g_total);
    return g_falhas != 0;
}
