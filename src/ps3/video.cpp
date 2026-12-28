#include "video.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <rsx/gcm_sys.h>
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

// --- Peças arredondadas: um disco por raio e uma mancha, já suavizados ---
const int kRaios[] = {6, 10, 14, 20, 26, 36};
const int kNRaios = sizeof kRaios / sizeof *kRaios;
void Estado2D();
Textura g_disco[kNRaios], g_mancha;

struct Letra { float u0, v0, u1, v1, x, y, w, h, avanco; };
struct Tam { const char *arquivo; float tam; };
const Tam kTam[FonteTotal] = {{"forte", 15}, {"normal", 17}, {"normal", 20}, {"forte", 20}, {"normal", 25}, {"leve", 33}, {"leve", 44}};
const int kNLetras = 0x17F - 0x20 + 0x27 - 0x10 + 1;
Letra g_letras[FonteTotal][kNLetras];
float g_subida[FonteTotal], g_linha[FonteTotal];
Textura g_atlas;

int Indice(u32 c) {
    if(c >= 0x20 && c < 0x17F) return int(c) - 0x20;
    if(c >= 0x2010 && c <= 0x2027) return int(c) - 0x2010 + 0x17F - 0x20;
    return '?' - 0x20;
}
u32 Codigo(int i) { return i < 0x17F - 0x20 ? 0x20 + i : 0x2010 + (i - (0x17F - 0x20)); }

u32 Proximo(const std::string &s, std::size_t &i) {
    const u8 c = s[i++];
    if(c < 0x80) return c;
    const int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    u32 v = c & (0x3F >> n);
    for(int k = 0; k < n && i < s.size() && (u8(s[i]) & 0xC0) == 0x80; ++k) v = v << 6 | (s[i++] & 0x3F);
    return n ? v : '?';
}

void Usar(const Textura &t) { tiny3d_SetTextureWrap(0, t.rsx, t.larg, t.alt, t.larg * 4, TINY3D_TEX_FORMAT_A8R8G8B8, TEXTWRAP_CLAMP, TEXTWRAP_CLAMP, TEXTURE_LINEAR); }

void Quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, u32 cor) {
    tiny3d_VertexPos(x, y, Z); tiny3d_VertexColor(cor); tiny3d_VertexTexture(u0, v0);
    tiny3d_VertexPos(x + w, y, Z); tiny3d_VertexTexture(u1, v0);
    tiny3d_VertexPos(x + w, y + h, Z); tiny3d_VertexTexture(u1, v1);
    tiny3d_VertexPos(x, y + h, Z); tiny3d_VertexTexture(u0, v1);
}

// Divide em nove: cantos do tamanho |c| e o meio esticado a partir do centro da textura.
void Nove(const Textura &t, float x, float y, float w, float h, float c, u32 cor) {
    if(c * 2 > w) c = w / 2;
    if(c * 2 > h) c = h / 2;
    const float xs[4] = {x, x + c, x + w - c, x + w}, ys[4] = {y, y + c, y + h - c, y + h}, uv[4] = {0, 0.5f, 0.5f, 1};
    Usar(t);
    tiny3d_SetPolygon(TINY3D_QUADS);
    for(int i = 0; i < 3; ++i) for(int j = 0; j < 3; ++j) {
        const float dw = xs[j + 1] - xs[j], dh = ys[i + 1] - ys[i];
        if(dw > 0 && dh > 0) Quad(xs[j], ys[i], dw, dh, uv[j], uv[i], uv[j + 1], uv[i + 1], cor);
    }
    tiny3d_End();
}

int RaioMaisPerto(float r) {
    int m = 0;
    for(int i = 1; i < kNRaios; ++i) if(std::fabs(kRaios[i] - r) < std::fabs(kRaios[m] - r)) m = i;
    return m;
}

float Dist(float x, float y) { return std::sqrt(x * x + y * y); }
u8 Cobertura(float v) { return u8(v <= 0 ? 0 : v >= 1 ? 255 : v * 255 + 0.5f); }

void CriarPecas() {
    for(int k = 0; k < kNRaios; ++k) {
        const int n = int(std::ceil(kRaios[k] * g_esc)) * 2;
        g_disco[k] = NovaTextura(n, n);
        for(int y = 0; y < n; ++y) for(int x = 0; x < n; ++x)
            g_disco[k].pixels[y * n + x] = 0xFFFFFF | u32(Cobertura(n / 2.0f - Dist(x + 0.5f - n / 2.0f, y + 0.5f - n / 2.0f) + 0.5f)) << 24;
    }
    g_mancha = NovaTextura(128, 128);
    for(int y = 0; y < 128; ++y) for(int x = 0; x < 128; ++x) {
        float d = 1 - Dist(x + 0.5f - 64, y + 0.5f - 64) / 64;
        d = d <= 0 ? 0 : d * d * (3 - 2 * d);
        g_mancha.pixels[y * 128 + x] = 0xFFFFFF | u32(Cobertura(d)) << 24;
    }
}

// --- Vidro: a tela já desenhada, reduzida e desfocada pelo chip de vídeo ---
Textura g_borra[4];  // 640x360, 320x180 e duas de 160x90, que se alternam
int g_vidro = 0;     // qual tem o resultado; 0 enquanto não há

void CriarVidro() {
    const int l[] = {640, 320, 160, 160};
    for(int i = 0; i < 4; ++i) { g_borra[i] = NovaTextura(l[i], l[i] * 9 / 16); if(!g_borra[i].pixels) { g_borra[0].pixels = 0; return; } }
}

void Passar(u32 rsx, int larg, int alt, int passo, const Textura &para, float desvio) {
    tiny3d_UserViewportSurface(1, para.larg, para.alt);
    tiny3d_ClearSurface(0xFF000000, TINY3D_CLEAR_ALL, para.rsx, para.larg, para.alt, para.larg * 4, CLEARSURFACE_A8R8G8B8);
    Estado2D();
    tiny3d_SetTextureWrap(0, rsx, larg, alt, passo, TINY3D_TEX_FORMAT_A8R8G8B8, TEXTWRAP_CLAMP, TEXTWRAP_CLAMP, TEXTURE_LINEAR);
    tiny3d_SetPolygon(TINY3D_QUADS);
    const float u = desvio / para.larg, v = desvio / para.alt;
    Quad(0, 0, para.larg, para.alt, 0, 0, 1, 1, 0xFFFFFFFF);
    // Média da imagem com quatro cópias deslocadas: cada uma pesa 1/n sobre as anteriores.
    if(desvio > 0) for(int i = 0; i < 4; ++i) {
        const float du = i & 1 ? u : -u, dv = i & 2 ? v : -v;
        Quad(0, 0, para.larg, para.alt, du, dv, 1 + du, 1 + dv, 0xFFFFFF00 | (255 / (i + 2)));
    }
    tiny3d_End();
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
        const int m = int(std::min(50.0f, lado / 24));
        for(int i = 1; i < m; ++i) { const Ponto q = {a.x + dx * lado * i / m, a.y + dy * lado * i / m, a.nx, a.ny}; p[n++] = q; }
    }
    return n;
}

u32 Entre(u32 a, u32 b, float t) {
    u32 r = 0;
    for(int s = 0; s < 32; s += 8) r |= u32((a >> s & 255) + (float(b >> s & 255) - float(a >> s & 255)) * t + 0.5f) << s;
    return r;
}

// Preenche com a cor em degradê vertical; |tela| pinta com a tela desfocada. Borda suavizada.
void Forma(float x, float y, float w, float h, float r, u32 cima, u32 baixo, bool tela) {
    static Ponto p[kMaxPontos];
    const int n = Contornar(x, y, w, h, r, false, p);
    const float e = 0.5f / g_esc;
    const auto ponto = [&](const Ponto &q, float d, bool some) {
        const float px = q.x + q.nx * d, py = q.y + q.ny * d;
        const u32 c = Entre(cima, baixo, std::max(0.0f, std::min(1.0f, (py - y) / h)));
        tiny3d_VertexPos(px, py, Z);
        tiny3d_VertexColor(some ? c & 0xFFFFFF00 : c);
        if(tela) tiny3d_VertexTexture(px / 1280, py / 720);
    };
    if(tela) Usar(g_borra[g_vidro]);
    tiny3d_SetPolygon(TINY3D_POLYGON);
    for(int i = 0; i < n; ++i) ponto(p[i], -e, false);
    tiny3d_End();
    tiny3d_SetPolygon(TINY3D_TRIANGLE_STRIP);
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
        tiny3d_SetPolygon(TINY3D_TRIANGLE_STRIP);
        for(int i = 0; i <= n; ++i) for(int j = 0; j < 2; ++j) {
            const Ponto &q = p[i % n];
            const int m = k + j;
            tiny3d_VertexPos(q.x + q.nx * d[m], q.y + q.ny * d[m], Z);
            tiny3d_VertexColor(ComAlfa(0xFFFFFFFF, m == 0 || m == 3 ? 0 : a[i]));
        }
        tiny3d_End();
    }
}

bool CriarLetras() {
    const int L = 2048, A = g_esc > 1.2f ? 2048 : 1024;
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
            l.u0 = p.x0 / float(L); l.v0 = p.y0 / float(A); l.u1 = p.x1 / float(L); l.v1 = p.y1 / float(A);
            l.x = p.xoff / g_esc; l.y = p.yoff / g_esc; l.w = (p.x1 - p.x0) / g_esc; l.h = (p.y1 - p.y0) / g_esc;
            l.avanco = p.xadvance / g_esc;
        }
    }
    stbtt_PackEnd(&pc);
    g_atlas = NovaTextura(L, A);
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

bool IniciarVideo() {
    if(tiny3d_Init(4 * 1024 * 1024) < 0) return false;
    g_esc = Video_Resolution.height / 720.0f;
    tiny3d_UserViewport(1, 0, 0, Video_Resolution.width / 1280.0f, g_esc, 1, 1);
    Registrar("video: %dx%d", Video_Resolution.width, Video_Resolution.height);
    CriarPecas();
    CriarVidro();
    return true;
}
bool IniciarTexto() { return CriarLetras(); }

void ComecarQuadro(u32 fundo) {
    tiny3d_Clear(fundo >> 8 | 0xFF000000, TINY3D_CLEAR_ALL);
    Estado2D();
}

namespace {
void Estado2D() {
    tiny3d_AlphaTest(0, 0, TINY3D_ALPHA_FUNC_ALWAYS);
    tiny3d_BlendFunc(1, blend_src_func(TINY3D_BLEND_FUNC_SRC_RGB_SRC_ALPHA | TINY3D_BLEND_FUNC_SRC_ALPHA_ONE),
                     blend_dst_func(TINY3D_BLEND_FUNC_DST_RGB_ONE_MINUS_SRC_ALPHA | TINY3D_BLEND_FUNC_DST_ALPHA_ONE),
                     blend_func(TINY3D_BLEND_RGB_FUNC_ADD | TINY3D_BLEND_ALPHA_FUNC_ADD));
    tiny3d_Project2D();
}
}

void TerminarQuadro() { tiny3d_Flip(); }

bool SalvarQuadro(const std::string &png) {
#ifdef MARTINI_TESTE
    // Chamar depois de TerminarQuadro: copia o quadro que acabou de ir para a tela.
    for(int i = 0; i < 5000 && gcmGetFlipStatus() != 0; ++i) usleep(200);
    const int w = Video_Resolution.width, h = Video_Resolution.height;
    std::vector<u8> d(w * h * 3);
    for(int y = 0; y < h; ++y) {
        const u32 *l = (const u32 *)((const u8 *)Video_buffer[!Video_currentBuffer] + y * Video_pitch);
        for(int x = 0; x < w; ++x) { const u32 v = l[x]; u8 *p = &d[(y * w + x) * 3]; p[0] = v >> 16; p[1] = v >> 8; p[2] = v; }
    }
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

void Desfocar() {
    if(!g_borra[0].pixels) return;
    Passar(tiny3d_TextureOffset(Video_buffer[Video_currentBuffer]), Video_Resolution.width, Video_Resolution.height, Video_pitch, g_borra[0], 0);
    Passar(g_borra[0].rsx, 640, 360, 640 * 4, g_borra[1], 0);
    Passar(g_borra[1].rsx, 320, 180, 320 * 4, g_borra[2], 0);
    int em = 2;
    for(const float d : {1.5f, 2.5f, 3.5f, 4.5f}) { Passar(g_borra[em].rsx, 160, 90, 160 * 4, g_borra[5 - em], d); em = 5 - em; }
    g_vidro = em;
    // Volta para a tela. A tiny3d só troca o destino numa limpeza de cor: limpa apenas o canal alfa, que não aparece.
    tiny3d_UserViewport(1, 0, 0, Video_Resolution.width / 1280.0f, g_esc, 1, 1);
    tiny3d_Clear(0xFF000000, clear_flags(0x80 | TINY3D_CLEAR_ZBUFFER));
    Estado2D();
}

void Vidro(float x, float y, float w, float h, float raio, float luz, float alfa) {
    if(alfa <= 0.004f || w <= 0 || h <= 0) return;
    if(g_vidro) Forma(x, y, w, h, raio, ComAlfa(0xCDCDD2FF, alfa), ComAlfa(0xCDCDD2FF, alfa), true);
    Forma(x, y, w, h, raio, ComAlfa(0xFFFFFFFF, (0.12f + 0.08f * luz) * alfa), ComAlfa(0xFFFFFFFF, (0.07f + 0.08f * luz) * alfa), false);
    // A borda de cima, à esquerda, pega a luz.
    static Ponto p[kMaxPontos];
    const int n = Contornar(x, y, w, h, raio, false, p);
    Traco(p, n, -1.25f, -0.25f, [&](const Ponto &q, float) { return (0.07f + (0.2f + 0.15f * luz) * (0.5f - 0.36f * (q.nx + q.ny))) * alfa; });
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
    if(!g_vidro) { RetGradV(0, y, 1280, h, ComAlfa(0x04060CFF, cima), ComAlfa(0x04060CFF, baixo)); return; }
    Usar(g_borra[g_vidro]);
    tiny3d_SetPolygon(TINY3D_QUADS);
    const u32 c = ComAlfa(0xFFFFFFFF, cima), b = ComAlfa(0xFFFFFFFF, baixo);
    tiny3d_VertexPos(0, y, Z); tiny3d_VertexColor(c); tiny3d_VertexTexture(0, y / 720);
    tiny3d_VertexPos(1280, y, Z); tiny3d_VertexTexture(1, y / 720);
    tiny3d_VertexPos(1280, y + h, Z); tiny3d_VertexColor(b); tiny3d_VertexTexture(1, (y + h) / 720);
    tiny3d_VertexPos(0, y + h, Z); tiny3d_VertexTexture(0, (y + h) / 720);
    tiny3d_End();
}

void Ret(float x, float y, float w, float h, u32 cor) { RetGradV(x, y, w, h, cor, cor); }

namespace {
void Grad(float x, float y, float w, float h, u32 a, u32 b, u32 c, u32 d) {
    tiny3d_SetPolygon(TINY3D_QUADS);
    tiny3d_VertexPos(x, y, Z); tiny3d_VertexColor(a);
    tiny3d_VertexPos(x + w, y, Z); tiny3d_VertexColor(b);
    tiny3d_VertexPos(x + w, y + h, Z); tiny3d_VertexColor(c);
    tiny3d_VertexPos(x, y + h, Z); tiny3d_VertexColor(d);
    tiny3d_End();
}
}
void RetGradV(float x, float y, float w, float h, u32 cima, u32 baixo) { Grad(x, y, w, h, cima, cima, baixo, baixo); }
void RetGradH(float x, float y, float w, float h, u32 e, u32 d) { Grad(x, y, w, h, e, d, d, e); }

void RetRedondo(float x, float y, float w, float h, float raio, u32 cor) {
    if((cor & 0xFF) == 0 || w <= 0 || h <= 0) return;
    Nove(g_disco[RaioMaisPerto(raio)], x, y, w, h, raio, cor);
}
void Brilho(float x, float y, float w, float h, float s, u32 cor) { Nove(g_mancha, x - s, y - s, w + 2 * s, h + 2 * s, s * 2, cor); }

void Imagem(const Textura &t, float x, float y, float w, float h, u32 cor) {
    if(!t.pixels || (cor & 0xFF) == 0) return;
    Usar(t);
    tiny3d_SetPolygon(TINY3D_QUADS);
    Quad(x, y, w, h, 0, 0, 1, 1, cor);
    tiny3d_End();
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
    const float base = std::floor((y + g_subida[f]) * g_esc + 0.5f) / g_esc;
    float cx = std::floor(x * g_esc + 0.5f) / g_esc;
    const float ini = cx;
    Usar(g_atlas);
    tiny3d_SetPolygon(TINY3D_QUADS);
    for(std::size_t i = 0; i < t->size();) {
        const Letra &l = g_letras[f][Indice(Proximo(*t, i))];
        if(l.w > 0) Quad(std::floor((cx + l.x) * g_esc + 0.5f) / g_esc, base + l.y, l.w, l.h, l.u0, l.v0, l.u1, l.v1, cor);
        cx += l.avanco;
    }
    tiny3d_End();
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
