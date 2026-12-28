#include "json.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace martini {

struct LeitorJson {
    const char *p, *fim, *inicio;
    const char *erro;
    int valores;

    void Pular() { while(p < fim && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) ++p; }
    bool Falha(const char *e) { if(!erro) erro = e; return false; }

    static void Utf8(std::string &s, std::uint32_t c) {
        if(c < 0x80) s += char(c);
        else if(c < 0x800) { s += char(0xC0 | c >> 6); s += char(0x80 | (c & 63)); }
        else if(c < 0x10000) { s += char(0xE0 | c >> 12); s += char(0x80 | (c >> 6 & 63)); s += char(0x80 | (c & 63)); }
        else { s += char(0xF0 | c >> 18); s += char(0x80 | (c >> 12 & 63)); s += char(0x80 | (c >> 6 & 63)); s += char(0x80 | (c & 63)); }
    }

    bool Hex4(std::uint32_t &v) {
        if(fim - p < 4) return Falha("texto cortado");
        v = 0;
        for(int i = 0; i < 4; ++i) {
            const char c = *p++;
            const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if(d < 0) return Falha("código \\u inválido");
            v = v << 4 | std::uint32_t(d);
        }
        return true;
    }

    bool Texto(std::string &s) {
        ++p;  // aspas
        while(p < fim && *p != '"') {
            if(*p != '\\') {
                const char *a = p;
                while(p < fim && *p != '"' && *p != '\\') ++p;
                s.append(a, p - a);
                continue;
            }
            if(++p >= fim) break;
            const char c = *p++;
            switch(c) {
                case 'n': s += '\n'; break;
                case 't': s += '\t'; break;
                case 'r': s += '\r'; break;
                case 'b': s += '\b'; break;
                case 'f': s += '\f'; break;
                case 'u': {
                    std::uint32_t v, b;
                    if(!Hex4(v)) return false;
                    if(v >= 0xD800 && v < 0xDC00 && fim - p >= 6 && p[0] == '\\' && p[1] == 'u') {
                        p += 2;
                        if(!Hex4(b)) return false;
                        v = 0x10000 + ((v - 0xD800) << 10) + ((b - 0xDC00) & 0x3FF);
                    }
                    Utf8(s, v);
                    break;
                }
                default: s += c;
            }
        }
        if(p >= fim) return Falha("texto sem aspas no fim");
        ++p;
        return true;
    }

    bool Valor(Json &j, int nivel) {
        Pular();
        if(p >= fim) return Falha("terminou antes da hora");
        if(++valores > 250000) return Falha("lista grande demais");  // cabe na memória do PS3
        if(nivel > 32) return Falha("níveis demais");
        if(*p == '"') { j.tipo_ = Json::Texto; return Texto(j.txt_); }
        if(*p == '{' || *p == '[') {
            const bool obj = *p++ == '{';
            j.tipo_ = obj ? Json::Objeto : Json::Lista;
            const char fecha = obj ? '}' : ']';
            for(;;) {
                Pular();
                if(p < fim && *p == fecha) { ++p; return true; }  // vírgula sobrando é aceita
                if(obj) {
                    if(p >= fim || *p != '"') return Falha("esperava o nome de um campo");
                    j.campos_.push_back(std::pair<std::string, Json>());
                    if(!Texto(j.campos_.back().first)) return false;
                    Pular();
                    if(p >= fim || *p != ':') return Falha("esperava ':'");
                    ++p;
                    if(!Valor(j.campos_.back().second, nivel + 1)) return false;
                } else {
                    j.lista_.push_back(Json());
                    if(!Valor(j.lista_.back(), nivel + 1)) return false;
                }
                Pular();
                if(p < fim && *p == ',') { ++p; continue; }
                if(p < fim && *p == fecha) { ++p; return true; }
                return Falha("esperava ',' ou o fechamento");
            }
        }
        const char *a = p;
        while(p < fim && std::strchr(",]} \t\r\n:", *p) == 0) ++p;
        const std::string t(a, p - a);
        if(t == "true" || t == "false") { j.tipo_ = Json::Logico; j.num_ = t == "true"; return true; }
        if(t == "null") return true;
        char *f = 0;
        j.num_ = strtod(t.c_str(), &f);
        if(t.empty() || *f) { p = a; return Falha("valor desconhecido"); }
        j.tipo_ = Json::Numero;
        return true;
    }
};

bool Json::Ler(const std::string &t, Json &saida, std::string &erro) {
    LeitorJson l;
    l.inicio = l.p = t.data();
    l.fim = t.data() + t.size();
    l.erro = 0;
    l.valores = 0;
    if(t.compare(0, 3, "\xEF\xBB\xBF") == 0) l.p += 3;
    saida = Json();
    bool ok = l.Valor(saida, 0);
    if(ok) { l.Pular(); while(l.p < l.fim && *l.p == 0) ++l.p; if(l.p < l.fim) ok = l.Falha("sobrou texto depois do fim"); }
    if(!ok) {
        int linha = 1;
        for(const char *q = l.inicio; q < l.p; ++q) linha += *q == '\n';
        char n[24];
        snprintf(n, sizeof n, " (linha %d)", linha);
        erro = std::string(l.erro ? l.erro : "JSON inválido") + n;
        saida = Json();
    }
    return ok;
}

const Json &Json::operator[](const char *chave) const {
    static const Json vazio;
    for(std::size_t i = 0; i < campos_.size(); ++i) if(campos_[i].first == chave) return campos_[i].second;
    return vazio;
}

std::uint64_t Json::Num(std::uint64_t padrao) const {
    if(tipo_ == Numero && num_ >= 0 && num_ < 9e15) return std::uint64_t(num_);
    if(tipo_ == Texto && !txt_.empty() && txt_.find_first_not_of("0123456789") == std::string::npos) return strtoull(txt_.c_str(), 0, 10);
    return padrao;
}

std::string Json::Escrever() const {
    std::string r;
    char n[40];
    switch(tipo_) {
        case Nulo: return "null";
        case Logico: return num_ != 0 ? "true" : "false";
        case Numero: snprintf(n, sizeof n, "%.0f", num_); return n;
        case Texto:
            r = "\"";
            for(char c : txt_) {
                if(c == '"' || c == '\\') { r += '\\'; r += c; }
                else if((unsigned char)c < 0x20) { snprintf(n, sizeof n, "\\u%04x", c); r += n; }
                else r += c;
            }
            return r + "\"";
        case Lista:
            r = "[";
            for(std::size_t i = 0; i < lista_.size(); ++i) r += (i ? "," : "") + lista_[i].Escrever();
            return r + "]";
        case Objeto:
            r = "{";
            for(std::size_t i = 0; i < campos_.size(); ++i)
                r += (i ? ",\n" : "\n") + Json(campos_[i].first).Escrever() + ":" + campos_[i].second.Escrever();
            return r + "\n}";
    }
    return r;
}

}
