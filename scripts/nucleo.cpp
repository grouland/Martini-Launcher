// Regras do núcleo, sem rede e sem PS3. Uso: nucleo [pacote.pkg ...]
#include <cstdio>
#include <cstring>
#include <map>
#include "../src/core/acervo.hpp"
#include "../src/core/base.hpp"
#include "../src/core/biblioteca.hpp"
#include "../src/core/catalogo.hpp"
#include "../src/core/cripto.hpp"
#include "../src/core/formatos.hpp"
#include "../src/core/json.hpp"
#include "../src/core/opcoes.hpp"
#include "../src/core/pkg.hpp"
#include "../src/core/residente.hpp"
#include "../src/core/webman.hpp"
#include "../src/core/som.hpp"
#include "../src/core/zip.hpp"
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
    SomaSha1 u;
    for(int i = 0; i < 1000000; i += 1000 + i % 7) u.Juntar(std::string(1000 + i % 7, 'a').data(), std::min(1000 + i % 7, 1000000 - i));
    IGUAL(u.Fechar(), "34aa973cd4c4daa4f61eeb2bdbad27316534016f");  // FIPS 180, um milhão de letras "a"
    const auto ficha = [](const char *c, const char *ver) { Sfo x; if(*c) x["CATEGORY"] = c; if(*ver) x["APP_VER"] = ver; return x; };
    // Licença no cabeçalho do programa, com as medidas de um EBOOT de verdade.
    const auto eboot = [](char licenca, const char *conteudo) {
        std::string d(0x400, '\0');
        d.replace(0, 3, "SCE");
        d[0x5E] = 2; d[0x66] = 1;                       // informações em 0x200, com 0x100 bytes
        d[0x203] = 1; d[0x207] = 0x30; d[0x233] = 2; d[0x237] = 0x40; d[0x273] = 3; d[0x277] = char(0x90);
        d.replace(0x280, 3, "NPD"); d[0x28B] = licenca; d.replace(0x290, std::strlen(conteudo), conteudo);
        return d;
    };
    std::string cont;
    CONFERE(LicencaDoPrograma(eboot(2, "EP9000-NPEA00279_00-ICO0000000000001"), cont) == 2 && ExigeLicenca(2)); IGUAL(cont, "EP9000-NPEA00279_00-ICO0000000000001");
    CONFERE(LicencaDoPrograma(eboot(3, "UP0001-NP0APOLLO_00-0000000000000000"), cont) == 3 && !ExigeLicenca(3));
    CONFERE(LicencaDoPrograma(eboot(9, "x"), cont) == 0 && LicencaDoPrograma("", cont) == 0 && LicencaDoPrograma(std::string("SCE\0", 4) + std::string(200, '\xff'), cont) == 0);
    for(std::size_t i = 0; i < 0x400; i += 7) LicencaDoPrograma(eboot(2, "x").substr(0, i), cont);  // cortado não lê fora
    {
        const std::set<std::string> quais = {"NPEB90001", "NP0APOLLO", "NPUB31218"};
        std::set<std::string> achados;
        const std::string banco = std::string("\0\x09", 2) + "0\x17\x98NPEB90001" + std::string(4, '\0') + "npub31218" + std::string(1, '\0') + "NP0APOLLOX" + std::string(1, '\0') + "NPUB31218";
        TitulosNoBanco(banco, quais, achados);
        CONFERE(achados.size() == 1 && achados.count("NPEB90001"));  // minúsculas, nome maior e texto sem fim não valem
        TitulosNoBanco("", quais, achados); TitulosNoBanco(std::string(20, '\0'), quais, achados);
        CONFERE(achados.size() == 1);
    }
    CONFERE(FicaAFicha(ficha("HG", "01.00"), ficha("GD", "")) && !FicaAFicha(ficha("HG", "01.00"), ficha("HG", "01.02")) && FicaAFicha(ficha("DG", "01.00"), ficha("GD", "01.01")) && !FicaAFicha(ficha("", ""), ficha("GD", "")));
    CONFERE(FicaAFicha(ficha("GD", "01.02"), ficha("GD", "")) && FicaAFicha(ficha("GD", "01.10"), ficha("GD", "01.02")) && !FicaAFicha(ficha("GD", "01.02"), ficha("GD", "01.03")) && !FicaAFicha(ficha("GD", ""), ficha("GD", "")));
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
    CONFERE(LerCatalogo("UP0001-NP00PKGI3_00-0000000000000000\t1\tPKGi TSV\ttexto\t\thttps://x.com/p.pkg\t42\t\n", "https://x.com/pkgi.tsv", v, e));
    CONFERE(v.size() == 1 && v[0].tamanho == 42); IGUAL(v[0].nome, "PKGi TSV"); IGUAL(v[0].categoria, "");
    // NoPayStation: o cabeçalho decide as colunas; RAP nunca vira descrição, soma ou URL.
    const std::string cabNps = "Title ID\tRegion\tName\tPKG direct link\tRAP\tContent ID\tLast Modification Date\tDownload .RAP file\tFile Size\tSHA256\r\n";
    const std::string somaNps(64, 'A');
    const std::string linhaNps = "AAAA00001\tUS\tAlfa\thttps://x.com/alfa.pkg\tignorar-rap\tUP0001-AAAA00001_00-0000000000000000\t2024-02-29\thttps://x.com/ignorar.rap\t123456789012\t" + somaNps + "\r\n";
    CONFERE(LerCatalogo("\xEF\xBB\xBF" + cabNps + linhaNps +
        "BBBB00001\tUS\tAusente\tMISSING\t\thttps://x.com/nao-e-coluna-pkgi.pkg\r\n"
        "CCCC00001\tUS\tSem URL\t\r\ncurta\r\nhttps://x.com/linha-solta.pkg\r\n", "https://nopaystation.com/tsv/PS3_GAMES.tsv", v, e));
    CONFERE(v.size() == 1); if(v.size() != 1) return;
    IGUAL(v[0].nome, "Alfa"); IGUAL(v[0].url, "https://x.com/alfa.pkg"); IGUAL(v[0].titulo_id, "AAAA00001");
    CONFERE(v[0].tamanho == 123456789012ull); IGUAL(v[0].sha256, std::string(64, 'a')); IGUAL(v[0].data, "2024-02-29");
    IGUAL(v[0].categoria, "Jogos"); IGUAL(v[0].sistema, "PS3"); IGUAL(v[0].descricao, "");
    CONFERE(LerCatalogo(cabNps + linhaNps, "/dev_hdd0/game/MARTINI00/USRDIR/interno/nps-jogos.tsv", v, e));
    CONFERE(v.size() == 1 && v[0].categoria == "Jogos" && v[0].sistema == "PS3");
    CONFERE(LerCatalogo(cabNps + linhaNps, "https://x.com/PS3_DLCS.tsv", v, e));
    CONFERE(v.size() == 1 && v[0].categoria.empty() && v[0].sistema.empty());
    // Tabs de campos vazios nas duas pontas não podem deslocar as colunas.
    CONFERE(LerCatalogo(cabNps + "\tUS\tSem codigo\thttps://x.com/vazio.pkg\t\tUP0001-VVVV00001_00-0000000000000000\t\t\t\t\r\n", "https://x.com/PS3_GAMES.tsv", v, e));
    CONFERE(v.size() == 1 && v[0].titulo_id == "VVVV00001" && v[0].nome == "Sem codigo" && !v[0].tamanho && v[0].sha256.empty());
    // Aspas no meio de um campo cru são texto, como no catálogo oficial.
    const std::string aspasNps = cabNps + "QQQQ00001\tUS\tTeste 10\" extra\thttps://x.com/q.pkg\tnao-gravar\t\t\turl-de-licenca\t42\t\n";
    CONFERE(LerCatalogo(aspasNps, "https://x.com/PS3_DLCS.tsv", v, e));
    CONFERE(v.size() == 1 && v[0].nome == "Teste 10\" extra" && v[0].url == "https://x.com/q.pkg" && v[0].tamanho == 42);
    CONFERE(LerCatalogo("UP0001-NP00PKGI3_00-0000000000000000,1,\"Teste \"\"aspas\"\", nome\",\"texto, separado\",,https://x.com/p.pkg,42,\n", "https://x.com/pkgi.txt", v, e));
    CONFERE(v.size() == 1 && v[0].nome == "Teste \"aspas\", nome" && v[0].descricao == "texto, separado");
    std::string semLicencas;
    CONFERE(CatalogoSemLicencas(aspasNps, semLicencas));
    CONFERE(semLicencas.find("nao-gravar") == std::string::npos && semLicencas.find("url-de-licenca") == std::string::npos);
    CONFERE(LerCatalogo(semLicencas, "https://x.com/PS3_DLCS.tsv", v, e));
    CONFERE(v.size() == 1 && v[0].nome == "Teste 10\" extra" && v[0].tamanho == 42);
    // Remover a primeira/última coluna preserva tabs vazios, aspas escapadas e CRLF.
    const std::string tsvLicencas = "\xEF\xBB\xBF# cabecalho\r\n RaP \tTitle ID\tName\tPKG direct link\tSHA256\t Download .RaP File \r\n"
        "nao-gravar\t\t\"Alfa\t\"\"aspas\"\"\"\thttps://x.com/alfa.pkg\t\turl-de-licenca\r\n";
    const std::string tsvEsperado = "\xEF\xBB\xBF# cabecalho\r\nTitle ID\tName\tPKG direct link\tSHA256\r\n"
        "\t\"Alfa\t\"\"aspas\"\"\"\thttps://x.com/alfa.pkg\t\r\n";
    CONFERE(CatalogoSemLicencas(tsvLicencas, semLicencas)); IGUAL(semLicencas, tsvEsperado);
    CONFERE(LerCatalogo(semLicencas, "https://x.com/PS3_GAMES.tsv", v, e));
    CONFERE(v.size() == 1 && v[0].nome == "Alfa\t\"aspas\"" && v[0].titulo_id.empty() && v[0].sha256.empty());
    std::string deNovo;
    CONFERE(CatalogoSemLicencas(semLicencas, deNovo)); IGUAL(deNovo, semLicencas);
    // Avisos antes do cabeçalho são aceitos pelo leitor e não podem deixar RAP no cache.
    CONFERE(CatalogoSemLicencas("aviso\n" + tsvLicencas.substr(3), semLicencas));
    IGUAL(semLicencas, "aviso\n" + tsvEsperado.substr(3));
    CONFERE(semLicencas.find("nao-gravar") == std::string::npos && semLicencas.find("url-de-licenca") == std::string::npos);
    // Sem esquema NPS, até um TSV inválido volta byte por byte; NPS ambíguo não é gravável.
    const std::string outros[] = {"{\"files\":[\"a.pkg\"]}", "id,1,nome,texto,,https://x.com/a.pkg,12,\n", "sem\tRAP\n\"quebrado\tvalor\n", "https://x.com/a.pkg\r\n", ""};
    for(const std::string &outro : outros) { CONFERE(CatalogoSemLicencas(outro, semLicencas)); IGUAL(semLicencas, outro); }
    const std::string jsonComTsv = "{\n\"texto\":\"\n" + cabNps + linhaNps + "\"\n}";
    CONFERE(CatalogoSemLicencas(jsonComTsv, semLicencas)); IGUAL(semLicencas, jsonComTsv);
    CONFERE(!CatalogoSemLicencas(cabNps + "AAAA00001\tUS\t\"sem fechar\thttps://x.com/a.pkg\tnao-gravar\n", semLicencas) && semLicencas.empty());
    CONFERE(!CatalogoSemLicencas(cabNps + linhaNps + "0\t1\t2\t3\t4\t5\t6\t7\t8\t9\tfora\n", semLicencas) && semLicencas.empty());
    // Ordem diferente, colunas opcionais ausentes, tamanho negativo/com sufixo/overflow e data impossível.
    const std::string outroCabNps = "Name\tFile Size\tPKG direct link\tSHA256\tTitle ID\tContent ID\tLast Modification Date\n";
    CONFERE(LerCatalogo(outroCabNps +
        "Beta\t-3\thttps://x.com/b.pkg\tnao-e-soma\t\tUP0001-BBBB00001_00-0000000000000000\t2023-02-29\n"
        "Gama\t12MB\thttps://x.com/c.pkg\t\tCCCC00001\t\t2024-13-01\n"
        "Delta\t18446744073709551616\thttps://x.com/d.pkg\t\tDDDD00001\t\t2024-01-00\n", "https://x.com/PS3_GAMES.tsv", v, e));
    CONFERE(v.size() == 3); if(v.size() != 3) return;
    for(const ItemLoja &it : v) CONFERE(it.tamanho == 0 && it.sha256.empty() && it.data.empty());
    IGUAL(v[0].titulo_id, "BBBB00001");
    CONFERE(LerCatalogo("Name\tTitle ID\tPKG direct link\nMinimo\tEEEE00001\thttps://x.com/e.pkg\ncurta\n", "https://x.com/lista.tsv", v, e));
    CONFERE(v.size() == 1 && !v[0].tamanho && v[0].sha256.empty() && v[0].data.empty());
    const std::string dataCabNps = "Name\tTitle ID\tPKG direct link\tLast Modification Date\n";
    CONFERE(LerCatalogo(dataCabNps + "Data\tEEEE00001\thttps://x.com/e.pkg\t2018-02-17 01:59:45\n", "https://x.com/lista.tsv", v, e));
    CONFERE(v.size() == 1 && v[0].data == "2018-02-17");
    CONFERE(LerCatalogo(dataCabNps + "Data\tEEEE00001\thttps://x.com/e.pkg\t2018-02-17 lixo\n"
        "Hora\tEEEE00001\thttps://x.com/e.pkg\t2018-02-17 24:00:00\n", "https://x.com/lista.tsv", v, e));
    CONFERE(v.size() == 2 && v[0].data.empty() && v[1].data.empty());
    std::string muitosNps = "Name\tTitle ID\tPKG direct link\n";
    for(int n = 0; n < 20003; ++n) muitosNps += "Teste\tFFFF00001\thttps://x.com/f.pkg\n";
    CONFERE(LerCatalogo(muitosNps, "https://x.com/PS3_GAMES.tsv", v, e) && v.size() == 20000);
    CONFERE(LerCatalogo("# lista\r\nhttp://x.com/a.pkg\r\nhttp://x.com/b.iso\r\n", "http://x.com/l.txt", v, e) && v.size() == 2);
    CONFERE(LerCatalogo("[{\"url\":\"http://x.com/a.pkg\",\"icon\":\"loja/a.png\",\"banner\":\"../../b.png\"}]", "/dev_hdd0/m/l.json", v, e));
    IGUAL(v[0].icone, "/dev_hdd0/m/loja/a.png"); IGUAL(v[0].fundo, "");
    // PS3 Homebrew Catalog: a chave é o endereço. "ruim" não é um, e fica de fora.
    CONFERE(LerCatalogo("{\"DATA\":{\"https://g.com/a/r/v1/a.pkg\":{\"title_id\":\"SH2HPS300\",\"name\":\"Dois\",\"version\":\"1.01\",\"size\":12996080,\"homebrew_category\":\"Games\",\"developer\":\"fulano\",\"app_ver\":\"01.02\",\"cover_url\":\"https://g.com/i.png\"},\"ruim\":{\"name\":\"x\"}}}", "https://g.com/h.json", v, e) && v.size() == 1);
    IGUAL(v[0].url, "https://g.com/a/r/v1/a.pkg"); IGUAL(v[0].arquivo, "a.pkg"); IGUAL(v[0].categoria, "Jogos"); IGUAL(v[0].autor, "fulano"); IGUAL(v[0].versaoApp, "01.02"); IGUAL(v[0].icone, "https://g.com/i.png"); IGUAL(v[0].titulo_id, "SH2HPS300");
    CONFERE(v[0].tamanho == 12996080 && !v[0].soCfw && !MexeNoSistema(v[0]));
    // Crossflow: o arquivo mora em "package", a imagem em "media", e "id" não é o código do título.
    CONFERE(LerCatalogo("{\"schema\":1,\"packages\":[{\"id\":\"a\",\"name\":\"A\",\"category\":\"retro\",\"compat\":[\"CFW\",\"HEN\"],\"sizeMB\":0.5,\"media\":{\"cover\":\"art/a/c.jpg?v=1\",\"banner\":\"art/a/b.jpg\"},\"package\":{\"url\":\"https://g.com/a.pkg\",\"titleId\":\"AAAA00001\",\"appVer\":\"01.00\"}}],"
        "\"zipped\":[{\"id\":\"b\",\"name\":\"B\",\"category\":\"tools\",\"compat\":[\"CFW\"],\"package\":{\"url\":\"https://g.com/b.zip\",\"titleId\":\"BBBB00001\"}}]}", "https://r.com/x/HEAD/catalog.json", v, e) && v.size() == 2);
    IGUAL(v[0].titulo_id, "AAAA00001"); IGUAL(v[0].categoria, "Emuladores"); IGUAL(v[0].icone, "https://r.com/x/HEAD/art/a/c.jpg?v=1"); IGUAL(v[0].fundo, "https://r.com/x/HEAD/art/a/b.jpg"); CONFERE(v[0].tamanho == 524288 && !v[0].soCfw);
    IGUAL(v[1].arquivo, "b.zip"); IGUAL(PastaDoItem(v[1]), "packages"); CONFERE(v[1].soCfw && !DiscoEmZip(v[1]));
    v[0].titulo_id = "INSTALLER"; CONFERE(MexeNoSistema(v[0]));
    CONFERE(!LerCatalogo("{\"DATA\":{}}", "http://x.com/", v, e));
    // Acervo: junta por código, com o texto da primeira lista e o arquivo da versão mais nova.
    std::vector<std::vector<ItemLoja> > ls(2);
    CONFERE(LerCatalogo("[{\"url\":\"http://x/a1.pkg\",\"name\":\"Alfa\",\"title_id\":\"AAAA00001\",\"category\":\"games\",\"date\":\"2026-01-02\",\"size\":50,\"description\":\"em português\"},{\"url\":\"http://x/u.pkg\",\"name\":\"Util\",\"category\":\"tools\"}]", "http://x/", ls[0], e));
    CONFERE(LerCatalogo("[{\"url\":\"http://x/a2.pkg\",\"name\":\"alpha\",\"title_id\":\"AAAA00001\",\"category\":\"games\",\"date\":\"2026-03-01\",\"size\":70,\"downloads\":9,\"description\":\"english\"},"
        "{\"url\":\"http://x/b.pkg\",\"name\":\"Beta\",\"title_id\":\"BBBB00001\",\"category\":\"games\",\"tags\":[\"Racing\",\"original\"],\"downloads\":20,\"date\":\"ontem\"},"
        "{\"url\":\"http://x/c.pkg\",\"name\":\"Gama\",\"title_id\":\"CCCC00001\",\"category\":\"games\",\"tags\":[\"port\",\"racing\"]},{\"url\":\"http://x/d.pkg\",\"name\":\"Demo\",\"category\":\"games\"}]", "http://x/", ls[1], e));
    Acervo av;
    MontarAcervo(ls, "# nota\nAAAA00001\tJ\tAção\tAlfa bonito\n?Demo\t-\t-\tDemo\n", "", Classes(), av);
    const std::vector<ItemLoja> ac = av.jogos;
    CONFERE(ac.size() == 2 && ls[0].empty()); if(ac.size() != 2) return;
    CONFERE(av.arquivos.size() == 3 && av.de[0].size() == 2 && av.arquivos[av.de[0][0]].url == "http://x/a2.pkg" && av.arquivos[av.de[0][1]].url == "http://x/a1.pkg");
    IGUAL(ac[0].nome, "Alfa bonito"); IGUAL(ac[0].genero, "Ação"); IGUAL(ac[0].descricao, "em português"); IGUAL(ac[0].url, "http://x/a2.pkg"); CONFERE(ac[0].tamanho == 70 && ac[0].downloads == 9);
    IGUAL(ac[1].genero, "Corrida"); IGUAL(ac[1].data, ""); CONFERE(ac[0].caseiro && ac[1].caseiro);
    const auto ordem = [&ac](int o) { std::vector<int> q = {0, 1}; Ordenar(q, ac, o); std::string r; for(int i : q) r += char('0' + i); return r; };
    std::vector<ItemLoja> an = ac;
    an[0].nota = 60; an[1].nota = 90;
    const auto porNota = [&an](int o) { std::vector<int> q = {0, 1}; Ordenar(q, an, o); std::string r; for(int i : q) r += char('0' + i); return r; };
    IGUAL(porNota(MelhorNota), "10"); IGUAL(porNota(PiorNota), "01"); IGUAL(ordem(MelhorNota), "10");
    TabelaDeNotas tn;
    LerNotas("# chave\nPS3:uncharted2amongthieves\t96\nRE3PS3000\t97\r\nPS3:orbital\t50\nruim\nvazia\t0\nsem\t\nfora\t101\nnegativa\t-5", tn);
    CONFERE(tn.size() == 3 && tn["RE3PS3000"] == 97);
    IGUAL(ChaveDeNota("Uncharted\xE2\x84\xA2 2: Among Thieves [BCES00509]"), "uncharted2amongthieves"); IGUAL(ChaveDeNota("Pok\xC3\xA9 & Cia (PS3)"), "pokeandcia");
    CONFERE(NotaDe(tn, "BCES00509", "PS3", "UNCHARTED 2 - Among Thieves") == 96 && NotaDe(tn, "RE3PS3000", "", "GTA") == 97);
    CONFERE(!NotaDe(tn, "P3ORBIT01", "", "Orbital") && NotaDe(tn, "P3ORBIT01", "PS3", "Orbital") == 50 && !NotaDe(tn, "X", "PS2", "Orbital"));
    IGUAL(ordem(MaisBaixados), "10"); IGUAL(ordem(MenosBaixados), "01"); IGUAL(ordem(Novidades), "01"); IGUAL(ordem(PorNome), "01");
    CONFERE(CasaBusca(ac[0], "ACAO alfa") && CasaBusca(ac[0], "  portugues ") && !CasaBusca(ac[0], "alfa corrida") && CasaBusca(ac[1], "corrida"));
    { std::vector<std::vector<ItemLoja> > nada; Acervo z; MontarAcervo(nada, "", "", Classes(), z); CONFERE(z.jogos.empty() && z.arquivos.empty()); }
    {
        std::vector<std::vector<ItemLoja> > of(1, std::vector<ItemLoja>(4));
        const char *cod[] = {"NPEB00001", "", "FEITO0001", "NPEB00002"};
        for(int i = 0; i < 4; ++i) { of[0][i].titulo_id = cod[i]; of[0][i].nome = Numeral(i); of[0][i].categoria = "Jogos"; if(i < 2) of[0][i].sistema = "PS3"; }
        for(int i = 0; i < 4; ++i) of[0][i].url = "http://x/" + Numeral(i);
        Acervo z;
        MontarAcervo(of, "NPEB00002\tJ\tTiro\tFeito em casa\n", "", Classes(), z);
        std::vector<ItemLoja> q(z.jogos);  // em ordem de nome: 0, 1, 2 e o da tabela
        CONFERE(q.size() == 4 && !q[0].caseiro && !q[1].caseiro && q[2].caseiro && q[3].caseiro); IGUAL(q[0].genero, kGeneroPs3); IGUAL(q[2].genero, "Outros"); IGUAL(q[3].genero, "Tiro");
    }
    std::vector<LojaDeArquivo> lj;
    CONFERE(LerLojas("\xEF\xBB\xBF{\"lojas\":[{\"nome\":\"A\",\"endereco\":\"https://x.com/a.json\",\"jogos\":true},{\"endereco\":\"minha.txt\",\"ativa\":false,\"guardada\":\"../x\"},{\"nome\":\"sem\"},{\"endereco\":\"../fora.json\"},{\"endereco\":\"/etc/x\"},\"https://y.com/b.tsv\"]}", lj, e) && lj.size() == 3);
    if(lj.size() != 3) return;
    CONFERE(lj[0].ativa && lj[0].jogos && !lj[1].ativa && lj[1].jogos); IGUAL(lj[1].nome, "minha"); IGUAL(lj[1].guardada, ""); IGUAL(lj[2].nome, "y.com");
    CONFERE(!LerLojas("", lj, e)); CONFERE(!LerLojas("{\"lojas\":[]}", lj, e)); CONFERE(!LerLojas("{\"lojas\":[{]}", lj, e));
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
    Organizacao o; Usos u; u["/b"].ultima = 5; u["/z"].ultima = 9; u["/a"].favorito = true;
    std::vector<int> r = Selecionar(v, u, o, FiltroTodos, "", false); CONFERE(r.size() == 3 && r[0] == 1 && r[1] == 2 && r[2] == 0);
    r = Selecionar(v, u, o, FiltroTodos, "", true); CONFERE(r[0] == 0 && r[1] == 2 && r[2] == 1);
    r = Selecionar(v, u, o, FiltroFavoritos, "", false); CONFERE(r.size() == 1 && r[0] == 1);
    r = Selecionar(v, u, o, FiltroTodos, "aga", false); CONFERE(r.size() == 1); CONFERE(Selecionar(v, u, o, FiltroPs3, "", false).size() == 1);
    Usos w; LerUsos(EscreverUsos(u), w); CONFERE(w.size() == 3 && w["/z"].ultima == 9 && w["/a"].favorito); LerUsos("lixo", w); CONFERE(w.empty());
    IGUAL(QuandoLegivel(0, 100), "Nunca aberto"); IGUAL(QuandoLegivel(1000, 1000 + 3 * 86400), "Há 3 dias"); IGUAL(QuandoLegivel(500, 100), "Há pouco");
}

static void Familias() {
    std::string si, e;
    bool d = false;
    const auto limpo = [&](const char *n) { si.clear(); return NomeLimpo(n, si, d); };
    IGUAL(limpo("Oddworld: Abe's Oddysee (PSX)"), "Oddworld: Abe's Oddysee"); IGUAL(si, "PS1"); CONFERE(!d);
    IGUAL(limpo("Trine™ (DEMO)"), "Trine™"); CONFERE(d); IGUAL(limpo("Sleeping Dogs Demo"), "Sleeping Dogs"); CONFERE(d);
    IGUAL(limpo("Jam City (English/Chinese Ver.)"), "Jam City"); IGUAL(limpo("Twisted Metal Black - French Version (PS2)"), "Twisted Metal Black"); IGUAL(si, "PS2");
    IGUAL(limpo("Drakengard 3 - v1.01"), "Drakengard 3"); IGUAL(limpo("Brave (Disney-Pixar Brave)"), "Brave (Disney-Pixar Brave)"); IGUAL(limpo("(DEMO)"), "(DEMO)"); IGUAL(limpo("Demo"), "Demo");
    IGUAL(limpo("Resident Evil 4 HD"), "Resident Evil 4 HD"); IGUAL(limpo("Flower™ 體驗版"), "Flower™"); CONFERE(d); IGUAL(limpo(""), "");

    const std::string cab = "Title ID\tRegion\tName\tPKG direct link\tContent ID\tFile Size\n";
    const auto l = [](const char *id, const char *nome, const char *url, const char *cid) { return std::string(id) + "\tUS\t" + nome + "\thttp://x/" + url + ".pkg\t" + cid + "\t1000\n"; };
    const std::string U = "UP0001-NPUB00001_00-0000000000000001", E = "EP0001-NPEB00001_00-0000000000000001";
    std::vector<std::vector<ItemLoja> > ls(4);
    CONFERE(LerCatalogo(cab + l("NPEB00001", "Braid", "eu", E.c_str()) + l("NPUB00001", "Braid™", "us", U.c_str()) + l("NPUB00001", "Braid Demo", "demo", "") + l("NPUB00002", "Braid 2", "b2", "") + l("NPUJ00001", "Braid", "psx", "") +
        l("", "", "semnome", "") + l("NPUB00003", "Netflix", "netflix", "") + l("NPUB00001", "Braid Soundtrack", "trilha", "") + l("NPUB00004", "Sozinho (DEMO)", "sodemo", ""), "http://x/PS3_GAMES.tsv", ls[0], e));
    CONFERE(LerCatalogo(cab + l("NPUB00001", "Nivel extra", "dlc1", "") + l("NPUB00001", "Roupa", "dlc2", "") + l("BLUS00001", "Mapa do disco", "dlc3", "") + l("BLUS00009", "Sem jogo", "dlc4", ""), "http://x/nps-dlcs.tsv", ls[1], e));
    CONFERE(LerCatalogo(cab + l("NPUB00001", "Tema Braid", "tema", ""), "http://x/PS3_THEMES.tsv", ls[2], e));
    CONFERE(LerCatalogo("[{\"url\":\"http://h/braid.pkg\",\"name\":\"Braid\",\"title_id\":\"BRAIDHOME\",\"category\":\"games\"},{\"url\":\"http://x/us.pkg\",\"name\":\"Braid\",\"title_id\":\"NPUB00001\",\"category\":\"games\",\"description\":\"tempo\"}]", "http://h/", ls[3], e));
    Classes c;
    LerClasses("NPUB00003\tA\n", c);
    Acervo a;
    MontarAcervo(ls, "", "BLUS00001\tBraid 2\t\t\t\t\t\t\n", c, a);
    std::string nomes;
    for(std::size_t i = 0; i < a.jogos.size(); ++i) nomes += a.jogos[i].nome + "/" + a.jogos[i].genero + "/" + Numeral(a.de[i].size()) + " ";
    IGUAL(nomes, "Braid/Outros/1 Braid 2/PlayStation 3/2 Braid™/PlayStation 3/6 Sozinho/Demonstrações/1 ");
    if(a.jogos.size() != 4) return;
    const ItemLoja &b = a.jogos[2];
    IGUAL(b.url, "http://x/us.pkg"); IGUAL(b.descricao, "tempo"); CONFERE(!b.caseiro && b.capas.find(U) != std::string::npos && b.capas.find(E) != std::string::npos && b.capas.find(U) < b.capas.find(E));
    std::string tipos;
    for(int i : a.de[2]) tipos += char('0' + a.arquivos[i].tipo);
    IGUAL(tipos, "001222");
    CONFERE(ExtrasDoCodigo(a, "BLUS00009").size() == 1 && ExtrasDoCodigo(a, "NPUB00001").size() == 3 && ExtrasDoCodigo(a, "").empty());
    CONFERE(CasaBusca(b, "braid tempo") && !CasaBusca(b, "netflix"));

    std::vector<std::vector<ItemLoja> > misto(1);
    CONFERE(LerCatalogo("[{\"url\":\"http://x/oficial.pkg\",\"name\":\"Braid\",\"title_id\":\"NPUB00001\",\"category\":\"games\"},"
                        "{\"url\":\"http://h/util.pkg\",\"name\":\"Utilitário\",\"title_id\":\"NPUB00001\",\"category\":\"tools\"},"
                        "{\"url\":\"http://h/porte.pkg\",\"name\":\"Porte\",\"title_id\":\"PORT00001\",\"category\":\"games\"}]", "http://x/", misto[0], e));
    CONFERE(misto[0].size() == 3);
    if(misto[0].size() == 3) {
        for(ItemLoja &it : misto[0]) if(it.url == "http://h/util.pkg") it.caseiro = true;
        MontarAcervo(misto, "PORT00001\tP\tAção\tPorte\n", "", c, a);
        CONFERE(a.jogos.size() == 2 && a.arquivos.size() == 2 && !a.jogos[0].caseiro && a.jogos[1].caseiro);
    }

    std::vector<std::vector<ItemLoja> > jp(1);
    CONFERE(LerCatalogo(cab + l("NPJA00005", "\xE3\x83\xAC\xE3\x83\x9F\xE3\x83\xB3\xE3\x82\xB0\xE3\x82\xB9", "jp", "") + l("NPEA00005", "Lemmings\xE2\x84\xA2", "eu2", "") + l("NPJB00090", "\xE5\xBF\x8D", "shinobi", "") + l("NPJB00091", "\xE5\xBF\x8D", "semBase", ""), "http://x/PS3_GAMES.tsv", jp[0], e));
    MontarAcervo(jp, "", "NPJA00005\tLemmings\t\t\t\t\t\t\nNPJB00090\tSuper Shinobi, The\t\t\t\t\t\t\n", c, a);
    CONFERE(a.jogos.size() == 3 && a.jogos[0].nome.compare(0, 8, "Lemmings") == 0 && a.de[0].size() == 2); IGUAL(a.jogos[1].nome, "The Super Shinobi");

    IGUAL(EnderecoDaFicha(U), "https://store.playstation.com/store/api/chihiro/00_09_000/container/US/en/19/" + U);
    CONFERE(EnderecoDaFicha(E).find("/GB/en/") != std::string::npos && EnderecoDaFicha("XP0001-NPUB00001_00-0000000000000001").empty() && EnderecoDaFicha("UP0001-NPUB00001_00-000000000000/../").empty() && CapaDaLoja("").empty());
    FichaDaLoja f, g;
    CONFERE(LerFichaDaLoja("{\"long_desc\":\" Um<br>\\r\\n<b>dois</b> &amp; tr&eacute;s\",\"provider_name\":\"Casa\",\"release_date\":\"2012-02-14T00:00:00Z\",\"metadata\":{\"genre\":{\"values\":[\"Adventure\",\"Novo\"]}},\"images\":[{\"type\":12,\"url\":\"https://a.dl.playstation.net/f.png\"},{\"type\":12,\"url\":\"https://mal.com/f.png\"}],"
        "\"promomedia\":[{\"materials\":[{\"urls\":[{\"type\":26,\"url\":\"https://n.dl.playstation.net/1.jpg\"},{\"type\":28,\"url\":\"https://n.dl.playstation.net/v.mp4\"},{\"type\":25,\"url\":\"https://n.dl.playstation.net/1.jpg\"},{\"type\":26,\"url\":\"https://playstation.net.mal.com/2.jpg\"}]}]}]}", f));
    IGUAL(f.descricao, "Um dois & tr&eacute;s"); IGUAL(f.generos, "Aventura, Novo"); IGUAL(f.data, "2012-02-14"); IGUAL(f.fundo, "https://a.dl.playstation.net/f.png"); CONFERE(f.capturas.size() == 1);
    CONFERE(LerFicha(EscreverFicha(f), g) && g.descricao == f.descricao && g.capturas == f.capturas && g.fundo == f.fundo && !LerFichaDaLoja("<html>", g) && !LerFichaDaLoja("[]", g));
    CONFERE(LerFichaDaLoja("{\"long_desc\":\"" + std::string(5000, 'a') + "<\"}", g) && g.descricao.size() <= 1800);

    const std::string soma(40, 'a'), pk = "<package version=\"01.02\" size=\"20\" sha1sum=\"" + soma + "\" url=\"http://b0.ww.np.dl.playstation.net/x/B.pkg\" ps3_system_ver=\"04.5000\">", px = "<package version=\"01.01\" size=\"10\" sha1sum=\"" + soma + "\" url=\"http://b0.ww.np.dl.playstation.net/x/A.pkg\" ps3_system_ver=\"03.0000\"/>";
    std::vector<ItemLoja> u;
    CONFERE(LerAtualizacoes("<titlepatch titleid=\"BLES01697\">" + pk + "</package>" + px + "<package version=\"01.03\" sha1sum=\"" + soma + "\" url=\"http://mal.com/C.pkg\"/><package version=\"01.04\" sha1sum=\"zz\" url=\"http://b0.ww.np.dl.playstation.net/D.pkg\"/><package version=", "BLES01697", u) && u.size() == 2);
    if(u.size() == 2) { IGUAL(u[0].versao, "01.01"); IGUAL(u[1].arquivo, "B.pkg"); IGUAL(u[1].descricao, "Pede o firmware 4.50 ou mais novo"); CONFERE(u[1].tamanho == 20 && u[1].tipo == ItemAtualizacao); }
    CONFERE(!LerAtualizacoes("", "BLES01697", u) && !LerAtualizacoes("<titlepatch titleid=\"BLES01698\">" + pk, "BLES01697", u) && EnderecoDasAtualizacoes("X").empty());
}

static void Organizar() {
    Classes k; LerClasses("# nota\tJ\nBLES80608\tA\r\nJOGO00001\tJ\nAPPS00001\tA\nruim\nRUIM00001\tX\n\tJ\nCURTO\t", k);
    CONFERE(k.size() == 3 && k["BLES80608"] == ClasseApp && k["JOGO00001"] == ClasseHomebrew);
    std::vector<Jogo> v(6);
    const char *ids[] = {"BLES01234", "BLES80608", "JOGO00001", "APPS00001", "NOVO00001", "SCUS-94163"};
    for(int i = 0; i < 6; ++i) { v[i].id = ids[i]; v[i].nome = ids[i]; v[i].caminho = std::string("/") + ids[i]; v[i].tipo = i < 2 ? TipoPs3Hd : i < 5 ? TipoApp : TipoPs1; DarClasse(v[i], k); }
    const int abas[] = {FiltroPs3, FiltroApps, FiltroHomebrews, FiltroApps, FiltroHomebrews, FiltroPs1};
    for(int i = 0; i < 6; ++i) CONFERE(AbaAutomatica(v[i]) == abas[i]);
    IGUAL(NomeDoTipo(v[1]), "Aplicativo"); IGUAL(NomeDoTipo(v[4]), "Homebrew"); IGUAL(SistemaDe(v[2]), "HOMEBREW"); IGUAL(SistemaDe(v[3]), "APP"); CONFERE(!v[0].Caseiro() && v[1].Instalado());

    Organizacao o;
    const Usos u;
    const int luta = o.CriarAba(" Luta "), rpg = o.CriarAba("RPG");
    CONFERE(EhAbaCriada(luta) && EhAbaCriada(rpg) && luta != rpg); IGUAL(o.NomeDe(luta), "Luta");
    CONFERE(!o.CriarAba("luta") && !o.CriarAba("") && !o.CriarAba("homebrews") && !o.CriarAba("Coleções") && !o.CriarColecao("LUTA"));
    o.Mover(v[0], luta); o.Mover(v[4], FiltroApps);
    CONFERE(Selecionar(v, u, o, FiltroPs3, "", false).empty() && Selecionar(v, u, o, luta, "", false).size() == 1 && Selecionar(v, u, o, FiltroApps, "", false).size() == 3);
    CONFERE(Selecionar(v, u, o, FiltroTodos, "", false).size() == 6);
    const int z = o.CriarColecao("Zelda"), c = o.CriarColecao("Ação");
    CONFERE(EhColecao(z) && EhColecao(c) && z != c && o.colecoes[0].id == c);
    o.AcharColecao(z)->jogos.insert(v[0].Chave()); o.AcharColecao(z)->jogos.insert(v[5].Chave()); o.AcharColecao(z)->jogos.insert("/saiu"); o.AcharColecao(c)->jogos.insert(v[0].Chave());
    CONFERE(Selecionar(v, u, o, z, "", false).size() == 2 && Selecionar(v, u, o, c, "", false).size() == 1);

    Organizacao w; LerOrganizacao(EscreverOrganizacao(o), w);
    CONFERE(w.abas.size() == 2 && w.colecoes.size() == 2 && w.AbaDe(v[0]) == luta && w.AbaDe(v[4]) == FiltroApps && w.AcharColecao(z)->jogos.size() == 3); IGUAL(EscreverOrganizacao(w), EscreverOrganizacao(o));
    w.Deslocar(rpg, 1); CONFERE(w.abas[1].id == rpg); w.Deslocar(rpg, -1); CONFERE(w.abas[0].id == rpg);
    CONFERE(w.Renomear(luta, "LUTA") && w.Renomear(z, "A Lenda") && !w.Renomear(c, "rpg") && !w.Renomear(999, "x")); CONFERE(w.colecoes[0].id == z);
    w.Mover(v[4], FiltroHomebrews); CONFERE(w.onde.size() == 1);
    w.Apagar(luta); w.Apagar(z); CONFERE(w.onde.empty() && w.AbaDe(v[0]) == FiltroPs3 && w.abas.size() == 1 && w.colecoes.size() == 1 && !Passa(v[0], u, w, z)); IGUAL(w.NomeDe(z), "");

    LerOrganizacao("lixo", w); CONFERE(w.abas.empty() && w.colecoes.empty());
    LerOrganizacao("{\"abas\":[{\"id\":100,\"nome\":\"A\"},{\"id\":100,\"nome\":\"B\"},{\"id\":7,\"nome\":\"C\"},{\"id\":101,\"nome\":\"a\"},5],\"onde\":{\"/x\":\"ps1\",\"/y\":555,\"/z\":100,\"/w\":\"nada\",\"/v\":2},"
        "\"colecoes\":[{\"id\":10000,\"nome\":\"D\",\"jogos\":[\"/x\",3,\"\"]},{\"id\":10000,\"nome\":\"E\"},{\"id\":99999999999,\"nome\":\"F\"},{\"id\":10001}]}", w);
    CONFERE(w.abas.size() == 1 && w.onde.size() == 2 && w.onde["/x"] == FiltroPs1 && w.onde["/z"] == 100 && w.colecoes.size() == 1 && w.colecoes[0].jogos.size() == 1);
    for(int i = 0; i < 40; ++i) w.CriarAba("aba " + Numeral(i));
    CONFERE(int(w.abas.size()) == kMaxAbas);
}

static void DiscosDaLoja() {
    Tipo t = TipoApp;
    CONFERE(TipoDaCategoria("1P", "NPUI94163", t) && t == TipoPs1Hd); CONFERE(TipoDaCategoria("2P", "NPUD20000", t) && t == TipoPs2Hd); CONFERE(TipoDaCategoria("PP", "NPUX80000", t) && t == TipoPspHd);
    CONFERE(TipoDaCategoria("HG", "BLES01234", t) && t == TipoPs3Hd); CONFERE(TipoDaCategoria("HG", "PPSSPP001", t) && t == TipoApp); CONFERE(!TipoDaCategoria("GD", "BLES01234", t));
    Jogo j; j.tipo = TipoPs1; CONFERE(j.DeDisco()); j.tipo = TipoPs2Hd; CONFERE(j.Instalado() && Passa(j, Usos(), Organizacao(), FiltroPs2) && !Passa(j, Usos(), Organizacao(), FiltroPs3) && !Passa(j, Usos(), Organizacao(), FiltroApps));
    j.tipo = TipoPs3Iso; IGUAL(SistemaDe(j), "PS3"); j.tipo = TipoPspHd; IGUAL(SistemaDe(j), "PSP"); IGUAL(NomeDoTipo(j), "PSP instalado");

    const std::string c = CartaoDePs1();
    CONFERE(c.size() == 131072 && c.substr(0, 2) == "MC" && c[127] == 0x0E && c.compare(63 * 128, 128, c, 0, 128) == 0);
    for(int q = 0; q < 36; ++q) { char x = 0; for(int i = 0; i < 128; ++i) x ^= c[q * 128 + i]; CONFERE(x == 0); }
    CONFERE(c[128] == char(0xA0) && c[255] == char(0xA0));

    std::vector<ItemLoja> v; std::string e;
    CONFERE(LerCatalogo("{\"files\":[{\"name\":\"a\",\"url\":\"http://x/a.bin\",\"system\":\"psx\"},{\"name\":\"b\",\"url\":\"http://x/b.iso\"},{\"name\":\"c\",\"url\":\"http://x/c.zip\",\"system\":\"PS2\"},"
        "{\"name\":\"d\",\"url\":\"http://x/d.zip\"},{\"name\":\"e\",\"url\":\"http://x/e.pkg\",\"system\":\"PS1\"}]}", "http://x/", v, e) && v.size() == 5);
    IGUAL(PastaDoItem(v[0]), "PSXISO"); IGUAL(PastaDoItem(v[1]), "PS3ISO"); IGUAL(PastaDoItem(v[2]), "PS2ISO"); IGUAL(PastaDoItem(v[3]), "packages"); IGUAL(PastaDoItem(v[4]), "packages");
    CONFERE(DiscoEmZip(v[2]) && !DiscoEmZip(v[3]) && !DiscoEmZip(v[0]));

    // zip feito pelo Python: pasta/, pasta/a.cue guardado, pasta/b.bin comprimido (3000 vezes "martini ")
    static const char hex[] = "504b0304140000000000000021000000000000000000000000000600000070617374612f504b030414000000000000002100a4db0aba04000000040000000b00000070617374612f612e63756546494c45504b030414000000080000002100d2718db63e000000c05d00000b00000070617374612f622e62696eedc5a10d00300800b057f61a120182ecff7008ad69c5fcec7c65dbb66ddbb66ddbb66ddbb66ddbb66ddbb66ddbb66ddbb66ddbb66ddbb66ddbb66ddbc75f504b010214001400000000000000210000000000000000000000000006000000000000000000000080010000000070617374612f504b0102140014000000000000002100a4db0aba04000000040000000b000000000000000000000080012400000070617374612f612e637565504b0102140014000000080000002100d2718db63e000000c05d00000b000000000000000000000080015100000070617374612f622e62696e504b05060000000003000300a6000000b80000000000";
    Memoria m; for(std::size_t i = 0; i + 1 < sizeof hex; i += 2) m.d.push_back(std::uint8_t(std::strtoul(std::string(hex + i, 2).c_str(), 0, 16)));
    std::vector<ItemZip> z; CONFERE(LerZip(m, z) && z.size() == 2);
    if(z.size() != 2) return;
    IGUAL(z[0].nome, "pasta/a.cue"); CONFERE(z[0].metodo == 0 && z[1].metodo == 8 && z[1].tamanho == 24000);
    std::string s; const auto junta = [&](const void *d, std::size_t n) { s.append((const char *)d, n); return true; };
    CONFERE(ExtrairDoZip(m, z[0], junta)); IGUAL(s, "FILE"); s.clear();
    CONFERE(ExtrairDoZip(m, z[1], junta) && s.size() == 24000 && s.compare(23992, 8, "martini ") == 0);
    CONFERE(!ExtrairDoZip(m, z[1], [](const void *, std::size_t) { return false; }));
    ItemZip ruim = z[1]; ruim.crc ^= 1; CONFERE(!ExtrairDoZip(m, ruim, junta)); ruim = z[1]; ruim.tamanho = 10; CONFERE(!ExtrairDoZip(m, ruim, junta));
    for(std::size_t n = 0; n < m.d.size(); n += 3) { Memoria k; k.d.assign(m.d.begin(), m.d.begin() + n); std::vector<ItemZip> y; CONFERE(!LerZip(k, y)); CONFERE(n >= m.d.size() - 40 || !ExtrairDoZip(k, z[1], junta) || n > z[1].pos + 60); }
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

    // webMAN MOD
    IGUAL(PluginDoWebman("# x\r\n/dev_hdd0/a.sprx\r\n /dev_hdd0/plugins/webftp_server.sprx \r\n"), "/dev_hdd0/plugins/webftp_server.sprx");
    CONFERE(PecaDoWebman("PKGLAUNCH")); CONFERE(PecaDoWebman("UPDWEBMOD")); CONFERE(!PecaDoWebman("NP0APOLLO"));
    IGUAL(PluginDoWebman("#/dev_hdd0/webftp_server.sprx\n/dev_hdd0/a.sprx"), ""); IGUAL(PluginDoWebman(""), "");
    const std::string titulo = "/dev_hdd0/game/MARTINI00", tr = TrechoDoWebman(titulo, false), tc = TrechoDoWebman(titulo, true);
    CONFERE(TemTrecho(tr) && tr.find("\n/play.ps3?MARTINI00\n") != std::string::npos && tr.find("map /") == std::string::npos);
    CONFERE(tc.find("\nmap /dev_flash/") != std::string::npos && tc.find("\nunmap /dev_flash/") > tc.find("seg_martini") && tc.find(';') == std::string::npos);
    IGUAL(EditarAutoexec("", tr), tr); IGUAL(EditarAutoexec(tr, tc), tc); IGUAL(EditarAutoexec(tr, ""), "");
    const std::string dela = "# meu\r\nwait xmb\r\npopup oi";
    IGUAL(EditarAutoexec(dela, tr), dela + "\n" + tr); IGUAL(EditarAutoexec(EditarAutoexec(dela, tr), tr), dela + "\n" + tr);
    IGUAL(EditarAutoexec("a\n" + tr + "b\n", ""), "a\nb\n"); CONFERE(!TemTrecho(dela) && !TemTrecho(""));
    // A marca precisa nascer com a data de agora, e o copy do webMAN não faz isso. Sem a linha do fim, o trecho sai inteiro mesmo assim.
    CONFERE(tr.find("copy ") == std::string::npos && tr.find("\nlogfile " + titulo + "/USRDIR/residente/webman-abrindo.txt\nlog abrindo\n/play.ps3") != std::string::npos);
    const std::string semFim = tr.substr(0, tr.find("# --- Martini Launcher: fim"));
    IGUAL(EditarAutoexec("a\n" + semFim + "b\n", ""), "a\nb\n"); IGUAL(EditarAutoexec("a\n" + semFim + "b\n" + tr + "c\n", ""), "a\nb\nc\n");
    IGUAL(MenuComItem("<a/>", "MARTINI00"), ""); CONFERE(!MenuTemIcone("<Items>") && MenuTemIcone("key=\"seg_gamedebug\"") && !MenuTemIcone(std::string(9000, ' ') + "\"seg_gamedebug\""));
    const std::string mx = MenuComItem("<View><Items>\n<Query/></Items><Items/>", "MARTINI00");
    CONFERE(mx.find("<Items>\n\t\t\t<Query class=") == 6 && mx.find("titleId MARTINI00\"/>\n<Query/></Items><Items/>") != std::string::npos); IGUAL(MenuComItem(mx, "MARTINI00"), mx);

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

static bool Tem(const std::vector<std::string> &l, const std::string &x) { for(const std::string &y : l) if(x == y) return true; return false; }
static Opcoes Gravadas(const std::vector<std::string> &l) {
    Opcoes o;
    for(const std::string &x : l) o[x.substr(0, x.find('\t'))] = x.substr(x.find('\t') + 1);
    return o;
}
static void OpcoesDoConsole() {
    // A tabela é a mesma do módulo. Um valor que ele recusasse na tela, ou um aceito sem nome, seria erro nosso.
    enum { OpLista, OpAte, OpTexto, OpIdioma, OpPais, OpSenha, OpModo, OpFreq };
    static const struct { int pagina; std::string chave; int tipo; std::uint32_t limite; } regras[] = {
#define OPCAO(pagina, chave, tipo, limite, rotulo, explicacao, nomes) {pagina, chave, tipo, limite},
#include "../src/core/opcoes.def"
#undef OPCAO
    };
    const auto Aceita = [&](const std::string &linha) {
        const std::string c = linha.substr(0, linha.find('\t')), v = linha.substr(linha.find('\t') + 1);
        const std::uint32_t x = std::uint32_t(std::strtoul(v.c_str(), 0, 10));
        for(const auto &r : regras) if(r.chave == c) {
            if(r.tipo == OpLista) return x < 32 && (r.limite >> x & 1);
            if(r.tipo == OpAte) return x <= r.limite;
            if(r.tipo == OpModo) return x == 0x0FF87F7F || x == 0x7A7A || x == 0x3A3A || x == 0x2A2A || x == 0x0202;
            if(r.tipo == OpFreq) return x == 0 || x == 6 || x == 94 || x == 126;
            return true;
        }
        return false;
    };
    const std::vector<OpcaoDoPs3> &t = OpcoesDoPs3();
    CONFERE(t.size() == sizeof regras / sizeof *regras);
    for(std::size_t i = 0; i < t.size(); ++i) {
        for(std::size_t k = 0; k < i; ++k) CONFERE(t[k].chave != t[i].chave);
        CONFERE(t[i].chave.size() < 60 && (t[i].rotulo.empty() == t[i].nomes.empty()));
        for(const Escolha &e : t[i].nomes) CONFERE(!e.nome.empty() && Aceita(t[i].chave + "\t" + e.valor));
        if(t[i].rotulo.empty()) continue;
        unsigned n = 0;
        for(unsigned v = 0; v < 32; ++v) n += Aceita(t[i].chave + "\t" + std::to_string(v));
        CONFERE(n == t[i].nomes.size());
    }
    CONFERE(PedidoDaPagina(PagJogos) == "?game/emuUpConvert\n?game/emuSmoothing\n");
    CONFERE(PedidoDaPagina(PagPais).find("password") == std::string::npos);
    for(int p = 0; p < PagTotal; ++p) CONFERE(!PedidoDaPagina(p).empty() && PedidoDaPagina(p).size() < 2900);

    Opcoes o;
    std::vector<RedeSemFio> r;
    CONFERE(!LerResposta("7\nnet/enable\t1\n", "8", o, r) && o.empty());
    CONFERE(LerResposta("8\n=net/enable\tok\nnet/enable\t1\nnet/ssid\tMinha casa\n!rede\t3\t192.168.0.9\n", "8", o, r));
    IGUAL(ValorDe(o, "net/ssid"), "Minha casa");
    IGUAL(ValorDe(o, "!rede"), "3\t192.168.0.9");
    CONFERE(!Recusou(o));
    o["=net/ssid"] = "erro";
    CONFERE(Recusou(o));
    CONFERE(LerResposta("9\n!procurar\nCasa\t7\nCasa\t7\nBar\t0\n", "9", o, r) && r.size() == 2 && r[0].seguranca == 7 && r[1].nome == "Bar");
    // na ordem lida, um por um, no menu do PS3 4.92
    const char *linguas[20] = {"Alemão", "Inglês (EUA)", "Espanhol", "Francês", "Italiano", "Holandês", "Português (Portugal)", "Russo", "Japonês", "Coreano", "Chinês tradicional",
        "Chinês simplificado", "Finlandês", "Sueco", "Dinamarquês", "Norueguês", "Polonês", "Português (Brasil)", "Inglês (Reino Unido)", "Turco"};
    for(const OpcaoDoPs3 &x : t) if(x.chave == "system/language") for(int i = 0; i < 20; ++i) { Opcoes v; v[x.chave] = Numeral(i); IGUAL(NomeDoValor(x, v), linguas[i]); }
    for(const OpcaoDoPs3 &x : t) if(x.chave == "system/language") { Opcoes v; IGUAL(NomeDoValor(x, v), ""); v[x.chave] = "17"; IGUAL(NomeDoValor(x, v), "Português (Brasil)"); v[x.chave] = "77"; IGUAL(NomeDoValor(x, v), "Outro (77)"); }

    CONFERE(EnderecoIp("192.168.0.10") && !EnderecoIp("192.168.0") && !EnderecoIp("192.168.0.256") && !EnderecoIp("0.1.2.3") && !EnderecoIp("1.2.3.4.5") && !EnderecoIp("a.b.c.d") && !EnderecoIp(""));
    CONFERE(MascaraDeRede("255.255.255.0") && MascaraDeRede("255.255.252.0") && !MascaraDeRede("255.0.255.0") && !MascaraDeRede("0.0.0.0"));
    std::string sv; int porta = 0;
    CONFERE(LerProxy("proxy.casa:3128", sv, porta) && sv == "proxy.casa" && porta == 3128);
    CONFERE(LerProxy("10.0.0.1", sv, porta) && porta == 8080 && !LerProxy(":80", sv, porta) && !LerProxy("a b", sv, porta) && !LerProxy("x:99999", sv, porta) && !LerProxy("x:", sv, porta));
    CONFERE(SenhaServe(SemSenha, "") && SenhaServe(SenhaWpaOuWpa2, "12345678") && !SenhaServe(SenhaWpaOuWpa2, "1234567") && SenhaServe(SenhaWpa2, std::string(64, 'a')) && !SenhaServe(SenhaWpa2, std::string(64, 'z')));
    CONFERE(SenhaServe(SenhaWep, "abcde") && SenhaServe(SenhaWep, "0123456789") && !SenhaServe(SenhaWep, "abcdef") && !SenhaServe(SenhaWpa2, "senha\tcom tab"));

    for(int i = VideoAutomatico; i <= VideoComum; ++i) {
        o = Gravadas(LinhasDaResolucao(i));
        o["display/0/port"] = o["display/0/type"] = "1";
        CONFERE(ResolucaoDe(o) == i);
        for(const std::string &l : LinhasDaResolucao(i)) CONFERE(Aceita(l));
    }
    o["display/0/type"] = "2";
    CONFERE(ResolucaoDe(o) == VideoOutro && LinhasDaResolucao(VideoOutro).empty());
    IGUAL(ValorDe(Gravadas(LinhasDaResolucao(VideoAutomatico)), "display/0/modeid"), "267943807");
    for(int i = SomAutomatico; i <= SomAnalogico; ++i) {
        CONFERE(SaidaDeSom(Gravadas(LinhasDoSom(i))) == i);
        for(const std::string &l : LinhasDoSom(i)) CONFERE(Aceita(l));
    }
    CONFERE(LinhasDoSom(SomOutro).empty() && SaidaDeSom(Opcoes()) == SomOutro);
    CONFERE(Tem(LinhasDoIdioma(0, 0), "bddvd/bdMenuLanguage\t7368562") && Tem(LinhasDoIdioma(2, 0), "bddvd/dvdCaptionLanguage\t28788"));
    CONFERE(Tem(LinhasDoIdioma(1, 1), "video/hddSoundLanguage\t6647399"));  // "eng", como o PS3 grava
    for(int q = 0; q < 3; ++q) for(int i = 0; i < int(Idiomas().size()); ++i) CONFERE(IdiomaDe(Gravadas(LinhasDoIdioma(q, i)), q) == i);
    CONFERE(IdiomaDe(Opcoes(), 1) == -1 && LinhasDoIdioma(0, 99).empty());
    CONFERE(Fusos().size() == 110);
    IGUAL(Fusos()[22], "São Paulo  (UTC-3)");
    IGUAL(Fusos()[50], "Bruxelas  (UTC+1)");
    for(int i = 0; i < int(Importacoes().size()); ++i) CONFERE(ImportacaoDe(Gravadas(LinhasDaImportacao(i))) == i);
    IGUAL(Importacoes()[9], "MP3 128 kbps");
    CONFERE(ImportacaoDe(Opcoes()) == -1);
    IGUAL(LinhaDoPais(2), "parental/dvdRegion\t21843");
    o = Gravadas({LinhaDoPais(0)});
    CONFERE(PaisDe(o) == 0);

    IGUAL(VersaoNaLista("# US\nDest=84;CompatibleSystemSoftwareVersion=4.9300-;\nDest=84;ImageVersion=1;SystemSoftwareVersion=4.9300;CDN=http://x\nDest=84;ImageVersion=1;SystemSoftwareVersion=4.9200;"), "4.93");
    IGUAL(VersaoNaLista("<html>não achei</html>"), "");
    Memoria pup;
    pup.d.assign(112, 0);
    std::memcpy(&pup.d[0], "SCEUF", 5);
    pup.d[31] = 1;              // um arquivo
    pup.d[48 + 6] = 1;          // 0x100: version.txt
    pup.d[48 + 15] = 80; pup.d[48 + 23] = 5;
    std::memcpy(&pup.d[80], "4.93\n", 5);
    IGUAL(VersaoDoPup(pup), "4.93");
    pup.d[48 + 6] = 2;
    IGUAL(VersaoDoPup(pup), "");
    pup.d[0] = 'X';
    IGUAL(VersaoDoPup(pup), "");
}

static void Sons() {
    std::vector<ItemDeSom> m, s;
    LerListaDeSons("# c\nmusica\tao-luar\tSonata\tBeethoven\r\nsons\tmadeira\tMadeira\nmusica\t../x\tRuim\tY\nmusica\tb\tOutra\tZ\nlixo\n", m, s);
    CONFERE(m.size() == 2 && s.size() == 1);
    IGUAL(m[0].codigo + "|" + m[0].nome + "|" + m[0].autor, "ao-luar|Sonata|Beethoven");
    IGUAL(SomEscolhido(m, "*"), "ao-luar"); IGUAL(SomEscolhido(m, "b"), "b"); IGUAL(SomEscolhido(m, "sumiu"), "ao-luar"); IGUAL(SomEscolhido(m, ""), "");
    IGUAL(SomEscolhido(std::vector<ItemDeSom>(), "*"), "");

    // Os arquivos que vão no pacote.
    std::map<std::string, std::string> arq;
    const auto ler = [](const std::string &n) { std::string b; if(FILE *f = std::fopen(("pkg/USRDIR/sons/" + n).c_str(), "rb")) { char t[4096]; std::size_t k; while((k = std::fread(t, 1, sizeof t, f)) > 0) b.append(t, k); std::fclose(f); } return b; };
    LerListaDeSons(ler("lista.tsv"), m, s);
    CONFERE(!m.empty() && !s.empty());
    IGUAL(m[0].codigo + " " + s[0].codigo, "ao-luar madeira");
    for(const ItemDeSom &x : m) { std::string b = ler("musica-" + x.codigo + ".wav"); Onda o; CONFERE(o.Abrir(b) && o.Canais() == 2 && o.Quadros() > 48000 * 30); }
    for(const ItemDeSom &x : s) for(const char *q : {"-mover", "-entrar", "-voltar", "-aviso"}) {
        std::string b = ler(x.codigo + q + ".wav"); Onda o; std::vector<std::int16_t> v;
        CONFERE(o.Abrir(b) && o.Canais() == 1);
        o.Tudo(v);
        int pico = 0;
        for(std::int16_t a : v) pico = std::max(pico, std::abs(int(a)));
        CONFERE(v.size() == o.Quadros() && v.size() < 48000 * 2 && pico > 3000 && std::abs(int(v.back())) < 200);
    }

    // Arquivo estragado não abre nem lê fora do lugar.
    const std::string bom = ler("madeira-mover.wav");
    for(std::size_t i = 0; i < 60; ++i) for(int x : {0, 1, 127, 255}) {
        std::string b = bom; Onda o; std::vector<std::int16_t> v;
        b[i] = char(x);
        if(o.Abrir(b)) o.Tudo(v);
    }
    for(std::size_t n : {0u, 11u, 12u, 30u, 59u, 60u, 61u, 1000u}) { std::string b = bom.substr(0, n); Onda o; CONFERE(!o.Abrir(b)); }
    CONFERE(true);

    // Mistura: sobe aos poucos, troca, pausa sem perder o lugar, e repete sem parar.
    Mesa mesa;
    std::vector<float> f(2 * 48000);
    const auto pico = [&]() { float p = 0; for(float a : f) p = std::max(p, a < 0 ? -a : a); return p; };
    mesa.Misturar(&f[0], 48000);
    CONFERE(pico() == 0 && mesa.Calada());
    std::string b = ler("musica-ao-luar.wav");
    Onda *o = new Onda;
    CONFERE(o->Abrir(b));
    const std::uint32_t q = o->Quadros();
    mesa.TrocarMusica(o);
    mesa.Misturar(&f[0], 4800);
    CONFERE(!mesa.Calada());
    float maior = 0;
    for(std::uint32_t i = 0; i < q / 48000 + 5; ++i) { mesa.Misturar(&f[0], 48000); maior = std::max(maior, pico()); }  // passa da emenda
    CONFERE(maior > 0.05f && maior <= 0.1f);
    mesa.Pausar(true);
    mesa.Misturar(&f[0], 24000);
    CONFERE(mesa.Calada());
    std::vector<std::int16_t> t(100, 32767);
    mesa.TrocarSom(SomEntrar, t);
    mesa.Tocar(SomMover);
    CONFERE(mesa.Calada());
    mesa.Tocar(SomEntrar);
    mesa.Misturar(&f[0], 200);
    CONFERE(f[0] > 0.44f && f[0] < 0.46f && f[1] == f[0] && f[2 * 99] > 0.44f && f[2 * 100] == 0 && mesa.Calada());
    mesa.Pausar(false);
    mesa.Misturar(&f[0], 48000);
    CONFERE(!mesa.Calada());
    mesa.TrocarMusica(0);
    mesa.Misturar(&f[0], 48000);
    CONFERE(mesa.Calada() && f[2 * 47999] == 0);
}

int main(int argc, char **argv) {
    Cripto(); Texto(); JsonECatalogo(); Formatos(); Bib(); Familias(); Organizar(); DiscosDaLoja(); TrofeusESessoes(); Versoes(); OpcoesDoConsole(); Sons();
    for(int i = 1; i < argc; ++i) Pacote(argv[i]);
    std::printf("%d de %d verificações passaram\n", g_total - g_falhas, g_total);
    return g_falhas != 0;
}
