// Teclado próprio, no lugar do teclado do sistema. Os atalhos seguem os do PS5.
#include "telas.hpp"
#include "../ps3/som.hpp"

#include <algorithm>
#include <cmath>
#include "../core/texto.hpp"

namespace martini {
namespace {

enum Acao { Digitar, Maiuscula, Simbolos, CursorEsq, CursorDir, Apagar, Concluir };
struct Tecla { int linha; float x, w; std::string valor; Acao acao; u32 botao; std::string rotulo; };

bool g_usado = false;  // desde o último HouveTeclado
bool g_aberto = false, g_endereco = false, g_simbolos = false;
int g_maiuscula = 0;               // 0 minúscula, 1 só a próxima, 2 presa
std::string g_titulo, g_texto;
std::size_t g_cursor = 0;          // em bytes, sempre no começo de uma letra
std::vector<Tecla> g_teclas;
int g_foco = 0;
float g_coluna = 0, g_entra = 0, g_segura = 0, g_pisca = 0;
std::vector<std::string> g_acentos;  // abertos ao segurar X; vazio quando fechado
int g_acento = 0;
bool g_podeAcento = false;

const float kUnidade = 66, kVao = 6, kAltura = 46, kPasso = 52;
const std::size_t kMaxTexto = 255;

std::vector<std::string> Letras(const std::string &s) {
    std::vector<std::string> r;
    for(std::size_t i = 0; i < s.size();) {
        std::size_t f = i + 1;
        while(f < s.size() && (u8(s[f]) & 0xC0) == 0x80) ++f;
        r.push_back(s.substr(i, f - i));
        i = f;
    }
    return r;
}
std::string Maior(std::string s) {
    if(s.size() == 1 && s[0] >= 'a' && s[0] <= 'z') s[0] -= 32;
    else if(s.size() == 2 && u8(s[0]) == 0xC3 && u8(s[1]) >= 0xA0 && u8(s[1]) != 0xB7) s[1] = char(u8(s[1]) - 0x20);
    return s;
}
const char *Acentos(char c) {
    switch(c) {
        case 'a': return "áàâãä"; case 'e': return "éèêë"; case 'i': return "íìîï";
        case 'o': return "óòôõö"; case 'u': return "úùûü"; case 'c': return "ç"; case 'n': return "ñ";
    }
    return "";
}

std::size_t Antes(std::size_t i) { while(i > 0 && (u8(g_texto[--i]) & 0xC0) == 0x80) {} return i; }
std::size_t Depois(std::size_t i) { if(i < g_texto.size()) ++i; while(i < g_texto.size() && (u8(g_texto[i]) & 0xC0) == 0x80) ++i; return i; }

void Inserir(const std::string &s) {
    g_pisca = 0;
    // Trocar de protocolo não deve deixar dois no endereço.
    if(s == "https://" || s == "http://") {
        const std::size_t p = g_texto.find("://");
        const std::size_t n = p == std::string::npos ? 0 : p + 3;
        g_texto = s + g_texto.substr(n);
        g_cursor = s.size() + (g_cursor > n ? g_cursor - n : 0);
        return;
    }
    if(g_texto.size() + s.size() > kMaxTexto) return;
    g_texto.insert(g_cursor, s);
    g_cursor += s.size();
}
void ApagarLetra() {
    g_pisca = 0;
    const std::size_t a = Antes(g_cursor);
    g_texto.erase(a, g_cursor - a);
    g_cursor = a;
}

void Montar() {
    static const char *letras[] = {"1234567890", "qwertyuiop", "asdfghjklç", "zxcvbnm,.-"};
    static const char *ende[] = {"1234567890", "qwertyuiop", "asdfghjkl/", "zxcvbnm.-_"};
    static const char *simb[] = {"1234567890", "!@#$%&*()_", "-+=/\\:;'\"?", ",.<>[]{}|~"};
    const char **p = g_simbolos ? simb : g_endereco ? ende : letras;
    g_teclas.clear();
    int l = 0;
    const auto linha = [&](const std::vector<Tecla> &t) {
        float x = 0;
        for(Tecla k : t) { k.linha = l; k.x = x; x += k.w; g_teclas.push_back(k); }
        ++l;
    };
    std::vector<Tecla> t;
    if(g_endereco) {
        static const struct { const char *s; float w; } atalhos[] = {{"https://", 1.5f}, {"http://", 1.4f}, {"www.", 1.15f}, {".com", 1.15f}, {".com.br", 1.45f}, {"github.com/", 2.05f}, {".json", 1.3f}};
        for(const auto &q : atalhos) t.push_back(Tecla{0, 0, q.w, q.s, Digitar, 0, q.s});
        linha(t);
    }
    for(int i = 0; i < 4; ++i) {
        t.clear();
        for(const std::string &s : Letras(p[i])) { const std::string v = g_maiuscula ? Maior(s) : s; t.push_back(Tecla{0, 0, 1, v, Digitar, 0, v}); }
        linha(t);
    }
    t.clear();
    t.push_back(Tecla{0, 0, 1.25f, "", Maiuscula, BL2, g_maiuscula == 2 ? "AA" : "Aa"});
    t.push_back(Tecla{0, 0, 1.25f, "", Simbolos, BL3, g_simbolos ? "abc" : "@#"});
    t.push_back(Tecla{0, 0, 1, "", CursorEsq, BL1, "<"});
    t.push_back(Tecla{0, 0, 1, "", CursorDir, BR1, ">"});
    t.push_back(Tecla{0, 0, 1.75f, " ", Digitar, BTriangulo, "Espaço"});
    t.push_back(Tecla{0, 0, 1.75f, "", Apagar, BQuadrado, "Apagar"});
    t.push_back(Tecla{0, 0, 2, "", Concluir, BR2, "Concluir"});
    linha(t);
    g_foco = std::min(g_foco, int(g_teclas.size()) - 1);
}

void Andar(int dl, int dc) {
    const Tecla &a = g_teclas[g_foco];
    const int linhas = g_teclas.back().linha + 1, n = int(g_teclas.size());
    if(dc) {
        const int k = g_foco + dc;
        if(k >= 0 && k < n && g_teclas[k].linha == a.linha) g_foco = k;
        else { int f = g_foco; while(f - dc >= 0 && f - dc < n && g_teclas[f - dc].linha == a.linha) f -= dc; g_foco = f; }  // dá a volta na linha
        g_coluna = g_teclas[g_foco].x + g_teclas[g_foco].w / 2;
        return;
    }
    const int l = (a.linha + dl + linhas) % linhas;
    float melhor = 1e9f;
    for(int i = 0; i < n; ++i) if(g_teclas[i].linha == l) {
        const float d = std::fabs(g_teclas[i].x + g_teclas[i].w / 2 - g_coluna);
        if(d < melhor - 0.01f) { melhor = d; g_foco = i; }
    }
}

// Devolve verdadeiro quando o texto está pronto.
bool Executar(Acao a, const std::string &valor) {
    switch(a) {
        case Digitar:
            Inserir(valor);
            if(g_maiuscula == 1 && valor != " ") { g_maiuscula = 0; Montar(); }
            break;
        case Maiuscula: g_maiuscula = (g_maiuscula + 1) % 3; Montar(); break;
        case Simbolos: g_simbolos = !g_simbolos; Montar(); break;
        case CursorEsq: g_cursor = Antes(g_cursor); g_pisca = 0; break;
        case CursorDir: g_cursor = Depois(g_cursor); g_pisca = 0; break;
        case Apagar: ApagarLetra(); break;
        case Concluir: return true;
    }
    return false;
}

int Tratar(u32 b) {  // 0 continua, 1 concluiu, -1 desistiu
    if(!g_acentos.empty()) {
        const int n = int(g_acentos.size());
        if(b & BEsq) g_acento = (g_acento + n - 1) % n;
        if(b & BDir) g_acento = (g_acento + 1) % n;
        if(b & BX) { ApagarLetra(); Inserir(g_acentos[g_acento]); g_acentos.clear(); }
        else if(b & (BO | BCima | BBaixo)) g_acentos.clear();
        return 0;
    }
    if(b & BCima) Andar(-1, 0);
    if(b & BBaixo) Andar(1, 0);
    if(b & BEsq) Andar(0, -1);
    if(b & BDir) Andar(0, 1);
    if(b & BO) return -1;
    if(b & BStart) return 1;
    for(const Tecla &t : g_teclas) if(t.botao && (b & t.botao)) return Executar(t.acao, std::string(t.valor)) ? 1 : 0;  // a cópia sobrevive ao Montar
    if(b & BX) {
        const Tecla t = g_teclas[g_foco];
        g_segura = 0;
        g_podeAcento = t.acao == Digitar && t.valor.size() == 1;
        if(Executar(t.acao, t.valor)) return 1;
        if(g_podeAcento) {
            const bool alta = t.valor[0] >= 'A' && t.valor[0] <= 'Z';
            g_podeAcento = *Acentos(alta ? char(t.valor[0] + 32) : t.valor[0]) != 0;
        }
    }
    return 0;
}

// Segurar X numa vogal, no C ou no N mostra as versões acentuadas da letra recém-digitada.
void VerSeSegura(float dt) {
    if(!g_podeAcento || !g_acentos.empty()) return;
    if(!(BotoesSegurados() & BX)) { g_podeAcento = false; return; }
    g_segura += dt;
    if(g_segura < 0.4f || g_cursor == 0) return;
    const char c = g_texto[g_cursor - 1];
    const bool alta = c >= 'A' && c <= 'Z';
    g_acentos = Letras(Acentos(alta ? char(c + 32) : c));
    if(alta) for(std::string &s : g_acentos) s = Maior(s);
    g_acento = 0;
    g_podeAcento = false;
}

void Campo(float x, float y, float w) {
    Vidro(x, y, w, 50, 14, 0.3f, g_entra);
    // Começa na letra que deixa o cursor à vista.
    const float cabe = w - 44;
    std::size_t ini = 0;
    while(ini < g_cursor && LarguraTexto(FMedia, g_texto.substr(ini, g_cursor - ini)) > cabe) ini = Depois(ini);
    std::size_t fim = g_cursor;
    while(fim < g_texto.size() && LarguraTexto(FMedia, g_texto.substr(ini, Depois(fim) - ini)) <= cabe) fim = Depois(fim);
    const float ty = y + (50 - AlturaLinha(FMedia)) / 2;
    Texto(FMedia, x + 20, ty, g_texto.substr(ini, fim - ini), ComAlfa(kTexto, g_entra));
    if(std::fmod(g_pisca, 1.0f) < 0.55f) Ret(x + 21 + LarguraTexto(FMedia, g_texto.substr(ini, g_cursor - ini)), y + 12, 2, 26, ComAlfa(kOliva, g_entra));
}

void DesenharTecla(const Tecla &t, float x, float y, bool foco) {
    const float w = t.w * kUnidade - kVao, h = kAltura;
    const bool principal = t.acao == Concluir, ligada = (t.acao == Maiuscula && g_maiuscula) || (t.acao == Simbolos && g_simbolos);
    if(principal) RetRedondo(x, y, w, h, 12, ComAlfa(kTexto, g_entra * (foco ? 1 : 0.86f)));
    else if(foco) Vidro(x, y, w, h, 12, 1, g_entra);
    else RetRedondo(x, y, w, h, 12, ComAlfa(kTexto, g_entra * (ligada ? 0.24f : t.botao || t.valor.size() > 2 ? 0.05f : 0.09f)));
    if(foco) Foco(x - (principal ? 3 : 0), y - (principal ? 3 : 0), w + (principal ? 6 : 0), h + (principal ? 6 : 0), principal ? 15 : 12, g_relogio, g_entra);
    const Fonte f = t.botao || t.valor.size() > 2 ? FPequena : FMedia;
    const float wi = t.botao ? 28 : 0, wt = LarguraTexto(f, t.rotulo), ini = x + (w - wi - wt) / 2;
    if(t.botao) DesenharBotao(t.botao, ini - 2, y + (h - 24) / 2, 24, principal ? ComAlfa(0x2A3144FF, g_entra) : ComAlfa(kTexto, g_entra * 0.8f));
    Texto(f, ini + wi, y + (h - AlturaLinha(f)) / 2, t.rotulo, ComAlfa(principal ? kEscuro : kTexto, g_entra));
}

}

bool TecladoAberto() { return g_aberto; }
bool HouveTeclado() { const bool u = g_usado; g_usado = false; return u; }

void DesenharTeclado(float dt) {
    if(!g_aberto) return;
    g_entra = Aproximar(g_entra, 1, dt, 18);
    g_pisca += dt;
    VerSeSegura(dt);
    const float w = 10 * kUnidade - kVao + 48, linhas = g_teclas.back().linha + 1, h = 122 + linhas * kPasso + 14;
    const float x = (1280 - w) / 2, y = 720 - h - 28 + (1 - g_entra) * 60;
    Cobrir(g_entra);
    Brilho(x, y + 10, w, h, 50, ComAlfa(0x000000A0, g_entra));
    Vidro(x, y, w, h, 24, 0.2f, g_entra);
    Texto(FPequena, x + 26, y + 16, g_titulo, ComAlfa(kTexto2, g_entra), w - 200);
    const std::string voltar = "Cancelar";
    const float wv = LarguraTexto(FPequena, voltar);
    DesenharBotao(BO, x + w - 26 - wv - 30, y + 15, 24, ComAlfa(kTexto, g_entra));
    Texto(FPequena, x + w - 26 - wv, y + 16, voltar, ComAlfa(kTexto2, g_entra));
    Campo(x + 24, y + 52, w - 48);
    const float tx = x + 24, ty = y + 118;
    for(int i = 0; i < int(g_teclas.size()); ++i) {
        const Tecla &t = g_teclas[i];
        DesenharTecla(t, tx + t.x * kUnidade, ty + t.linha * kPasso, i == g_foco);
    }
    if(g_acentos.empty()) return;
    const Tecla &t = g_teclas[g_foco];
    const float pw = g_acentos.size() * 56 + 12;
    const float px = std::max(x + 12, std::min(x + w - pw - 12, tx + (t.x + t.w / 2) * kUnidade - pw / 2)), py = ty + t.linha * kPasso - 66;
    Brilho(px, py + 6, pw, 60, 24, 0x000000A0);
    Vidro(px, py, pw, 60, 16, 1);
    for(int i = 0; i < int(g_acentos.size()); ++i) {
        const float cx = px + 8 + i * 56;
        if(i == g_acento) LinhaDeVidro(cx, py + 7, 52, 46, 12, true);
        Texto(FMedia, cx + (52 - LarguraTexto(FMedia, g_acentos[i])) / 2, py + 7 + (46 - AlturaLinha(FMedia)) / 2, g_acentos[i], kTexto);
    }
}

bool Teclado(const std::string &titulo, std::string &texto, bool endereco) {
#ifdef MARTINI_TESTE
    if(TextoDoRoteiro(texto)) return true;
#endif
    g_titulo = titulo;
    g_texto = texto;
    g_cursor = texto.size();
    g_endereco = endereco;
    g_simbolos = false;
    g_maiuscula = 0;
    g_acentos.clear();
    g_podeAcento = false;
    g_entra = g_pisca = 0;
    g_foco = 0;
    Montar();
    while(g_foco + 1 < int(g_teclas.size()) && g_teclas[g_foco].valor != "g") ++g_foco;  // nasce no meio do teclado
    g_coluna = g_teclas[g_foco].x + 0.5f;
    g_aberto = g_usado = true;
    Tocar(SomEntrar);
    int r = 0;
    RepetirEdicao(true);
    while(!r && !PediuSair()) {
        const u32 b = LerControle();
        if(b) {
            const auto onde = []() { return Juntar(Juntar(g_foco, u32(g_cursor)), Juntar(u32(g_texto.size() * 64 + g_acentos.size() * 8 + g_acento), g_simbolos * 4 + g_maiuscula)); };
            const u32 antes = onde();
            r = Tratar(b);
            if(r) Tocar(r > 0 ? SomEntrar : SomVoltar);
            else if(onde() != antes) Tocar(SomMover);
        }
        DesenharQuadro();
    }
    RepetirEdicao(false);
    g_aberto = false;
    if(r != 1) return false;
    texto = Aparar(g_texto);
    return true;
}

}
