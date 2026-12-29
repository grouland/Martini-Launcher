#include "componentes.hpp"

#include <cmath>
#include "../ps3/sistema.hpp"

namespace martini {

float g_relogio = 0;
bool g_focoAceso = true;

float Aproximar(float v, float alvo, float dt, float r) {
    const float f = 1 - std::exp(-r * dt);
    v += (alvo - v) * f;
    return std::fabs(alvo - v) < 0.001f ? alvo : v;
}

float Etiqueta(float x, float y, int nota, float alfa, float alt) {
    char t[32] = "Metacritic -";
    if(nota) snprintf(t, sizeof t, "Metacritic %d", nota);
    const float w = LarguraTexto(FMini, t) + 14;
    // As faixas do Metacritic para jogos: 75 e 50.
    RetRedondo(x, y, w, alt, 5, ComAlfa(!nota ? kVidroForte : nota >= 75 ? 0x66CC33FF : nota >= 50 ? 0xFFCC33FF : 0xE5484DFF, alfa));
    Texto(FMini, x + 7, y + (alt - AlturaLinha(FMini)) / 2, t, ComAlfa(nota ? kEscuro : kTexto2, alfa));
    return w;
}

float Selo(float x, float y, const std::string &s) {
    const float w = LarguraTexto(FMini, s) + 20;
    Vidro(x, y, w, 24, 12, 0.6f);
    Texto(FMini, x + 10, y + (24 - AlturaLinha(FMini)) / 2, s, kTexto);
    return w;
}

namespace {
u32 CorDoNome(const std::string &nome) {
    static const u32 cores[] = {0x34406EFF, 0x5B3A66FF, 0x2F5D5AFF, 0x6A4636FF, 0x4A5A2CFF, 0x6B3346FF, 0x2E5378FF};
    u32 h = 5381;
    for(char c : nome) h = h * 33 + (unsigned char)c;
    return cores[h % 7];
}
}

void DesenharCapa(Capa *c, float x, float y, float w, float h, const std::string &nome, float foco, float alfa) {
    if(!g_focoAceso) foco = 0;
    const float raio = w / 8;
    if(foco > 0.01f) Brilho(x + 6, y + 10, w - 12, h - 8, 26, ComAlfa(0x000000C0, foco * alfa));
    const float v = c && c->pronta ? c->entrada : 0;
    if(!c || c->falhou) {
        const Fonte f = w > 180 ? FMedia : w > 140 ? FBotao : FMini;
        const u32 cor = CorDoNome(nome);
        RetRedondo(x, y, w, h, raio, ComAlfa(cor, alfa));
        Brilho(x + w * 0.62f, y + h * 0.1f, w * 0.2f, h * 0.2f, w * 0.14f, ComAlfa(0xFFFFFF30, alfa));
        Paragrafo(f, x + w * 0.07f, y + h * 0.12f, w * 0.86f, 3, nome, ComAlfa(kTexto, alfa * 0.92f));
    } else if(v < 1) {
        Vidro(x, y, w, h, raio, 0, alfa * (1 - v));
        if(!c->pronta) Paragrafo(w > 180 ? FCorpo : FMini, x + w * 0.09f, y + h - (w > 180 ? 62 : 46), w * 0.84f, 2, nome, ComAlfa(kTexto2, alfa));
    }
    if(v > 0) Imagem(c->arte, x, y, w, h, ComAlfa(kTexto, v * alfa));
    if(foco > 0.01f) Foco(x - 4, y - 4, w + 8, h + 8, raio + 4, g_relogio, foco * alfa);
}

void LinhaDeVidro(float x, float y, float w, float h, float raio, bool foco, float alfa) {
    const bool aceso = foco && g_focoAceso;
    Vidro(x, y, w, h, raio, aceso ? 1 : 0, alfa);
    if(aceso) Foco(x, y, w, h, raio, g_relogio, alfa);
}

void Miniatura(Capa *c, const std::string &nome, const std::string &rotulo, float x, float y, float w, float h, float alfa) {
    if(c && c->pronta) { DesenharCapa(c, x, y, w, h, "", 0, alfa); return; }
    RetRedondo(x, y, w, h, w / 8, ComAlfa(!c || c->falhou ? CorDoNome(nome) : kVidroForte, alfa));
    Texto(FBotao, x + (w - LarguraTexto(FBotao, rotulo)) / 2, y + (h - AlturaLinha(FBotao)) / 2, rotulo, ComAlfa(!c || c->falhou ? kTexto : kTexto2, alfa));
}

void Barra(float x, float y, float w, float p, u32 cor) {
    p = p < 0 ? 0 : p > 1 ? 1 : p;
    RetRedondo(x, y, w, 6, 3, kVidroForte);
    if(p > 0) RetRedondo(x, y, w * p < 6 ? 6 : w * p, 6, 3, cor);
}

void Girador(float cx, float cy, float t) {
    for(int i = 0; i < 8; ++i) {
        const float a = i * 0.7853982f, f = std::fmod(t * 1.1f - i / 8.0f + 8, 1.0f);
        RetRedondo(cx + std::cos(a) * 18 - 3.5f, cy + std::sin(a) * 18 - 3.5f, 7, 7, 3.5f, ComAlfa(kTexto, 1 - f * 0.85f));
    }
}

void Vazio(const std::string &titulo, const std::string &texto, float cx, float y) {
    Texto(FTitulo, cx - LarguraTexto(FTitulo, titulo) / 2, y, titulo, kTexto);
    std::size_t i = 0;
    for(int n = 0; i <= texto.size(); ++n) {
        std::size_t f = texto.find('\n', i);
        if(f == std::string::npos) f = texto.size();
        const std::string l = texto.substr(i, f - i);
        Texto(FCorpo, cx - LarguraTexto(FCorpo, l) / 2, y + 52 + n * 28, l, kTexto2);
        i = f + 1;
    }
}

namespace {
struct Desenho { u32 botao; const char *arquivo; Textura t; };
Desenho g_icones[] = {{BX, "a", Textura()}, {BO, "b", Textura()}, {BQuadrado, "x", Textura()}, {BTriangulo, "y", Textura()},
                    {BL1, "lb", Textura()}, {BR1, "rb", Textura()}, {BL2, "lt", Textura()}, {BR2, "rt", Textura()}, {BL3, "ls", Textura()}};

Textura g_simbolos[STotal];

struct Menu { std::string titulo, texto; std::vector<Opcao> op; int foco; };
std::vector<Menu> g_menus;
float g_abre = 0;
std::string g_recado;
bool g_recadoErro = false, g_avisou = false;
float g_recadoT = 0, g_recadoV = 0;
}

void CarregarBotoes() {
    for(Desenho &i : g_icones) CarregarPng(std::string(kPasta) + "/botoes/" + i.arquivo + ".png", i.t);
    static const char *n[] = {"jogos", "biblioteca", "trofeus", "loja", "downloads", "ajustes", "estrela", "estrela-cheia", "ps3", "ps2", "ps1", "psp", "app", "atualizar", "info", "tela", "mais", "pontos", "seta", "pacote", "ventoinha", "energia", "chave", "rede", "video", "som", "firmware", "filme", "musica", "relogio", "sistema", "cadeado", "fone", "inicio", "portados", "descobrir", "genero", "homebrew", "pasta", "certo"};
    for(int i = 0; i < STotal; ++i) {
        Textura &t = g_simbolos[i];
        // Branco também onde é transparente: a redução não escurece a borda.
        if(CarregarPng(std::string(kPasta) + "/icones/" + n[i] + ".png", t)) for(int k = 0; k < t.larg * t.alt; ++k) t.pixels[k] |= 0xFFFFFF;
    }
}

void Icone(Simbolo s, float x, float y, float tam, u32 cor) { Imagem(g_simbolos[s], x, y, tam, tam, cor); }

float BotaoDeIcone(Simbolo s, const std::string &texto, float x, float y, float alt, float aberto, bool cheio, u32 cor) {
    const float ic = int(alt * 0.5f), w = alt + (LarguraTexto(FBotao, texto) + 10) * aberto;
    if(cheio) RetRedondo(x, y, w, alt, alt / 2, kTexto);
    else Vidro(x, y, w, alt, alt / 2, 0.5f);
    Icone(s, x + (alt - ic) / 2, y + (alt - ic) / 2, ic, cheio ? kEscuro : cor);
    // Só escreve com a pílula quase aberta: antes disso o texto vazaria.
    if(aberto > 0.8f) Texto(FBotao, x + alt - 2, y + (alt - AlturaLinha(FBotao)) / 2, texto, ComAlfa(cheio ? kEscuro : kTexto, (aberto - 0.8f) * 5));
    return w;
}

void ItemLateral(Simbolo s, const std::string &texto, const std::string &fim, float y, bool ativo, bool foco, bool apagado, float alfa) {
    const float x = kMargem - 8, w = 250;
    if(foco || ativo) LinhaDeVidro(x, y, w, 46, 14, foco, alfa);
    const u32 cor = ComAlfa(foco || ativo ? kTexto : apagado ? 0xFFFFFF50 : kTexto2, alfa);
    Icone(s, x + 14, y + 12, 22, cor);
    const float wf = fim.empty() ? 0 : LarguraTexto(FPequena, fim);
    Texto(FCorpo, x + 48, y + 9, texto, cor, w - 64 - wf);
    if(wf > 0) Texto(FPequena, x + w - 16 - wf, y + 12, fim, ComAlfa(kTexto3, alfa));
}

float DesenharBotao(u32 b, float x, float y, float tam, u32 cor) {
    if(b == BStart || b == BSelect) {
        const std::string s = b == BStart ? "START" : "SELECT";
        const float w = LarguraTexto(FMini, s) + 16;
        RetRedondo(x, y + (tam - 22) / 2, w, 22, 6, ComAlfa(kTexto, 0.9f));
        Texto(FMini, x + 8, y + (tam - 22) / 2 + 2, s, kEscuro);
        return w;
    }
    for(const Desenho &i : g_icones) if(i.botao == b) Imagem(i.t, x, y, tam, tam, cor);
    return tam;
}

void Dicas(const std::vector<Dica> &d) {
    float x = 1280 - kMargem;
    for(std::size_t i = d.size(); i-- > 0;) {
        x -= LarguraTexto(FPequena, d[i].texto);
        Texto(FPequena, x, 673, d[i].texto, kTexto2);
        x -= d[i].botao == BStart || d[i].botao == BSelect ? LarguraTexto(FMini, d[i].botao == BStart ? "START" : "SELECT") + 24 : d[i].texto.empty() ? 26 : 34;
        DesenharBotao(d[i].botao, x, 670, 26);
        x -= i > 0 && d[i - 1].texto.empty() ? 4 : 26;  // botões em par ficam juntos: L1 R1
    }
}

void Rodape() {
    FundoDesfocado(606, 52, 0, 1);
    FundoDesfocado(658, 62, 1, 1);
}

void AbrirMenu(const std::string &titulo, const std::string &texto, const std::vector<Opcao> &op, int foco) {
    Menu m;
    m.titulo = titulo; m.texto = texto; m.op = op; m.foco = foco;
    if(g_menus.empty()) g_abre = 0;
    g_menus.push_back(m);
}
void Avisar(const std::string &titulo, const std::string &texto) {
    Opcao o = {"Entendi", std::function<void()>(), false};
    AbrirMenu(titulo, texto, std::vector<Opcao>(1, o));
    g_avisou = true;
}
bool ModalAberto() { return !g_menus.empty(); }
u32 Juntar(u32 a, u32 b) { return a * 31 + b + 1; }
u32 PosicaoDoModal() { return g_menus.empty() ? 0 : Juntar(u32(g_menus.size()), u32(g_menus.back().foco)); }
bool HouveAviso() { const bool h = g_avisou; g_avisou = false; return h; }

void TratarModal(u32 b) {
    if(g_menus.empty()) return;
    Menu &m = g_menus.back();
    const int n = int(m.op.size());
    if((b & BCima) && m.foco > 0) --m.foco;
    if((b & BBaixo) && m.foco + 1 < n) ++m.foco;
    if(b & BL1) m.foco = std::max(0, m.foco - 7);
    if(b & BR1) m.foco = std::max(0, std::min(n - 1, m.foco + 7));
    if(b & BO) { g_menus.pop_back(); return; }
    if(b & BX) {
        const std::function<void()> f = m.op[m.foco].acao;
        g_menus.pop_back();  // antes da ação: ela pode abrir outro menu
        if(f) f();
    }
}

void DesenharModal(float dt) {
    if(g_menus.empty()) return;
    g_abre = Aproximar(g_abre, 1, dt, 18);
    const Menu &m = g_menus.back();
    const float w = 560, linha = 52;
    const int max = 7, n = int(m.op.size());
    const int vis = n < max ? n : max;
    int ini = m.foco - max / 2;
    if(ini > n - vis) ini = n - vis;
    if(ini < 0) ini = 0;
    // Conta as linhas do texto fora da tela para saber a altura.
    const int linhas = m.texto.empty() ? 0 : Paragrafo(FCorpo, 0, -2000, w - 64, 7, m.texto, 0xFFFFFF00);
    const float ht = 78 + (linhas ? linhas * AlturaLinha(FCorpo) * 1.12f + 14 : 0), h = ht + vis * linha + 20;
    const float x = (1280 - w) / 2, y = (720 - h) / 2 + (1 - g_abre) * 24;
    Cobrir(g_abre);
    Brilho(x, y + 10, w, h, 50, ComAlfa(0x000000A0, g_abre));
    Vidro(x, y, w, h, 24, 0.2f, g_abre);
    Texto(FMedia, x + 32, y + 26, m.titulo, ComAlfa(kTexto, g_abre), w - 64);
    if(linhas) Paragrafo(FCorpo, x + 32, y + 70, w - 64, 7, m.texto, ComAlfa(kTexto2, g_abre));
    for(int i = 0; i < vis; ++i) {
        const Opcao &o = m.op[ini + i];
        const bool f = ini + i == m.foco;
        const float yy = y + ht + i * linha;
        if(f) LinhaDeVidro(x + 16, yy, w - 32, linha - 6, 14, true, g_abre);
        Texto(FCorpo, x + 34, yy + 9, o.texto, ComAlfa(o.perigo ? kErro : kTexto, g_abre), w - 70);
    }
}

void Recado(const std::string &s, bool erro) { g_avisou = g_avisou || erro; g_recado = s; g_recadoErro = erro; g_recadoT = erro ? 5 : 3; }

void DesenharRecado(float dt) {
    if(g_recadoT > 0) g_recadoT -= dt;
    g_recadoV = Aproximar(g_recadoV, g_recadoT > 0 ? 1 : 0, dt, 16);
    if(g_recadoV < 0.01f) return;
    const float w0 = LarguraTexto(FCorpo, g_recado), w = (w0 > 520 ? 520 : w0) + 62, x = kMargem, y = 656 + (1 - g_recadoV) * 60;
    Vidro(x, y, w, 48, 24, 0.5f, g_recadoV);
    RetRedondo(x + 20, y + 20, 8, 8, 4, ComAlfa(g_recadoErro ? kErro : kOliva, g_recadoV));
    Texto(FCorpo, x + 40, y + 11, g_recado, ComAlfa(kTexto, g_recadoV), 520);
}

}
