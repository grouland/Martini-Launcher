#include "versao.hpp"

#include <algorithm>
#include <cstdlib>
#include "json.hpp"
#include "texto.hpp"

namespace martini {
namespace {

bool Digito(char c) { return c >= '0' && c <= '9'; }

// Trechos de números valem como número, para beta.10 vir depois de beta.2.
int Trechos(const std::string &a, const std::string &b) {
    const char *p = a.c_str(), *q = b.c_str();
    while(*p && *q) {
        if(Digito(*p) && Digito(*q)) {
            char *fp = 0, *fq = 0;
            const unsigned long x = strtoul(p, &fp, 10), y = strtoul(q, &fq, 10);
            if(x != y) return x < y ? -1 : 1;
            p = fp;
            q = fq;
        } else {
            if(*p != *q) return *p < *q ? -1 : 1;
            ++p;
            ++q;
        }
    }
    return (*p ? 1 : 0) - (*q ? 1 : 0);
}

bool VersaoValida(const std::string &v) {
    if(v.empty() || v.size() > 24 || !Digito(v[0])) return false;
    for(char c : v) if(!Digito(c) && !(c >= 'a' && c <= 'z') && c != '.' && c != '-') return false;
    return true;
}

bool SomaValida(const std::string &s) {
    return s.size() == 64 && s.find_first_not_of("0123456789abcdef") == std::string::npos;
}

// As notas vêm em Markdown; na tela vai só o texto.
std::string SemMarcas(const std::string &s) {
    std::string r;
    bool inicio = true;
    for(char c : s) {
        if(c == '\r' || c == '*' || c == '`' || (inicio && (c == '#' || c == ' '))) continue;
        r += c;
        inicio = c == '\n';
        if(r.size() >= 1200) break;
    }
    return Aparar(r);
}

}

int CompararVersoes(const std::string &a, const std::string &b) {
    const std::size_t ta = std::min(a.find('-'), a.size()), tb = std::min(b.find('-'), b.size());
    const int n = Trechos(a.substr(0, ta), b.substr(0, tb));
    if(n) return n;
    if(ta == a.size() || tb == b.size()) return (ta == a.size() ? 1 : 0) - (tb == b.size() ? 1 : 0);
    return Trechos(a.substr(ta), b.substr(tb));
}

Procura EscolherRelease(const std::string &texto, const std::string &atual, bool beta, const std::string &origem, Release &nova) {
    Json j;
    std::string e;
    if(!Json::Ler(texto, j, e) || !j.EhLista()) return ReleaseIlegivel;
    nova = Release();
    bool alguma = false, semPacote = false;
    // A ordem da lista é a de publicação, que pode não ser a das versões.
    for(const Json &r : j.Itens()) {
        const std::string tag = r["tag_name"].Str(), v = tag.empty() ? "" : tag.substr(1);
        if(tag[0] != 'v' || !VersaoValida(v) || r["draft"].Log()) continue;
        const bool previa = r["prerelease"].Log() || v.find('-') != std::string::npos;
        if(previa && !beta) continue;
        alguma = true;
        if(CompararVersoes(v, nova.versao.empty() ? atual : nova.versao) <= 0) continue;
        bool serve = false;
        for(const Json &a : r["assets"].Itens()) {
            const std::string url = a["browser_download_url"].Str(), soma = a["digest"].Str();
            if(a["name"].Str() != "MartiniLauncher.pkg" || !ComecaCom(url, origem) || !ComecaCom(soma, "sha256:") || !SomaValida(soma.substr(7))) continue;
            nova.versao = v;
            nova.url = url;
            nova.sha256 = soma.substr(7);
            nova.notas = SemMarcas(r["body"].Str());
            nova.tamanho = a["size"].Num();
            nova.beta = previa;
            serve = true;
            break;
        }
        semPacote = semPacote || !serve;
    }
    if(!nova.versao.empty()) return ReleaseNova;
    return semPacote ? ReleaseSemPacote : alguma ? ReleaseEmDia : ReleaseNenhuma;
}

}
