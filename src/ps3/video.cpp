#include "video.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <rsx/gcm_sys.h>
#include <rsx/rsx.h>
#include <sysutil/video.h>
#include <tiny3d.h>
#include <unistd.h>
#include "sistema.hpp"

#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../../terceiros/stb/stb_truetype.h"
#pragma GCC diagnostic pop
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_THREAD_LOCALS
#define STBI_NO_SIMD
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STB_IMAGE_IMPLEMENTATION
#include "../../terceiros/stb/stb_image.h"
#ifdef MARTINI_TESTE
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../../terceiros/stb/stb_image_write.h"
#endif

namespace martini {
namespace {

float g_esc = 1;  // pixels reais por unidade
const float Z = 1.0f;

#ifdef MARTINI_TESTE
struct Medida { int vertices, lotes, trocas; float telas; } g_medida;
float g_medidaEscala = 1;  // g_medida é por quadro; |telas|: pixels pintados, em telas de 1280x720
inline void Vertice(float x, float y) { ++g_medida.vertices; tiny3d_VertexPos(x, y, Z); }
inline void Pintou(float w, float h) { g_medida.telas += w * h / (1280 * 720) * g_medidaEscala; }
inline void Trocou(float escala) { ++g_medida.trocas; g_medidaEscala = escala; }
inline void Abriu() { ++g_medida.lotes; }
#else
inline void Vertice(float x, float y) { tiny3d_VertexPos(x, y, Z); }
inline void Pintou(float, float) {}
inline void Trocou(float) {}
inline void Abriu() {}
#endif

// --- Peças: um disco e um anel por raio, uma mancha e um ponto branco, já suavizados. Ficam na mesma textura das
// letras, para que quase tudo saia em um lote só: a memória de comandos da tiny3d é pequena, e cada troca de textura pesa ---
struct Peca { float u0, v0, u1, v1; };
const int kRaios[] = {3, 6, 8, 10, 12, 14, 16, 18, 20, 24, 30, 36};
const int kNRaios = sizeof kRaios / sizeof *kRaios;
void Estado2D();
Peca g_disco[kNRaios], g_anel[kNRaios], g_mancha, g_branco;
const int kAtlasL = 2048, kFaixaDasPecas = 136;
int AltDasLetras() { return g_esc > 1.2f ? 2048 : 1024; }

struct Letra { float u0, v0, u1, v1, x, y, w, h, avanco; };
struct Tam { const char *arquivo; float tam; };
const Tam kTam[FonteTotal] = {{"forte", 15}, {"normal", 17}, {"normal", 20}, {"forte", 20}, {"normal", 25}, {"leve", 33}, {"leve", 44}};
const u32 kAvulsas[] = {0x2122, 0x20AC, 0x2192};  // ™ € →
const int kNAvulsas = sizeof kAvulsas / sizeof *kAvulsas, kNLetras = 0x17F - 0x20 + 0x27 - 0x10 + 1 + kNAvulsas;
Letra g_letras[FonteTotal][kNLetras];
float g_subida[FonteTotal], g_linha[FonteTotal];
Textura g_atlas;

int Indice(u32 c) {
    // As listas japonesas usam letras de largura dupla, que são as mesmas com outro código.
    if(c >= 0xFF01 && c <= 0xFF5E) c -= 0xFEE0;
    else if(c == 0x3000) c = ' ';
    else if(c == 0x301C) c = '~';
    if(c >= 0x20 && c < 0x17F) return int(c) - 0x20;
    if(c >= 0x2010 && c <= 0x2027) return int(c) - 0x2010 + 0x17F - 0x20;
    for(int i = 0; i < kNAvulsas; ++i) if(c == kAvulsas[i]) return kNLetras - kNAvulsas + i;
    return '?' - 0x20;
}
u32 Codigo(int i) { return i >= kNLetras - kNAvulsas ? kAvulsas[i - (kNLetras - kNAvulsas)] : i < 0x17F - 0x20 ? 0x20 + i : 0x2010 + (i - (0x17F - 0x20)); }

u32 Proximo(const std::string &s, std::size_t &i) {
    const u8 c = s[i++];
    if(c < 0x80) return c;
    const int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    u32 v = c & (0x3F >> n);
    for(int k = 0; k < n && i < s.size() && (u8(s[i]) & 0xC0) == 0x80; ++k) v = v << 6 | (s[i++] & 0x3F);
    return n ? v : '?';
}

void Usar(const Textura &t) { tiny3d_SetTextureWrap(0, t.rsx, t.larg, t.alt, t.larg * 4, TINY3D_TEX_FORMAT_A8R8G8B8, TEXTWRAP_CLAMP, TEXTWRAP_CLAMP, TEXTURE_LINEAR); }

u32 g_lote = 0;  // textura do lote de retângulos aberto; 0 é nenhum
void Fechar() { if(g_lote) tiny3d_End(); g_lote = 0; }
void Lote(const Textura &t) {
    if(g_lote == t.rsx) return;
    Fechar();
    Abriu();
    Usar(t);
    tiny3d_SetPolygon(TINY3D_QUADS);
    g_lote = t.rsx;
}
void Poligono(type_polygon tipo) { Fechar(); Abriu(); tiny3d_SetPolygon(tipo); }

void Quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, u32 cor) {
    Pintou(w, h);
    Vertice(x, y); tiny3d_VertexColor(cor); tiny3d_VertexTexture(u0, v0);
    Vertice(x + w, y); tiny3d_VertexTexture(u1, v0);
    Vertice(x + w, y + h); tiny3d_VertexTexture(u1, v1);
    Vertice(x, y + h); tiny3d_VertexTexture(u0, v1);
}

u32 Entre(u32 a, u32 b, float t) {
    if(a == b) return a;
    u32 r = 0;
    for(int s = 0; s < 32; s += 8) r |= u32((a >> s & 255) + (float(b >> s & 255) - float(a >> s & 255)) * t + 0.5f) << s;
    return r;
}

// Divide em nove: cantos do tamanho |c| e o meio esticado a partir do centro da textura. A cor vai de |cima| a |baixo|.
void Nove(const Peca &q, float x, float y, float w, float h, float c, u32 cima, u32 baixo, bool miolo = true) {
    if(c * 2 > w) c = w / 2;
    if(c * 2 > h) c = h / 2;
    const float xs[4] = {x, x + c, x + w - c, x + w}, ys[4] = {y, y + c, y + h - c, y + h};
    const float um = (q.u0 + q.u1) / 2, vm = (q.v0 + q.v1) / 2, us[4] = {q.u0, um, um, q.u1}, vs[4] = {q.v0, vm, vm, q.v1};
    u32 cor[4];
    for(int i = 0; i < 4; ++i) cor[i] = Entre(cima, baixo, (ys[i] - y) / h);
    Lote(g_atlas);
    for(int i = 0; i < 3; ++i) for(int j = 0; j < 3; ++j) {
        if((i == 1 && j == 1 && !miolo) || xs[j + 1] <= xs[j] || ys[i + 1] <= ys[i]) continue;
        Pintou(xs[j + 1] - xs[j], ys[i + 1] - ys[i]);
        Vertice(xs[j], ys[i]); tiny3d_VertexColor(cor[i]); tiny3d_VertexTexture(us[j], vs[i]);
        Vertice(xs[j + 1], ys[i]); tiny3d_VertexColor(cor[i]); tiny3d_VertexTexture(us[j + 1], vs[i]);
        Vertice(xs[j + 1], ys[i + 1]); tiny3d_VertexColor(cor[i + 1]); tiny3d_VertexTexture(us[j + 1], vs[i + 1]);
        Vertice(xs[j], ys[i + 1]); tiny3d_VertexColor(cor[i + 1]); tiny3d_VertexTexture(us[j], vs[i + 1]);
    }
}

int RaioMaisPerto(float r) {
    int m = 0;
    for(int i = 1; i < kNRaios; ++i) if(std::fabs(kRaios[i] - r) < std::fabs(kRaios[m] - r)) m = i;
    return m;
}

float Dist(float x, float y) { return std::sqrt(x * x + y * y); }
u8 Cobertura(float v) { return u8(v <= 0 ? 0 : v >= 1 ? 255 : v * 255 + 0.5f); }

// Reserva |n| x |n| pontos na faixa das peças e escreve a opacidade que |f| der para cada um.
template<class F> Peca Escrever(int &x, int n, F f) {
    const int topo = AltDasLetras() + 4;
    for(int j = 0; j < n; ++j) for(int i = 0; i < n; ++i) g_atlas.pixels[(topo + j) * kAtlasL + x + i] = 0xFFFFFF | u32(Cobertura(f(i + 0.5f - n / 2.0f, j + 0.5f - n / 2.0f))) << 24;
    const Peca p = {x / float(kAtlasL), topo / float(g_atlas.alt), (x + n) / float(kAtlasL), (topo + n) / float(g_atlas.alt)};
    x += n + 4;
    return p;
}

bool CriarPecas() {
    g_atlas = NovaTextura(kAtlasL, AltDasLetras() + kFaixaDasPecas);
    if(!g_atlas.pixels) return false;
    for(int i = AltDasLetras() * kAtlasL; i < g_atlas.alt * kAtlasL; ++i) g_atlas.pixels[i] = 0xFFFFFF;
    int x = 4;
    g_branco = Escrever(x, 8, [](float, float) { return 1.0f; });
    g_branco.u0 = g_branco.u1 = (g_branco.u0 + g_branco.u1) / 2;
    g_branco.v0 = g_branco.v1 = (g_branco.v0 + g_branco.v1) / 2;
    for(int k = 0; k < kNRaios; ++k) {
        const int n = int(std::ceil(kRaios[k] * g_esc)) * 2;
        g_disco[k] = Escrever(x, n, [n](float dx, float dy) { return n / 2.0f - Dist(dx, dy) + 0.5f; });
        // A borda do vidro, de uma unidade: o alto e a esquerda pegam a luz.
        g_anel[k] = Escrever(x, n, [n](float dx, float dy) {
            const float d = Dist(dx, dy), traco = 0.5f * g_esc - std::fabs(d - (n / 2.0f - 0.75f * g_esc)) + 0.5f;
            return std::max(0.0f, std::min(1.0f, traco)) * (0.07f + 0.35f * std::max(0.0f, 0.5f - 0.36f * (dx + dy) / d));
        });
    }
    g_mancha = Escrever(x, 128, [](float dx, float dy) { const float d = 1 - Dist(dx, dy) / 64; return d <= 0 ? 0 : d * d * (3 - 2 * d); });
    return x < kAtlasL;
}

// --- Vidro: o que está atrás, reduzido e desfocado pelo chip de vídeo ---
Textura g_cena[2];     // o fundo da tela: [0] em movimento, que já é desfocado e cabe em 640x360; [1] parado, em 1280x720
Textura g_meio[2];     // 640x360 e 320x180, de passagem
Textura g_borra[2][2]; // 160x90, que se alternam: [0] da cena e [1] do véu
int g_em[2];           // qual das duas tem o resultado
bool g_temVidro = false;
int g_qual = -1;       // cena que está valendo
u32 g_chave = 0;       // o que ela mostra
bool g_veu = false, g_coberto = false, g_semFundo = false;  // véu neste quadro; véu inteiro; este quadro só tem o véu
const u32 kTomDoVeu = 0x878787FF;

bool CriarVidro() {
    // Em 480p a cena não pode passar do tamanho da tela: o recorte do chip é o dela.
    const int l = std::min(1280, int(Video_Resolution.width)), a = std::min(720, int(Video_Resolution.height));
    g_cena[0] = NovaTextura(640, 360);
    g_cena[1] = NovaTextura(l, a);
    g_meio[0] = NovaTextura(640, 360);
    g_meio[1] = NovaTextura(320, 180);
    for(int i = 0; i < 4; ++i) g_borra[i / 2][i % 2] = NovaTextura(160, 90);
    return g_cena[0].pixels && g_cena[1].pixels && g_meio[0].pixels && g_meio[1].pixels && g_borra[0][0].pixels && g_borra[0][1].pixels && g_borra[1][0].pixels && g_borra[1][1].pixels;
}

// A tiny3d só troca o destino do desenho numa limpeza de cor.
void Alvo(const Textura &t, float larg, float alt) {
    Fechar();
    Trocou(t.larg * t.alt / (larg * alt));
    tiny3d_UserViewportSurface(1, larg, alt);
    tiny3d_ClearSurface(0xFF04060C, TINY3D_CLEAR_COLOR, t.rsx, t.larg, t.alt, t.larg * 4, CLEARSURFACE_A8R8G8B8);
    Estado2D();
}
void AlvoTela(clear_flags canais, u32 cor) {
    Fechar();
    Trocou(1);
    tiny3d_UserViewport(1, 0, 0, Video_Resolution.width / 1280.0f, g_esc, 1, 1);
    tiny3d_Clear(cor, canais);
    Estado2D();
}

void Passar(u32 rsx, int larg, int alt, int passo, const Textura &para, float desvio) {
    Alvo(para, para.larg, para.alt);
    tiny3d_SetTextureWrap(0, rsx, larg, alt, passo, TINY3D_TEX_FORMAT_A8R8G8B8, TEXTWRAP_CLAMP, TEXTWRAP_CLAMP, TEXTURE_LINEAR);
    Poligono(TINY3D_QUADS);
    const float u = desvio / para.larg, v = desvio / para.alt;
    Quad(0, 0, para.larg, para.alt, 0, 0, 1, 1, 0xFFFFFFFF);
    // Média da imagem com quatro cópias deslocadas: cada uma pesa 1/n sobre as anteriores.
    if(desvio > 0) for(int i = 0; i < 4; ++i) {
        const float du = i & 1 ? u : -u, dv = i & 2 ? v : -v;
        Quad(0, 0, para.larg, para.alt, du, dv, 1 + du, 1 + dv, 0xFFFFFF00 | (255 / (i + 2)));
    }
    tiny3d_End();
}

void Borrar(u32 rsx, int larg, int alt, int passo, int destino) {
    if(larg > 640) { Passar(rsx, larg, alt, passo, g_meio[0], 0); rsx = g_meio[0].rsx; }
    Passar(rsx, 640, 360, 640 * 4, g_meio[1], 0);
    Textura *b = g_borra[destino];
    Passar(g_meio[1].rsx, 320, 180, 320 * 4, b[0], 0);
    int em = 0;
    for(const float d : {1.5f, 2.5f, 3.5f, 4.5f}) { Passar(b[em].rsx, 160, 90, 160 * 4, b[1 - em], d); em = 1 - em; }
    g_em[destino] = em;
}

const Textura &Borrada() { return g_borra[g_veu][g_em[g_veu]]; }
bool TemVidro() { return g_temVidro && (g_veu || g_qual >= 0); }
// Sob o véu, tudo o que é vidro escurece junto.
u32 TomDoVidro(float alfa) { return ComAlfa(g_veu ? 0x6C6C6FFF : 0xCDCDD2FF, alfa); }

void TelaInteira(const Textura &t, u32 cor) {
    Lote(t);
    Quad(0, 0, 1280, 720, 0, 0, 1, 1, cor);
}

// Contorno de um retângulo arredondado, no sentido do relógio a partir do alto à esquerda.
struct Ponto { float x, y, nx, ny; };
const int kMaxPontos = 260;
int Contornar(float x, float y, float w, float h, float r, bool fino, Ponto *p) {
    static const int kArco = 7;
    r = std::min(r, std::min(w, h) / 2);
    const float cx[4] = {x + r, x + w - r, x + w - r, x + r}, cy[4] = {y + r, y + r, y + h - r, y + h - r};
    int n = 0;
    for(int c = 0; c < 4; ++c) {
        for(int i = 0; i < kArco; ++i) {
            const float a = 3.14159265f * (1 + c * 0.5f + i * 0.5f / (kArco - 1)), s = std::sin(a), k = std::cos(a);
            const Ponto q = {cx[c] + k * r, cy[c] + s * r, k, s};
            p[n++] = q;
        }
        if(!fino) continue;
        // Os lados retos em pedaços, para a luz poder terminar no meio de um deles.
        const Ponto a = p[n - 1];
        const float lado = c % 2 ? h - 2 * r : w - 2 * r, dx = c == 0 ? 1 : c == 2 ? -1 : 0, dy = c == 1 ? 1 : c == 3 ? -1 : 0;
        const int m = int(std::min(24.0f, lado / 40));
        for(int i = 1; i < m; ++i) { const Ponto q = {a.x + dx * lado * i / m, a.y + dy * lado * i / m, a.nx, a.ny}; p[n++] = q; }
    }
    return n;
}

// Preenche com a tela desfocada. Borda suavizada.
void Forma(float x, float y, float w, float h, float r, u32 cor) {
    static Ponto p[kMaxPontos];
    const int n = Contornar(x, y, w, h, r, false, p);
    const float e = 0.5f / g_esc;
    const auto ponto = [&](const Ponto &q, float d, bool some) {
        const float px = q.x + q.nx * d, py = q.y + q.ny * d;
        Vertice(px, py);
        tiny3d_VertexColor(some ? cor & 0xFFFFFF00 : cor);
        tiny3d_VertexTexture(px / 1280, py / 720);
    };
    Pintou(w, h);
    Fechar();
    Usar(Borrada());
    Poligono(TINY3D_POLYGON);
    for(int i = 0; i < n; ++i) ponto(p[i], -e, false);
    tiny3d_End();
    Poligono(TINY3D_TRIANGLE_STRIP);
    for(int i = 0; i <= n; ++i) { ponto(p[i % n], -e, false); ponto(p[i % n], e, true); }
    tiny3d_End();
}

// Traço ao longo do contorno, de |de| a |ate| para fora. |alfa| recebe o ponto e a posição 0..1 na volta.
template<class F> void Traco(const Ponto *p, int n, float de, float ate, F alfa) {
    static float a[kMaxPontos + 1];
    float volta = 0, anda = 0;
    for(int i = 0; i < n; ++i) volta += std::sqrt((p[(i + 1) % n].x - p[i].x) * (p[(i + 1) % n].x - p[i].x) + (p[(i + 1) % n].y - p[i].y) * (p[(i + 1) % n].y - p[i].y));
    for(int i = 0; i <= n; ++i) {
        const Ponto &q = p[i % n], &s = p[(i + 1) % n];
        a[i] = alfa(q, anda / volta);
        anda += std::sqrt((s.x - q.x) * (s.x - q.x) + (s.y - q.y) * (s.y - q.y));
    }
    const float e = 0.5f / g_esc, d[4] = {de - e, de + e, ate - e, ate + e};
    for(int k = 0; k < 3; ++k) {
        Poligono(TINY3D_TRIANGLE_STRIP);
        for(int i = 0; i <= n; ++i) for(int j = 0; j < 2; ++j) {
            const Ponto &q = p[i % n];
            const int m = k + j;
            Vertice(q.x + q.nx * d[m], q.y + q.ny * d[m]);
            tiny3d_VertexColor(ComAlfa(0xFFFFFFFF, m == 0 || m == 3 ? 0 : a[i]));
        }
        tiny3d_End();
    }
}

bool CriarLetras() {
    const int L = kAtlasL, A = AltDasLetras();
    std::vector<u8> mapa(L * A);
    stbtt_pack_context pc;
    if(!stbtt_PackBegin(&pc, &mapa[0], L, A, 0, 2, 0)) return false;
    std::vector<int> cod(kNLetras);
    for(int i = 0; i < kNLetras; ++i) cod[i] = Codigo(i);
    std::vector<stbtt_packedchar> pac(kNLetras);
    for(int f = 0; f < FonteTotal; ++f) {
        std::string ttf;
        if(!LerArquivo(std::string(kPasta) + "/fontes/" + kTam[f].arquivo + ".ttf", ttf)) return false;
        stbtt_pack_range r;
        memset(&r, 0, sizeof r);
        r.font_size = -kTam[f].tam * g_esc;  // negativo: tamanho do corpo da letra, e não da linha
        r.array_of_unicode_codepoints = &cod[0];
        r.num_chars = kNLetras;
        r.chardata_for_range = &pac[0];
        if(!stbtt_PackFontRanges(&pc, (const u8 *)ttf.data(), 0, &r, 1)) { Registrar("fonte %d não coube no atlas", f); return false; }
        stbtt_fontinfo info;
        stbtt_InitFont(&info, (const u8 *)ttf.data(), 0);
        int sobe, desce, vao;
        stbtt_GetFontVMetrics(&info, &sobe, &desce, &vao);
        const float e = stbtt_ScaleForMappingEmToPixels(&info, kTam[f].tam);
        g_subida[f] = sobe * e;
        g_linha[f] = (sobe - desce + vao) * e;
        for(int i = 0; i < kNLetras; ++i) {
            const stbtt_packedchar &p = pac[i];
            Letra &l = g_letras[f][i];
            l.u0 = p.x0 / float(L); l.v0 = p.y0 / float(g_atlas.alt); l.u1 = p.x1 / float(L); l.v1 = p.y1 / float(g_atlas.alt);
            l.x = p.xoff / g_esc; l.y = p.yoff / g_esc; l.w = (p.x1 - p.x0) / g_esc; l.h = (p.y1 - p.y0) / g_esc;
            l.avanco = p.xadvance / g_esc;
        }
    }
    stbtt_PackEnd(&pc);
    for(int i = 0; i < L * A; ++i) g_atlas.pixels[i] = 0xFFFFFF | u32(mapa[i]) << 24;
    return true;
}

}

Textura NovaTextura(int larg, int alt) {
    Textura t;
    t.pixels = (u32 *)tiny3d_AllocTexture(larg * alt * 4);
    if(!t.pixels) { Registrar("sem memória de vídeo para %dx%d", larg, alt); return t; }
    t.rsx = tiny3d_TextureOffset((void *)t.pixels);
    t.larg = larg;
    t.alt = alt;
    return t;
}

bool CarregarPng(const std::string &arquivo, Textura &t) {
    std::string d;
    int w, h, c;
    if(!LerArquivo(arquivo, d)) return false;
    u8 *p = stbi_load_from_memory((const u8 *)d.data(), d.size(), &w, &h, &c, 4);
    if(!p) return false;
    t = NovaTextura(w, h);
    if(t.pixels) for(int i = 0; i < w * h; ++i) t.pixels[i] = u32(p[i * 4 + 3]) << 24 | p[i * 4] << 16 | p[i * 4 + 1] << 8 | p[i * 4 + 2];
    stbi_image_free(p);
    return t.pixels != 0;
}

namespace {
int g_escolha = ResolucaoAutomatica;
u64 g_janela = 0, g_antes = 0, g_montando = 0;
int g_quadros = 0;
float g_fps = 0;

// Troca o sinal do console para 720p, só enquanto o Martini está aberto.
bool Passar720() {
    if(Video_Resolution.height <= 720) return false;
#ifndef MARTINI_TESTE  // o RPCS3 só declara disponível a resolução configurada nele
    if(videoGetResolutionAvailability(0, VIDEO_RESOLUTION_720, VIDEO_ASPECT_AUTO, 0) != 1) { Registrar("video: a TV não aceita 720p"); return false; }
#endif
    videoConfiguration c;
    memset(&c, 0, sizeof c);
    c.resolution = VIDEO_RESOLUTION_720;
    c.format = VIDEO_BUFFER_FORMAT_XRGB;
    c.pitch = 1280 * 4;
    c.aspect = VIDEO_ASPECT_AUTO;
    const s32 r = videoConfigure(0, &c, NULL, 0);
    if(r) { Registrar("video: 720p recusado (%x)", (unsigned)r); return false; }
    for(int i = 0; i < 150; ++i) {
        videoState e;
        if(videoGetState(0, 0, &e) == 0 && e.state != VIDEO_STATE_BUSY && e.displayMode.resolution == VIDEO_RESOLUTION_720) return true;
        usleep(20000);
    }
    Registrar("video: o console não passou para 720p");
    return false;
}
}

void ReacenderVideo() {
    videoState e;
    if(videoGetState(0, 0, &e)) return;
    videoConfiguration c;
    memset(&c, 0, sizeof c);
    c.resolution = e.displayMode.resolution;
    c.format = VIDEO_BUFFER_FORMAT_XRGB;
    c.pitch = Video_Resolution.width * 4;
    c.aspect = VIDEO_ASPECT_AUTO;
    Registrar("video: reacender %x", (unsigned)videoConfigure(0, &c, NULL, 0));
}
void EscolherResolucao(int r) { g_escolha = r; }
std::string ResolucaoAtual() { char t[16]; snprintf(t, sizeof t, "%dp", int(Video_Resolution.height)); return t; }

bool IniciarVideo() {
    if(tiny3d_Init(4 * 1024 * 1024) < 0) return false;
    // A tiny3d desenha no tamanho que o console estiver usando ao abrir.
    if(g_escolha == Resolucao720 && Passar720()) { tiny3d_Exit(); if(tiny3d_Init(4 * 1024 * 1024) < 0) return false; }
    g_esc = Video_Resolution.height / 720.0f;
    Registrar("video: %dx%d", Video_Resolution.width, Video_Resolution.height);
    if(!CriarPecas()) return false;
    g_temVidro = CriarVidro();
    return true;
}
bool IniciarTexto() { return CriarLetras(); }

bool ComecarCena(bool parada, u32 estado) {
    if(!g_temVidro || (g_qual == int(parada) && g_chave == estado)) return false;
    g_qual = parada;
    g_chave = estado;
    Alvo(g_cena[parada], 1280, 720);
    return true;
}
void TerminarCena() {
    const Textura &t = g_cena[g_qual];
    Borrar(t.rsx, t.larg, t.alt, t.larg * 4, 0);
}

void ComecarQuadro(u32 fundo, bool soVeu) {
    g_semFundo = soVeu && g_coberto;
    g_veu = g_coberto = false;
    AlvoTela(TINY3D_CLEAR_ALL, fundo >> 8 | 0xFF000000);
    if(g_semFundo || g_qual < 0) return;
    tiny3d_BlendFunc(0, blend_src_func(0), blend_dst_func(0), blend_func(0));
    TelaInteira(g_cena[g_qual], 0xFFFFFFFF);
    Fechar();
    Estado2D();
}

namespace {
void Estado2D() {
    tiny3d_AlphaTest(0, 0, TINY3D_ALPHA_FUNC_ALWAYS);
    tiny3d_BlendFunc(1, blend_src_func(TINY3D_BLEND_FUNC_SRC_RGB_SRC_ALPHA | TINY3D_BLEND_FUNC_SRC_ALPHA_ONE),
                     blend_dst_func(TINY3D_BLEND_FUNC_DST_RGB_ONE_MINUS_SRC_ALPHA | TINY3D_BLEND_FUNC_DST_ALPHA_ONE),
                     blend_func(TINY3D_BLEND_RGB_FUNC_ADD | TINY3D_BLEND_ALPHA_FUNC_ADD));
    tiny3d_Project2D();
    // Toda limpeza da tiny3d religa o teste de profundidade, que em 2D só gasta memória de vídeo.
    tiny3d_DoCmd_Space(16);
    gcmContextData *c = (gcmContextData *)tiny3d_Get_GCM_Context();
    rsxSetDepthTestEnable(c, GCM_FALSE);
    rsxSetDepthWriteEnable(c, GCM_FALSE);
}
}

void TerminarQuadro() {
    Fechar();
#ifdef MARTINI_TESTE
    static int n = 0;
    if(++n % 30 == 0) Registrar("medida: %d vertices, %d lotes, %.1f telas, %d trocas, %.1f ms", g_medida.vertices, g_medida.lotes, g_medida.telas, g_medida.trocas, (Micros() - g_antes) / 1000.0f);
    g_medida = Medida();
#endif
    const u64 pronto = Micros();
    if(g_antes) g_montando += pronto - g_antes;
    tiny3d_Flip();
    g_antes = Micros();
    if(!g_janela) g_janela = g_antes;
    ++g_quadros;
    if(g_antes - g_janela < 1000000) return;
    g_fps = g_quadros * 1000000.0f / (g_antes - g_janela);
    // Um retrato por minuto no martini.log: |montando| é a parte do processador; o resto é espera do chip de vídeo e da tela.
    static int s = 0;
#ifdef MARTINI_TESTE
    const int cada = 2;
#else
    const int cada = 60;
#endif
    if(++s % cada == 10 % cada) Registrar("video: %.1f quadros por segundo, montando em %.1f ms", g_fps, g_montando / 1000.0f / g_quadros);
    g_janela = g_antes;
    g_quadros = 0;
    g_montando = 0;
}
float QuadrosPorSegundo() { return g_fps; }

#ifdef MARTINI_TESTE
// Chamar depois de TerminarQuadro: copia o quadro que acabou de ir para a tela.
static void CopiarQuadro(std::vector<u8> &d) {
    for(int i = 0; i < 5000 && gcmGetFlipStatus() != 0; ++i) usleep(200);
    const int w = Video_Resolution.width, h = Video_Resolution.height;
    d.resize(w * h * 3);
    for(int y = 0; y < h; ++y) {
        const u32 *l = (const u32 *)((const u8 *)Video_buffer[!Video_currentBuffer] + y * Video_pitch);
        for(int x = 0; x < w; ++x) { const u32 v = l[x]; u8 *p = &d[(y * w + x) * 3]; p[0] = v >> 16; p[1] = v >> 8; p[2] = v; }
    }
}
#endif

bool FilmarQuadro(const std::string &rgb) {
#ifdef MARTINI_TESTE
    static std::vector<u8> d;
    static FILE *f = 0;
    static int n = 0;
    if(n % 300 == 0) {  // em partes: um arquivo só passaria do que o fopen daqui alcança
        char t[8];
        snprintf(t, sizeof t, ".%03d", n / 300);
        if(f) fclose(f);
        f = fopen((rgb + t).c_str(), "wb");
    }
    if(!f) return false;
    ++n;
    CopiarQuadro(d);
    return fwrite(&d[0], 1, d.size(), f) == d.size();
#else
    (void)rgb;
    return false;
#endif
}

bool SalvarQuadro(const std::string &png) {
#ifdef MARTINI_TESTE
    const int w = Video_Resolution.width, h = Video_Resolution.height;
    std::vector<u8> d;
    CopiarQuadro(d);
    stbi_write_png_compression_level = 3;
    int n = 0;
    u8 *arq = stbi_write_png_to_mem(&d[0], w * 3, w, h, 3, &n);
    const bool ok = arq && GravarArquivo(png, std::string((const char *)arq, n));
    free(arq);
    return ok;
#else
    (void)png;
    return false;
#endif
}

u32 ComAlfa(u32 cor, float a) {
    const float v = (cor & 0xFF) * (a < 0 ? 0 : a > 1 ? 1 : a);
    return (cor & 0xFFFFFF00) | u32(v + 0.5f);
}

void Cobrir(float quanto) {
    // Um menu que troca de lugar com outro não abre o véu de novo: atrás dele não há nada desenhado.
    if(g_semFundo) quanto = 1;
    g_coberto = quanto >= 1;
    if(!g_temVidro) { Ret(0, 0, 1280, 720, ComAlfa(0x04060CE0, quanto)); return; }
    if(!g_semFundo) {
        g_veu = false;
        Borrar(tiny3d_TextureOffset(Video_buffer[Video_currentBuffer]), Video_Resolution.width, Video_Resolution.height, Video_pitch, 1);
        AlvoTela(clear_flags(0x80), 0xFF000000);  // limpa só o canal alfa, que não aparece
    }
    g_veu = true;
    TelaInteira(Borrada(), ComAlfa(kTomDoVeu, quanto));
}
bool Coberto() { return g_coberto; }

void Vidro(float x, float y, float w, float h, float raio, float luz, float alfa) {
    if(alfa <= 0.004f || w <= 0 || h <= 0) return;
    if(TemVidro()) Forma(x, y, w, h, raio, TomDoVidro(alfa));
    const int k = RaioMaisPerto(std::min(raio, std::min(w, h) / 2));
    Nove(g_disco[k], x, y, w, h, raio, ComAlfa(0xFFFFFFFF, (0.12f + 0.08f * luz) * alfa), ComAlfa(0xFFFFFFFF, (0.07f + 0.08f * luz) * alfa));
    const u32 borda = ComAlfa(0xFFFFFFFF, (0.69f + 0.31f * luz) * alfa);
    Nove(g_anel[k], x, y, w, h, raio, borda, borda, false);
}

void Foco(float x, float y, float w, float h, float raio, float tempo, float alfa) {
    if(alfa <= 0.004f) return;
    static Ponto p[kMaxPontos];
    const int n = Contornar(x, y, w, h, raio, true, p);
    const float onde = std::fmod(tempo / 5, 1.0f);  // uma volta em 5 s
    Traco(p, n, -0.75f, 1.25f, [&](const Ponto &, float t) {
        float d = std::fabs(t - onde);
        d = d > 0.5f ? 1 - d : d;
        return (0.5f + 0.5f * std::max(0.0f, 1 - d / 0.2f)) * alfa;
    });
}

void FundoDesfocado(float y, float h, float cima, float baixo) {
    if(!TemVidro()) { RetGradV(0, y, 1280, h, ComAlfa(0x04060CFF, cima), ComAlfa(0x04060CFF, baixo)); return; }
    Pintou(1280, h);
    Lote(Borrada());
    const u32 c = ComAlfa(0xFFFFFFFF, cima), b = ComAlfa(0xFFFFFFFF, baixo);
    Vertice(0, y); tiny3d_VertexColor(c); tiny3d_VertexTexture(0, y / 720);
    Vertice(1280, y); tiny3d_VertexTexture(1, y / 720);
    Vertice(1280, y + h); tiny3d_VertexColor(b); tiny3d_VertexTexture(1, (y + h) / 720);
    Vertice(0, y + h); tiny3d_VertexTexture(0, (y + h) / 720);
}

void Ret(float x, float y, float w, float h, u32 cor) { RetGradV(x, y, w, h, cor, cor); }

namespace {
void Grad(float x, float y, float w, float h, u32 a, u32 b, u32 c, u32 d) {
    Pintou(w, h);
    Lote(g_atlas);
    const float u = g_branco.u0, v = g_branco.v0;
    Vertice(x, y); tiny3d_VertexColor(a); tiny3d_VertexTexture(u, v);
    Vertice(x + w, y); tiny3d_VertexColor(b); tiny3d_VertexTexture(u, v);
    Vertice(x + w, y + h); tiny3d_VertexColor(c); tiny3d_VertexTexture(u, v);
    Vertice(x, y + h); tiny3d_VertexColor(d); tiny3d_VertexTexture(u, v);
}
}
void RetGradV(float x, float y, float w, float h, u32 cima, u32 baixo) { Grad(x, y, w, h, cima, cima, baixo, baixo); }
void RetGradH(float x, float y, float w, float h, u32 e, u32 d) { Grad(x, y, w, h, e, d, d, e); }

void RetRedondo(float x, float y, float w, float h, float raio, u32 cor) {
    if((cor & 0xFF) == 0 || w <= 0 || h <= 0) return;
    Nove(g_disco[RaioMaisPerto(raio)], x, y, w, h, raio, cor, cor);
}
void Brilho(float x, float y, float w, float h, float s, u32 cor) { Nove(g_mancha, x - s, y - s, w + 2 * s, h + 2 * s, s * 2, cor, cor); }

void Imagem(const Textura &t, float x, float y, float w, float h, u32 cor) {
    if(!t.pixels || (cor & 0xFF) == 0) return;
    Lote(t);
    Quad(x, y, w, h, 0, 0, 1, 1, cor);
}

float AlturaLinha(Fonte f) { return g_linha[f]; }

float LarguraTexto(Fonte f, const std::string &s) {
    float w = 0;
    for(std::size_t i = 0; i < s.size();) w += g_letras[f][Indice(Proximo(s, i))].avanco;
    return w;
}

float Texto(Fonte f, float x, float y, const std::string &s, u32 cor, float maximo) {
    if(s.empty() || (cor & 0xFF) == 0) return 0;
    std::string corte;
    const std::string *t = &s;
    if(maximo > 0 && LarguraTexto(f, s) > maximo) {
        const float pontos = g_letras[f][Indice('.')].avanco * 3;
        float w = 0;
        for(std::size_t i = 0; i < s.size();) {
            const std::size_t a = i;
            w += g_letras[f][Indice(Proximo(s, i))].avanco;
            if(w + pontos > maximo) { corte = s.substr(0, a); break; }
        }
        while(!corte.empty() && corte[corte.size() - 1] == ' ') corte.erase(corte.size() - 1);
        corte += "...";
        t = &corte;
    }
    // Encosta no pixel real: letra em posição quebrada fica borrada.
    const auto encostar = [](float v) { v = v * g_esc + 0.5f; int i = int(v); if(v < i) --i; return i / g_esc; };  // a floor desta biblioteca é lenta
    const float base = encostar(y + g_subida[f]);
    float cx = encostar(x);
    const float ini = cx;
    Lote(g_atlas);
    for(std::size_t i = 0; i < t->size();) {
        const Letra &l = g_letras[f][Indice(Proximo(*t, i))];
        if(l.w > 0) Quad(encostar(cx + l.x), base + l.y, l.w, l.h, l.u0, l.v0, l.u1, l.v1, cor);
        cx += l.avanco;
    }
    return cx - ini;
}

int Paragrafo(Fonte f, float x, float y, float larg, int linhas, const std::string &s, u32 cor) {
    int n = 0;
    for(std::size_t i = 0; i < s.size() && n < linhas; ++n) {
        std::size_t fim = i, quebra = std::string::npos;
        float w = 0;
        while(fim < s.size() && s[fim] != '\n') {
            const std::size_t a = fim;
            if(s[fim] == ' ') quebra = fim;
            w += g_letras[f][Indice(Proximo(s, fim))].avanco;
            if(w > larg) { fim = quebra != std::string::npos ? quebra : a; break; }
        }
        const bool ultima = n + 1 == linhas && fim < s.size();
        std::string t = ultima ? s.substr(i) : s.substr(i, fim - i);
        for(char &c : t) if(c == '\n') c = ' ';
        Texto(f, x, y + n * g_linha[f] * 1.12f, t, cor, larg);
        i = fim;
        while(i < s.size() && (s[i] == ' ' || s[i] == '\n')) ++i;
    }
    return n;
}

}
