#include "texto.hpp"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace martini {

std::string Minusculas(std::string s) {
    for(char &c : s) if(c >= 'A' && c <= 'Z') c = char(c + 32);
    return s;
}

std::string Aparar(const std::string &s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

bool ComecaCom(const std::string &s, const std::string &inicio) { return s.compare(0, inicio.size(), inicio) == 0; }

bool TerminaCom(const std::string &s, const std::string &fim) {
    return s.size() >= fim.size() && Minusculas(s.substr(s.size() - fim.size())) == Minusculas(fim);
}

std::string ParaBusca(const std::string &s) {
    // Letras acentuadas de U+00C0 a U+00FF, na ordem, sem o acento.
    static const char base[] = "aaaaaaaceeeeiiiidnooooo*ouuuuypsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
    std::string r;
    for(std::size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = s[i];
        if(c == 0xC3 && i + 1 < s.size()) { r += base[(unsigned char)s[++i] & 0x3F]; continue; }
        r += (c >= 'A' && c <= 'Z') ? char(c + 32) : char(c);
    }
    return r;
}

std::string TamanhoLegivel(std::uint64_t b) {
    static const char *un[] = {"B", "KB", "MB", "GB", "TB"};
    double v = double(b);
    int u = 0;
    while(v >= 1024 && u < 4) { v /= 1024; ++u; }
    char t[32];
    snprintf(t, sizeof t, (u < 2 || v >= 100) ? "%.0f %s" : "%.1f %s", v, un[u]);
    for(char *p = t; *p; ++p) if(*p == '.') *p = ',';
    return t;
}

std::string DataCurta(const std::string &d) { return d.size() == 10 ? d.substr(8) + "/" + d.substr(5, 2) + "/" + d.substr(0, 4) : ""; }
std::string Numeral(unsigned long n) { char t[24]; snprintf(t, sizeof t, "%lu", n); return t; }
std::string DuracaoLegivel(std::uint32_t s) {
    char t[40];
    if(s < 60) snprintf(t, sizeof t, "%u s", (unsigned)s);
    else if(s < 3600) snprintf(t, sizeof t, "%u min %02u s", (unsigned)(s / 60), (unsigned)(s % 60));
    else snprintf(t, sizeof t, "%u h %02u min", (unsigned)(s / 3600), (unsigned)(s % 3600 / 60));
    return t;
}

std::string CodificarUrl(const std::string &url) {
    static const char hex[] = "0123456789ABCDEF";
    std::string r;
    for(const char ch : url) {
        const unsigned char c = ch;
        if(c <= 0x20 || c >= 0x7F || c == '"' || c == '<' || c == '>') { r += '%'; r += hex[c >> 4]; r += hex[c & 15]; }
        else r += ch;
    }
    return r;
}

std::string DecodificarUrl(const std::string &s) {
    std::string r;
    for(std::size_t i = 0; i < s.size(); ++i) {
        if(s[i] == '%' && i + 2 < s.size() && std::isxdigit((unsigned char)s[i + 1]) && std::isxdigit((unsigned char)s[i + 2])) {
            const char h[3] = {s[i + 1], s[i + 2], 0};
            r += char(strtol(h, nullptr, 16));
            i += 2;
        } else r += s[i];
    }
    return r;
}

bool EhHttp(const std::string &url) {
    const std::string i = Minusculas(url.substr(0, 8));
    return ComecaCom(i, "http://") || ComecaCom(i, "https://");
}

std::string ServidorDe(const std::string &url) {
    const auto e = url.find("://");
    std::string h = e == std::string::npos ? url : url.substr(e + 3);
    h = h.substr(0, h.find_first_of("/?#"));
    const auto arroba = h.rfind('@');
    if(arroba != std::string::npos) h.erase(0, arroba + 1);
    return Minusculas(h);
}

std::string UrlDireta(const std::string &url) {
    const std::string h = ServidorDe(url);
    if(h != "github.com" && h != "www.github.com") return url;
    const std::string limpa = url.substr(0, url.find_first_of("?#"));
    // /dono/repositorio/blob/ramo/arquivo
    std::size_t p = limpa.find("://") + 3;
    for(int i = 0; i < 3; ++i) { p = limpa.find('/', p); if(p == std::string::npos) return url; ++p; }
    if(limpa.compare(p, 5, "blob/") != 0) return url;
    return limpa.substr(0, p) + "raw/" + limpa.substr(p + 5);
}

std::string ResolverUrl(const std::string &url, const std::string &base) {
    if(url.empty()) return "";
    if(EhHttp(url)) return CodificarUrl(UrlDireta(url.substr(0, url.find('#'))));
    const auto dp = url.find(':');
    if((dp != std::string::npos && dp > 0 && url.find_first_of("/?#[ ") > dp) || !EhHttp(base)) return "";
    const std::string u = url.substr(0, url.find('#'));
    std::string dir = base.substr(0, base.find_first_of("?#"));
    const auto host = dir.find("://") + 3;
    if(ComecaCom(u, "//")) return CodificarUrl(dir.substr(0, host - 2) + u);
    const auto raiz = dir.find('/', host);
    if(!u.empty() && u[0] == '/') return CodificarUrl(dir.substr(0, raiz) + u);
    if(raiz == std::string::npos) return CodificarUrl(dir + "/" + u);
    const auto barra = dir.rfind('/');
    if(dir.find('.', barra) != std::string::npos) dir.erase(barra + 1);
    else if(dir[dir.size() - 1] != '/') dir += '/';
    return CodificarUrl(dir + u);
}

std::string NomeSeguro(const std::string &nome) {
    const auto b = nome.find_last_of("/\\");
    std::string r = Aparar(b == std::string::npos ? nome : nome.substr(b + 1));
    for(char &c : r) if((unsigned char)c < 0x20 || std::strchr(":*?\"<>|", c)) c = '_';
    if(r.size() > 120) r = r.substr(0, 110) + r.substr(r.size() - 10);
    return (r == "." || r == "..") ? std::string() : r;
}

std::string NomeDoArquivo(const std::string &url) {
    const auto h = url.find('#');
    if(h != std::string::npos) {
        const std::string n = NomeSeguro(DecodificarUrl(url.substr(h + 1)));
        if(n.find('.') != std::string::npos) return n;
    }
    std::string u = url.substr(0, url.find_first_of("?#"));
    const auto e = u.find("://");
    if(e != std::string::npos) {
        const auto b = u.find('/', e + 3);
        if(b == std::string::npos) return "";
        u = u.substr(b);
    }
    // Decodifica por último: "%2F" não pode virar pasta.
    return NomeSeguro(DecodificarUrl(u.substr(u.rfind('/') + 1)));
}

std::string Extensao(const std::string &nome) {
    const auto p = nome.rfind('.');
    return p == std::string::npos ? std::string() : Minusculas(nome.substr(p + 1));
}

std::string TituloDoArquivo(const std::string &nome) {
    std::string n = nome;
    const auto p = n.rfind('.');
    if(p != std::string::npos && p > 0 && n.size() - p <= 5) n.erase(p);
    if(TerminaCom(n, ".iso")) n.erase(n.size() - 4);  // "jogo.iso.0"
    std::string r;
    int dentro = 0;
    for(char c : n) {
        if(c == '[' || c == '(') ++dentro;
        else if(c == ']' || c == ')') { if(dentro) --dentro; }
        else if(!dentro) r += (c == '_') ? ' ' : c;
    }
    r = Aparar(r);
    return r.empty() ? n : r;
}

}
