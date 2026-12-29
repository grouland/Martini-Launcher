#include "opcoes.hpp"

#include <algorithm>
#include <cstdlib>
#include "texto.hpp"

namespace martini {
namespace {

std::string Valor(const Opcoes &o, const char *n) { const Opcoes::const_iterator i = o.find(n); return i == o.end() ? "" : i->second; }
int Numero(const Opcoes &o, const char *n) { const std::string v = Valor(o, n); return v.empty() ? -1 : std::atoi(v.c_str()); }
std::string Linha(const char *n, std::uint32_t v) { return std::string(n) + "\t" + Numeral(v); }
bool SoDigitos(const std::string &s) { for(char c : s) if(c < '0' || c > '9') return false; return !s.empty(); }

bool Partir(const std::string &s, std::uint32_t &ip) {
    std::size_t ini = 0;
    ip = 0;
    for(int i = 0; i < 4; ++i) {
        const std::size_t f = i < 3 ? s.find('.', ini) : s.size();
        if(f == std::string::npos) return false;
        const std::string p = s.substr(ini, f - ini);
        if(!SoDigitos(p) || p.size() > 3 || std::atoi(p.c_str()) > 255) return false;
        ip = ip << 8 | std::uint32_t(std::atoi(p.c_str()));
        ini = f + 1;
    }
    return true;
}
std::uint64_t De64(const unsigned char *p) { std::uint64_t v = 0; for(int i = 0; i < 8; ++i) v = v << 8 | p[i]; return v; }

// O que o assistente do PS3 grava para cada lista de resoluções (lido no firmware 4.92). Um bit por modo, a 60 Hz no byte
// baixo e a 50 Hz no seguinte: 480p/576p 0x02, 720p 0x28, 1080i 0x10, 1080p 0x40.
const std::uint32_t kModos[] = {0x0FF87F7F, 0x7A7A, 0x3A3A, 0x2A2A, 0x0202};

}

const std::vector<OpcaoDoPs3> &OpcoesDoPs3() {
    static std::vector<OpcaoDoPs3> v;
    if(!v.empty()) return v;
    static const struct { int pagina; const char *chave, *rotulo, *detalhe, *nomes; } t[] = {
#define OPCAO(pagina, chave, tipo, limite, rotulo, explicacao, nomes) {pagina, chave, rotulo, explicacao, nomes},
#include "opcoes.def"
#undef OPCAO
    };
    for(const auto &x : t) {
        OpcaoDoPs3 o = {x.pagina, x.chave, x.rotulo, x.detalhe, std::vector<Escolha>()};
        const std::string n = x.nomes;
        for(std::size_t i = 0; i < n.size();) {
            const std::size_t f = std::min(n.find('|', i), n.size()), m = n.find('=', i);
            const Escolha e = {n.substr(i, m - i), n.substr(m + 1, f - m - 1)};
            o.nomes.push_back(e);
            i = f + 1;
        }
        v.push_back(o);
    }
    return v;
}
std::string PedidoDaPagina(int pagina) {
    std::string r;
    for(const OpcaoDoPs3 &o : OpcoesDoPs3()) if(o.pagina == pagina && o.chave != "parental/passwordNumber") r += "?" + o.chave + "\n";
    return r;
}
std::string ValorDe(const Opcoes &o, const std::string &chave) { return Valor(o, chave.c_str()); }
std::string NomeDoValor(const OpcaoDoPs3 &o, const Opcoes &v) {
    const std::string x = Valor(v, o.chave.c_str());
    for(const Escolha &e : o.nomes) if(e.valor == x) return e.nome;
    return x.empty() ? "" : "Outro (" + x + ")";
}
bool Recusou(const Opcoes &r) { for(const auto &x : r) if(x.first[0] == '=' && x.second != "ok") return true; return false; }

namespace {
const struct { const char *nome, *tres, *dois; } kIdiomas[] = {
#define IDIOMA(nome, tres, dois) {nome, tres, dois},
#include "opcoes.def"
#undef IDIOMA
};
const char *const kChavesDeIdioma[3][3] = {{"bddvd/bdMenuLanguage", "bddvd/dvdMenuLanguage", 0},
    {"bddvd/bdSoundLanguage", "bddvd/dvdSoundLanguage", "video/hddSoundLanguage"}, {"bddvd/bdCaptionLanguage", "bddvd/dvdCaptionLanguage", "video/hddCaptionLanguage"}};
std::uint32_t Letras(const char *s) { std::uint32_t v = 0; while(*s) v = v << 8 | (unsigned char)*s++; return v; }  // "pt" -> 0x7074
const char *CodigoDoIdioma(int i, int k) { return k == 1 ? kIdiomas[i].dois : kIdiomas[i].tres; }
}
const std::vector<std::string> &Idiomas() {
    static std::vector<std::string> v;
    if(v.empty()) for(const auto &x : kIdiomas) v.push_back(x.nome);
    return v;
}
int IdiomaDe(const Opcoes &o, int q) {
    for(int i = 0; i < int(Idiomas().size()); ++i) {
        bool todos = true;
        for(int k = 0; k < 3; ++k) if(kChavesDeIdioma[q][k]) todos = todos && Valor(o, kChavesDeIdioma[q][k]) == Numeral(Letras(CodigoDoIdioma(i, k)));
        if(todos) return i;
    }
    return -1;
}
std::vector<std::string> LinhasDoIdioma(int q, int i) {
    std::vector<std::string> l;
    if(i >= 0 && i < int(Idiomas().size())) for(int k = 0; k < 3; ++k) if(kChavesDeIdioma[q][k]) l.push_back(Linha(kChavesDeIdioma[q][k], Letras(CodigoDoIdioma(i, k))));
    return l;
}
// Na ordem do PS3, lida dos textos do firmware 4.92.
const std::vector<std::string> &Fusos() {
    static const std::vector<std::string> v = {
    "Samoa Americana  (UTC-11)", "Ilhas Midway  (UTC-11)", "Havaí  (UTC-10)", "Alasca  (UTC-9)", "Hora do Pacífico (EUA, Canadá)  (UTC-8)",
    "Tijuana  (UTC-8)", "Hora das Montanhas (EUA, Canadá)  (UTC-7)", "Chihuahua  (UTC-7)", "San José  (UTC-6)",
    "Hora Central (EUA, Canadá)  (UTC-6)", "Cidade do México  (UTC-6)", "Quito  (UTC-5)", "Hora do Leste (EUA, Canadá)  (UTC-5)",
    "Cidade do Panamá  (UTC-5)", "Bogotá  (UTC-5)", "Lima  (UTC-5)", "Caracas  (UTC-4)", "Santiago  (UTC-4)", "Atlântico (Canadá)  (UTC-4)",
    "Porto Rico  (UTC-4)", "La Paz  (UTC-4)", "Terra Nova  (UTC-3:30)", "São Paulo  (UTC-3)", "Buenos Aires  (UTC-3)", "Açores  (UTC-1)",
    "Casablanca  (UTC)", "Dublin  (UTC)", "Lisboa  (UTC)", "Reykjavik  (UTC)", "Londres  (UTC)", "Amsterdã  (UTC+1)", "Argel  (UTC+1)",
    "Andorra la Vella  (UTC+1)", "Viena  (UTC+1)", "Windhoek  (UTC+1)", "Oslo  (UTC+1)", "Copenhagen  (UTC+1)", "Zagreb  (UTC+1)",
    "Sarajevo  (UTC+1)", "San Marino  (UTC+1)", "Skopje  (UTC+1)", "Estocolmo  (UTC+1)", "Túnis  (UTC+1)", "Tirana  (UTC+1)", "Paris  (UTC+1)",
    "Valletta  (UTC+1)", "Vaduz  (UTC+1)", "Budapeste  (UTC+1)", "Bratislava  (UTC+1)", "Praga  (UTC+1)", "Bruxelas  (UTC+1)", "Belgrado  (UTC+1)",
    "Berlim  (UTC+1)", "Berna  (UTC+1)", "Madri  (UTC+1)", "Mônaco  (UTC+1)", "Ljubljana  (UTC+1)", "Luxemburgo  (UTC+1)", "Roma  (UTC+1)",
    "Varsóvia  (UTC+1)", "Atenas  (UTC+2)", "Amã  (UTC+2)", "Istambul  (UTC+2)", "Jerusalém  (UTC+2)", "Cairo  (UTC+2)", "Kiev  (UTC+2)",
    "Sofia  (UTC+2)", "Damasco  (UTC+2)", "Tallinn  (UTC+2)", "Nicósia  (UTC+2)", "Vilnius  (UTC+2)", "Bucareste  (UTC+2)", "Beirute  (UTC+2)",
    "Helsinki  (UTC+2)", "Minsk  (UTC+2)", "Joanesburgo  (UTC+2)", "Riga  (UTC+2)", "Cidade do Kuwait  (UTC+3)", "Bagdá  (UTC+3)", "Manama  (UTC+3)",
    "Moscou  (UTC+3)", "Riyadh  (UTC+3)", "Teerã  (UTC+3:30)", "Abu Dhabi  (UTC+4)", "Yerevan  (UTC+4)", "Tbilisi  (UTC+4)", "Baku  (UTC+4)",
    "Muscat  (UTC+4)", "Cabul  (UTC+4:30)", "Karachi  (UTC+5)", "Tashkent  (UTC+5)", "Bishkek  (UTC+5)", "Calcutá  (UTC+5:30)",
    "Katmandu  (UTC+5:45)", "Astana  (UTC+6)", "Dhaka  (UTC+6)", "Bangcoc  (UTC+7)", "Kuala Lumpur  (UTC+8)", "Cingapura  (UTC+8)",
    "Taipei  (UTC+8)", "Perth  (UTC+8)", "Pequim  (UTC+8)", "Hong Kong  (UTC+8)", "Seul  (UTC+9)", "Tóquio  (UTC+9)", "Adelaide  (UTC+9:30)",
    "Sydney  (UTC+10)", "Wellington  (UTC+12)", "Suva  (UTC+12)", "Samoa  (UTC+13)"
    };
    return v;
}
const std::vector<std::string> &Importacoes() {
    static const std::vector<std::string> v = {"AAC 80 kbps", "AAC 96 kbps", "AAC 128 kbps", "AAC 160 kbps", "AAC 192 kbps", "AAC 256 kbps", "AAC 320 kbps",
        "MP3 96 kbps", "MP3 112 kbps", "MP3 128 kbps", "MP3 160 kbps", "MP3 192 kbps", "MP3 224 kbps", "MP3 256 kbps"};
    return v;
}
int ImportacaoDe(const Opcoes &o) {
    const int c = Numero(o, "music/codec"), q = Numero(o, c == 1 ? "music/bitRateMp3" : "music/bitRateAac");
    return (c == 0 || c == 1) && q >= 0 && q <= 6 ? c * 7 + q : -1;
}
std::vector<std::string> LinhasDaImportacao(int i) {
    std::vector<std::string> l;
    if(i < 0 || i >= int(Importacoes().size())) return l;
    l.push_back(Linha("music/codec", i / 7));
    l.push_back(Linha(i >= 7 ? "music/bitRateMp3" : "music/bitRateAac", i % 7));
    return l;
}
const std::vector<Pais> &Paises() {
    static const std::vector<Pais> v = {{"Brasil", "BR"}, {"Portugal", "PT"}, {"Estados Unidos", "US"}, {"Argentina", "AR"}, {"México", "MX"}, {"Canadá", "CA"},
        {"Reino Unido", "GB"}, {"Espanha", "ES"}, {"França", "FR"}, {"Itália", "IT"}, {"Alemanha", "DE"}, {"Japão", "JP"}};
    return v;
}
int PaisDe(const Opcoes &o) {
    for(std::size_t i = 0; i < Paises().size(); ++i) if(Valor(o, "parental/dvdRegion") == Numeral(Letras(Paises()[i].sigla))) return int(i);
    return -1;
}
std::string LinhaDoPais(int i) { return Linha("parental/dvdRegion", Letras(Paises()[i].sigla)); }

bool LerResposta(const std::string &texto, const std::string &numero, Opcoes &o, std::vector<RedeSemFio> &redes) {
    std::size_t i = texto.find('\n');
    if(i == std::string::npos || texto.substr(0, i) != numero) return false;
    bool procura = false;
    for(++i; i < texto.size();) {
        std::size_t f = texto.find('\n', i);
        if(f == std::string::npos) f = texto.size();
        const std::string l = texto.substr(i, f - i);
        const std::size_t t = l.find('\t');
        i = f + 1;
        if(l == "!procurar") { procura = true; redes.clear(); continue; }
        if(t == std::string::npos) continue;
        const std::string n = l.substr(0, t), v = l.substr(t + 1);
        if(!procura) { o[n] = v; continue; }
        bool ja = false;  // a mesma rede aparece uma vez por antena
        for(const RedeSemFio &r : redes) ja = ja || r.nome == n;
        if(!ja && !n.empty()) { const RedeSemFio r = {n, std::atoi(v.c_str())}; redes.push_back(r); }
    }
    return true;
}

bool EnderecoIp(const std::string &s) { std::uint32_t ip; return Partir(s, ip) && ip >> 24 != 0 && ip >> 24 < 224; }
bool MascaraDeRede(const std::string &s) {
    std::uint32_t m;
    return Partir(s, m) && m != 0 && m != 0xFFFFFFFF && ((~m + 1) & ~m) == 0;
}
bool LerProxy(const std::string &s, std::string &servidor, int &porta) {
    const std::size_t p = s.rfind(':');
    servidor = s.substr(0, p);
    porta = 8080;
    if(p != std::string::npos) { if(!SoDigitos(s.substr(p + 1)) || s.size() - p > 6) return false; porta = std::atoi(s.c_str() + p + 1); }
    for(char c : servidor) if((unsigned char)c <= ' ' || c == '/' || c == ':') return false;
    return !servidor.empty() && porta > 0 && porta < 65536;
}

std::string NomeDaSeguranca(int s) {
    switch(s) {
        case SemSenha: return "Aberta";
        case SenhaWep: return "WEP";
        case SenhaWpaTkip: case SenhaWpa: return "WPA";
        case SenhaWpa2Tkip: case SenhaWpa2: return "WPA2";
        case SenhaWpaOuWpa2: return "WPA ou WPA2";
    }
    return "Não aceita pelo PS3";
}
bool SenhaServe(int s, const std::string &k) {
    if(s == SemSenha) return true;
    bool hexa = true;
    for(char c : k) { if((unsigned char)c < ' ' || (unsigned char)c > '~') return false; hexa = hexa && std::string("0123456789abcdefABCDEF").find(c) != std::string::npos; }
    if(s == SenhaWep) return k.size() == 5 || k.size() == 13 || (hexa && (k.size() == 10 || k.size() == 26));
    return (k.size() >= 8 && k.size() <= 63) || (hexa && k.size() == 64);
}

int ResolucaoDe(const Opcoes &o) {
    if(Numero(o, "display/0/port") != 1 || Numero(o, "display/0/type") != 1) return VideoOutro;  // só o HDMI
    if(Numero(o, "display/0/setting") == 0) return VideoAutomatico;
    const std::uint32_t m = std::uint32_t(std::strtoul(Valor(o, "display/0/modeid").c_str(), 0, 10));
    // Quem usou o assistente do PS3 pode ter outra combinação: vale a maior marcada.
    return m & 0x4040 ? Video1080p : m & 0x1010 ? Video1080i : m & 0x2828 ? Video720p : VideoComum;
}
std::vector<std::string> LinhasDaResolucao(int r) {
    std::vector<std::string> l;
    if(r < VideoAutomatico || r > VideoComum) return l;
    l.push_back(Linha("display/0/modeid", kModos[r]));
    l.push_back(Linha("display/0/setting", r != VideoAutomatico));
    return l;
}

int SaidaDeSom(const Opcoes &o) {
    switch(Numero(o, "sound/0/port")) {
        case 1: return Numero(o, "sound/0/setting") == 0 ? SomAutomatico : SomHdmi;
        case 4: return SomAnalogico;
        case 8: return SomOptico;
    }
    return SomOutro;
}
// Como o assistente do PS3 deixa cada saída. As frequências são bits: 44,1 kHz 0x02 e 48 kHz 0x04.
std::vector<std::string> LinhasDoSom(int s) {
    std::vector<std::string> l;
    if(s < SomAutomatico || s > SomAnalogico) return l;
    const bool tudo = s == SomAutomatico;
    for(const char *n : {"aac", "dolbyDigital", "dts"}) l.push_back(Linha((std::string("sound/0/") + n).c_str(), tudo));
    l.push_back(Linha("sound/0/fs/2ch", tudo ? 126 : s == SomAnalogico ? 94 : 6));
    for(const char *n : {"6ch", "8ch", "dolbyTrueHd", "dolbyDigitalPlus", "dtsHdHr", "dtsHdMa"}) l.push_back(Linha((std::string("sound/0/fs/") + n).c_str(), tudo ? 126 : 0));
    l.push_back(Linha("sound/0/setting", !tudo));
    l.push_back(Linha("sound/0/port", s == SomOptico ? 8 : s == SomAnalogico ? 4 : 1));
    return l;
}

std::string VersaoNaLista(const std::string &t) {
    std::string r;
    const std::string chave = ";SystemSoftwareVersion=";
    for(std::size_t p = t.find(chave); p != std::string::npos; p = t.find(chave, p + 1)) {
        const std::string v = t.substr(p + chave.size(), 4);
        if(v.size() == 4 && v[1] == '.' && SoDigitos(v.substr(0, 1) + v.substr(2)) && v > r) r = v;
    }
    return r;
}

std::string VersaoDoPup(Leitor &f) {
    unsigned char c[48], e[32];
    if(!f.Ler(0, c, sizeof c) || std::string((const char *)c, 5) != "SCEUF") return "";
    const std::uint64_t n = De64(c + 24);
    for(std::uint64_t i = 0; i < n && i < 64; ++i) {
        if(!f.Ler(48 + i * 32, e, sizeof e)) return "";
        const std::uint64_t pos = De64(e + 8), tam = De64(e + 16);
        if(De64(e) != 0x100) continue;  // version.txt
        char v[17] = "";
        if(tam < 4 || !f.Ler(pos, v, std::size_t(tam < 16 ? tam : 16))) return "";
        return Aparar(v);
    }
    return "";
}

}
