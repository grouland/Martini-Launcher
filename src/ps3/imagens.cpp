#include "imagens.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
#include <vector>
#include "../core/cripto.hpp"
#include "../core/formatos.hpp"
#include "../core/pkg.hpp"
#include "../core/texto.hpp"
#include "rede.hpp"
#include "sistema.hpp"
#include "../../terceiros/stb/stb_image.h"

namespace martini {

const char kPastaCapas[] = "/dev_hdd0/game/" MARTINI_ID "/USRDIR/capas";

namespace {

const int kFusao = 14;  // pontos em que o ícone largo se mistura ao halo
const int kVagas = 56, kHaloL = 48, kHaloA = 27, kFundoL = 1280, kFundoA = 720;
enum Estado { Livre, Pedida, Lendo, Pronta, Falhou };

struct Vaga { std::string chave, fonte; u64 pos, tam, uso; volatile int estado; bool remota; int melhora; u64 volta; Capa capa; Vaga() : pos(0), tam(0), uso(0), estado(Livre), remota(false), melhora(0), volta(0) {} };  // volta: quando tentar de novo a que falhou
enum { NadaMelhor, FaltaMelhor, BuscandoMelhor, ChegouMelhor };
const int kMinis = 8, kTarefasDeRede = 3;
Vaga g_vagas[kVagas], g_minis[kMinis], g_faixas[2], g_fundos[2];
Trava *g_trava;
u64 g_quadro = 1;
// Endereços que falharam, e quando vale tentar de novo. O que o servidor diz que não existe também fica no disco.
std::map<std::string, u64> g_semImagem;
const u64 kSemPrazo = ~0ull, kDiasSemImagem = 15;
Trava *g_abrindo;                   // uma imagem da internet aberta por vez: três ao mesmo tempo pesariam na tela

typedef std::vector<u32> Pixels;

// Média da área coberta por cada pixel de saída: reduz sem serrilhar.
void Reduzir(const u8 *o, int ow, int oh, float x0, float y0, float w, float h, Pixels &d, int dw, int dh) {
    d.resize(dw * dh);
    for(int y = 0; y < dh; ++y) {
        const float fy0 = y0 + h * y / dh, fy1 = y0 + h * (y + 1) / dh;
        int a = int(fy0), b = int(std::ceil(fy1));
        if(a < 0) a = 0;
        if(b > oh) b = oh;
        if(b <= a) { b = a + 1; if(b > oh) { b = oh; a = oh - 1; } }
        for(int x = 0; x < dw; ++x) {
            const float fx0 = x0 + w * x / dw, fx1 = x0 + w * (x + 1) / dw;
            int c = int(fx0), e = int(std::ceil(fx1));
            if(c < 0) c = 0;
            if(e > ow) e = ow;
            if(e <= c) { e = c + 1; if(e > ow) { e = ow; c = ow - 1; } }
            u32 r = 0, g = 0, bl = 0, al = 0, n = 0;
            for(int i = a; i < b; ++i) { const u8 *p = o + (i * ow + c) * 4; for(int j = c; j < e; ++j, p += 4) { r += p[0]; g += p[1]; bl += p[2]; al += p[3]; ++n; } }
            d[y * dw + x] = (al / n) << 24 | (r / n) << 16 | (g / n) << 8 | bl / n;
        }
    }
}

// Imagem menor que o lugar dela: mistura os vizinhos, para os pontos não aparecerem.
void Ampliar(const u8 *o, int ow, int oh, float x0, float y0, float w, float h, Pixels &d, int dw, int dh) {
    d.resize(dw * dh);
    for(int y = 0; y < dh; ++y) {
        const float sy = std::max(0.0f, std::min(oh - 1.001f, y0 + (y + 0.5f) * h / dh - 0.5f));
        const int iy = int(sy), fy = int((sy - iy) * 256);
        for(int x = 0; x < dw; ++x) {
            const float sx = std::max(0.0f, std::min(ow - 1.001f, x0 + (x + 0.5f) * w / dw - 0.5f));
            const int ix = int(sx), fx = int((sx - ix) * 256);
            const u8 *p = o + (iy * ow + ix) * 4, *q = p + ow * 4;
            u32 c[4];
            for(int i = 0; i < 4; ++i) c[i] = ((p[i] * (256 - fx) + p[i + 4] * fx) * (256 - fy) + (q[i] * (256 - fx) + q[i + 4] * fx) * fy) >> 16;
            d[y * dw + x] = c[3] << 24 | c[0] << 16 | c[1] << 8 | c[2];
        }
    }
}

// Escurece embaixo e à esquerda, onde o texto do destaque é escrito.
void Sombrear(Pixels &p, int w, int h) {
    for(int y = 0; y < h; ++y) for(int x = 0; x < w; ++x) {
        const float a = std::max(0.0f, 1 - x / (w * 0.75f)), b = std::max(0.0f, (y - h * 0.25f) / (h * 0.75f));
        const u32 k = u32(256 * (1 - 0.88f * std::min(1.0f, a * 0.75f + b * 0.75f))), c = p[y * w + x];
        p[y * w + x] = 0xFF000000 | ((c >> 16 & 255) * k >> 8) << 16 | ((c >> 8 & 255) * k >> 8) << 8 | (c & 255) * k >> 8;
    }
}

void Arredondar(Pixels &p, int w, int h, float raio) {
    for(int y = 0; y < h; ++y) for(int x = 0; x < w; ++x) {
        const float dx = x < raio ? raio - x - 0.5f : x >= w - raio ? x + 0.5f - (w - raio) : 0, dy = y < raio ? raio - y - 0.5f : y >= h - raio ? y + 0.5f - (h - raio) : 0;
        const float a = dx > 0 && dy > 0 ? std::max(0.0f, std::min(1.0f, raio - std::sqrt(dx * dx + dy * dy) + 0.5f)) : 1;
        p[y * w + x] = (p[y * w + x] & 0xFFFFFF) | u32(a * 255) << 24;
    }
}

void Borrar(Pixels &p, int w, int h, int vezes) {
    Pixels t(p.size());
    for(int v = 0; v < vezes; ++v) {
        for(int y = 0; y < h; ++y) for(int x = 0; x < w; ++x) {
            u32 s[3] = {0, 0, 0};
            for(int j = -1; j <= 1; ++j) for(int i = -1; i <= 1; ++i) {
                const int cx = x + i < 0 ? 0 : x + i >= w ? w - 1 : x + i, cy = y + j < 0 ? 0 : y + j >= h ? h - 1 : y + j;
                const u32 c = p[cy * w + cx];
                s[0] += c >> 16 & 255; s[1] += c >> 8 & 255; s[2] += c & 255;
            }
            t[y * w + x] = 0xFF000000 | s[0] / 9 << 16 | s[1] / 9 << 8 | s[2] / 9;
        }
        p.swap(t);
    }
}

u32 Misturar(u32 baixo, u32 cima) {
    const u32 a = cima >> 24, i = 255 - a;
    return 0xFF000000 | ((cima >> 16 & 255) * a + (baixo >> 16 & 255) * i) / 255 << 16 | ((cima >> 8 & 255) * a + (baixo >> 8 & 255) * i) / 255 << 8 |
           ((cima & 255) * a + (baixo & 255) * i) / 255;
}

std::string Guardada(const std::string &lugar) {
    Sha256 h;
    h.Juntar(lugar.data(), lugar.size());
    return std::string(kPastaCapas) + "/" + h.Fechar().substr(0, 20);
}

bool NaoTem(const std::string &l) { Guarda g(*g_trava); const auto i = g_semImagem.find(l); return i != g_semImagem.end() && Milis() < i->second; }
// |http|: 0 se a falha foi da rede, que pode voltar logo.
void AnotarFalta(const std::string &l, int http) {
    const bool acabou = http == 404 || http == 410;
    Registrar("sem imagem (%d) em %s", http, l.c_str());
    if(acabou) { char t[24]; snprintf(t, sizeof t, "%llu", (unsigned long long)Agora()); GravarArquivo(Guardada(l) + ".nada", t); }
    Guarda g(*g_trava);
    g_semImagem[l] = acabou ? kSemPrazo : Milis() + (http ? 600000 : 60000);
}
// Só na primeira vez que o endereço aparece na sessão.
bool FaltaAnotada(const std::string &l) {
    std::string s;
    if(!LerArquivo(Guardada(l) + ".nada", s, 64)) return false;
    const u64 quando = strtoull(s.c_str(), 0, 10), agora = Agora();
    if(agora >= quando + kDiasSemImagem * 86400 || agora + 86400 < quando) { ApagarTudo(Guardada(l) + ".nada"); return false; }
    Guarda g(*g_trava);
    g_semImagem[l] = kSemPrazo;
    return true;
}

bool LerDentro(Leitor &a, const Pkg &p, bool iso, const std::string &nome, std::string &d, u64 limite) {
    u64 pos = 0, tam = 0;
    if(iso) {
        ArquivoIso x;
        if(!AcharNaIso(a, "PS3_GAME/" + nome, x)) return false;
        pos = x.pos; tam = x.tamanho;
    } else for(std::size_t i = 0; i < p.Itens().size(); ++i) if(p.Itens()[i].nome == nome && !p.Itens()[i].pasta) {
        if(p.Itens()[i].tamanho > limite) return false;
        return p.LerItem(a, i, d);
    }
    if(!tam || tam > limite) return false;
    d.resize(tam);
    return a.Ler(pos, &d[0], d.size());
}

// Tira a capa de dentro de um pacote que está na internet, lendo só os pedaços necessários.
bool TirarDoPacote(const std::string &url, bool fundo, std::string &d) {
    LeitorRemoto a(url);
    Pkg p;
    std::string e, sfo;
    const bool iso = Extensao(NomeDoArquivo(url)) == "iso";
    if(!iso && !p.Abrir(a, e)) return false;
    if(!fundo && !Existe(FichaGuardada(url)) && LerDentro(a, p, iso, "PARAM.SFO", sfo, 64 * 1024)) GravarArquivo(FichaGuardada(url), sfo);
    return LerDentro(a, p, iso, fundo ? "PIC1.PNG" : "ICON0.PNG", d, 6 * 1024 * 1024);
}

bool Montar(Vaga &v, bool fundo, std::string &d);

enum Resultado { Abriu, NaoAbriu, PrecisaDaRede };
// Percorre os lugares da fonte. Sem |rede|, para no primeiro que ainda não foi baixado.
Resultado Carregar(Vaga &v, bool fundo, bool rede) {
    bool primeiro = true, falta = false;
    for(std::size_t i = 0; i < v.fonte.size();) {
        std::size_t f = v.fonte.find('\n', i);
        if(f == std::string::npos) f = v.fonte.size();
        std::string l = v.fonte.substr(i, f - i);
        i = f + 1;
        const bool melhor = ComecaCom(l, "melhor:");
        if(melhor) l.erase(0, 7);
        std::string d, x, e;
        if(!l.empty() && l[0] == '/') {
            const bool dentroDoArquivo = primeiro && v.tam;
            primeiro = false;
            if(dentroDoArquivo) {
                ArquivoDividido a;
                if(v.tam > 16 * 1024 * 1024 || !a.Abrir(l)) continue;
                d.resize(v.tam);
                if(!a.Ler(v.pos, &d[0], d.size())) continue;
            } else if(!LerArquivo(l, d)) continue;
            if(Montar(v, fundo, d)) { v.melhora = falta ? FaltaMelhor : NadaMelhor; return Abriu; }
            continue;
        }
        if(NaoTem(l)) continue;
        const std::string arq = Guardada(l);
        if(LerGravado(arq, d)) {
            if(Montar(v, fundo, d)) { v.melhora = NadaMelhor; return Abriu; }
            ApagarTudo(arq);
            // A mesma imagem voltaria igual: sem isto, a capa melhor seria baixada sem parar.
            if(melhor) { Guarda g(*g_trava); g_semImagem[l] = kSemPrazo; continue; }
        } else if(FaltaAnotada(l)) continue;
        if(!rede && melhor) { falta = true; continue; }
        if(!rede) return PrecisaDaRede;
        const bool dentro = ComecaCom(l, "icone:") || ComecaCom(l, "fundo:");
        int http = dentro ? 1 : 0;
        const bool veio = dentro ? TirarDoPacote(l.substr(6), l[0] == 'f', d) : EhHttp(l) && Buscar(l, d, x, e, 4 * 1024 * 1024, &http);
        if(!veio && http == 200) http = 0;  // caiu no meio: é a rede, e não falta da imagem
        std::string copia = d;
        bool abriu = false;
        if(veio) { Guarda g(*g_abrindo); abriu = Montar(v, fundo, d); }
        if(abriu) { GravarArquivo(arq, copia); return Abriu; }
        AnotarFalta(l, veio && !dentro ? 404 : http);  // veio, mas não é uma imagem: não vai mudar
        if(!http && !veio) v.volta = Milis() + 60000;
    }
    return falta ? PrecisaDaRede : NaoAbriu;
}

bool Montar(Vaga &v, bool fundo, std::string &d) {
    int w = 0, h = 0, c = 0;
    // Confere o tamanho antes de abrir: imagem gigante derrubaria o app por falta de memória.
    if(!stbi_info_from_memory((const u8 *)d.data(), d.size(), &w, &h, &c) || w < 2 || h < 2 || w > 4096 || h > 4096 || w * h > 6000000) return false;
    u8 *o = stbi_load_from_memory((const u8 *)d.data(), d.size(), &w, &h, &c, 4);
    if(!o) return false;
    std::string().swap(d);
    Pixels p;
    if(fundo) {
        const int dl = v.capa.arte.larg, da = v.capa.arte.alt;
        const float r = float(w) / h, alvo = float(dl) / da;
        const float cw = r > alvo ? h * alvo : w, ch = r > alvo ? h : w / alvo;
        if(cw < dl) Ampliar(o, w, h, (w - cw) / 2, (h - ch) / 2, cw, ch, p, dl, da);
        else Reduzir(o, w, h, (w - cw) / 2, (h - ch) / 2, cw, ch, p, dl, da);
        if(dl == kFaixaL) Sombrear(p, dl, da);
        if(dl != kFundoL) Arredondar(p, dl, da, dl == kFaixaL ? 24 : 16);
        // A transparência fica: há fundos quase vazios, feitos para aparecer sobre o papel de parede do PS3.
        for(std::size_t i = 0; i < p.size(); ++i) v.capa.arte.pixels[i] = p[i];
        stbi_image_free(o);
        return true;
    }
    // Halo: a imagem inteira, mínima e borrada, com cantos cobertos pela cor de fundo.
    Pixels halo;
    Reduzir(o, w, h, 0, 0, w, h, halo, kHaloL, kHaloA);
    for(u32 &x : halo) x = Misturar(0xFF181C28, x);
    Borrar(halo, kHaloL, kHaloA, 4);
    const float r = float(w) / h, alvo = float(kCapaL) / kCapaA;
    Pixels arte(kCapaL * kCapaA);
    if(r > 0.7f && r < 1.12f) {
        // Caixa de jogo: corta embaixo, onde só há a classificação e a editora.
        const float lado = w < h ? w : h;
        Reduzir(o, w, h, (w - lado) / 2, 0, lado, lado, arte, kCapaL, kCapaA);
        for(u32 &x : arte) x = Misturar(0xFF181C28, x);
    } else {
        // Outra proporção, como a do ICON0: a imagem inteira no centro, sobre o próprio halo escurecido.
        for(int y = 0; y < kCapaA; ++y) for(int x = 0; x < kCapaL; ++x) {
            // O halo é bem menor que a capa: sem interpolar, os pontos dele apareceriam.
            const float hx = std::max(0.0f, std::min(kHaloL - 1.001f, (x + 0.5f) * kHaloL / kCapaL - 0.5f)), hy = std::max(0.0f, std::min(kHaloA - 1.001f, (y + 0.5f) * kHaloA / kCapaA - 0.5f));
            const int ix = int(hx), iy = int(hy);
            const float fx = hx - ix, fy = hy - iy;
            const u32 *q = &halo[iy * kHaloL + ix];
            u32 cor = 0xFF000000;
            for(int c = 0; c < 24; c += 8) {
                const float v = ((q[0] >> c & 255) * (1 - fx) + (q[1] >> c & 255) * fx) * (1 - fy) + ((q[kHaloL] >> c & 255) * (1 - fx) + (q[kHaloL + 1] >> c & 255) * fx) * fy;
                cor |= u32(v * 0.5f) << c;
            }
            arte[y * kCapaL + x] = cor;
        }
        int nw = r > alvo ? kCapaL : int(kCapaA * r), nh = r > alvo ? int(kCapaL / r) : kCapaA;
        if(nw < 1) nw = 1;
        if(nh < 1) nh = 1;
        Reduzir(o, w, h, 0, 0, w, h, p, nw, nh);
        const int px = (kCapaL - nw) / 2, py = (kCapaA - nh) / 2;
        for(int y = 0; y < nh; ++y) for(int x = 0; x < nw; ++x) {
            // As bordas que encostam no halo somem aos poucos: sem isso, parece uma tarja.
            int longe = kFusao;
            if(py > 1) longe = std::min(longe, std::min(y, nh - 1 - y) + 1);
            if(px > 1) longe = std::min(longe, std::min(x, nw - 1 - x) + 1);
            const u32 q = p[y * nw + x];
            u32 &b = arte[(y + py) * kCapaL + x + px];
            b = Misturar(b, (q & 0xFFFFFF) | ((q >> 24) * longe / kFusao) << 24);
        }
    }
    stbi_image_free(o);
    const float raio = kCapaL / 8.0f;
    for(int y = 0; y < kCapaA; ++y) for(int x = 0; x < kCapaL; ++x) {
        const float dx = x < raio ? raio - x - 0.5f : x >= kCapaL - raio ? x + 0.5f - (kCapaL - raio) : 0;
        const float dy = y < raio ? raio - y - 0.5f : y >= kCapaA - raio ? y + 0.5f - (kCapaA - raio) : 0;
        float a = dx > 0 && dy > 0 ? raio - std::sqrt(dx * dx + dy * dy) + 0.5f : 1;
        a = a < 0 ? 0 : a > 1 ? 1 : a;
        v.capa.arte.pixels[y * kCapaL + x] = (arte[y * kCapaL + x] & 0xFFFFFF) | u32(a * 255) << 24;
    }
    for(std::size_t i = 0; i < halo.size(); ++i) v.capa.halo.pixels[i] = halo[i];
    return true;
}

// Baixa a capa melhor de um título que já aparece com a do console. Só guarda no disco: quem troca é a tela.
bool BuscarMelhor(const std::string &fonte) {
    for(std::size_t i = 0; i < fonte.size();) {
        std::size_t f = fonte.find('\n', i);
        if(f == std::string::npos) f = fonte.size();
        const std::string l = fonte.substr(i, f - i);
        i = f + 1;
        if(!ComecaCom(l, "melhor:")) continue;
        const std::string url = l.substr(7);
        if(NaoTem(url) || FaltaAnotada(url)) continue;
        std::string d, x, e;
        int w = 0, h = 0, c = 0, http = 0;
        const bool veio = Buscar(url, d, x, e, 4 * 1024 * 1024, &http), serve = veio && stbi_info_from_memory((const u8 *)d.data(), d.size(), &w, &h, &c) && w > 1 && h > 1 && w <= 4096 && h <= 4096 && w * h <= 6000000;
        if(serve && GravarArquivo(Guardada(url), d)) return true;
        // Só é falta o que o servidor disse que não tem, ou o que chegou inteiro e não é imagem. Queda no meio e disco cheio passam.
        AnotarFalta(url, veio && !serve ? 404 : http == 200 ? 0 : http);
    }
    return false;
}

// Uma tarefa para o disco e outras para a internet: loja lenta não segura as capas locais. Toda imagem
// começa na do disco e só passa para a outra se nada do que está no console serviu.
void Trabalhar(bool remota) {
    for(;;) {
        Vaga *v = 0;
        bool fundo = false;
        {
            Guarda g(*g_trava);
            for(Vaga &x : g_vagas) if(x.estado == Pedida && x.remota == remota && (!v || x.uso > v->uso)) v = &x;
            if(!v) for(Vaga &x : g_minis) if(x.estado == Pedida && x.remota == remota && (!v || x.uso > v->uso)) { v = &x; fundo = true; }
            if(!v) for(Vaga &x : g_faixas) if(x.estado == Pedida && x.remota == remota) { v = &x; fundo = true; }
            // Fundo só depois das capas à vista: elas aparecem antes.
            if(!v) for(Vaga &x : g_fundos) if(x.estado == Pedida && x.remota == remota) { v = &x; fundo = true; }
            // Quem já saiu da tela não gasta internet; se voltar, é pedido de novo.
            if(v && remota && v->uso + 120 < g_quadro) { v->estado = Livre; v->chave.clear(); continue; }
            if(v) v->estado = Lendo;
        }
        if(!v) {
            std::string chave, fonte;
            if(remota) {
                Guarda g(*g_trava);
                for(Vaga &x : g_vagas) if(x.estado == Pronta && x.melhora == FaltaMelhor && x.uso + 30 > g_quadro) { v = &x; chave = x.chave; fonte = x.fonte; x.melhora = BuscandoMelhor; break; }
            }
            if(!v) { Dormir(15); continue; }
            bool veio = false;
            try { veio = BuscarMelhor(fonte); } catch(const std::bad_alloc &) {}
            Guarda g(*g_trava);
            if(v->chave == chave) v->melhora = veio ? ChegouMelhor : NadaMelhor;
            continue;
        }
        Resultado r = NaoAbriu;
        try { r = Carregar(*v, fundo, remota); } catch(const std::bad_alloc &) {}
        Guarda g(*g_trava);
        if(r == PrecisaDaRede) { v->remota = true; v->estado = Pedida; continue; }
        v->capa.pronta = r == Abriu;
        v->capa.falhou = r != Abriu;
        v->estado = r == Abriu ? Pronta : Falhou;
    }
}

std::string Chave(const std::string &a, u64 pos) { char t[24]; snprintf(t, sizeof t, "@%llu", (unsigned long long)pos); return a + t; }

Vaga *Achar(Vaga *v, int n, const std::string &fonte, u64 pos, u64 tam) {
    const std::string k = Chave(fonte, pos);
    Vaga *velha = 0;
    for(int i = 0; i < n; ++i) {
        if(v[i].estado != Livre && v[i].chave == k) {
            v[i].uso = g_quadro;
            // Faltou internet: tenta de novo, com a capa do nome na tela enquanto isso.
            if(v[i].estado == Falhou && v[i].volta && Milis() > v[i].volta) { v[i].volta = 0; v[i].remota = false; v[i].estado = Pedida; }
            if(v[i].melhora != ChegouMelhor || v[i].estado != Pronta) return &v[i];
            // A nova carrega em outra vaga: esta ainda pode estar na fila do chip gráfico.
            v[i].estado = Livre;
            v[i].chave.clear();
            continue;
        }
        // Vaga em uso no quadro anterior ainda pode estar na fila do chip gráfico.
        if(v[i].estado != Lendo && v[i].uso + 3 < g_quadro && (!velha || v[i].uso < velha->uso)) velha = &v[i];
    }
    if(!velha) return 0;
    velha->chave = k; velha->fonte = fonte; velha->remota = false; velha->melhora = NadaMelhor; velha->pos = pos; velha->tam = tam; velha->uso = g_quadro; velha->volta = 0;
    velha->capa.pronta = velha->capa.falhou = false; velha->capa.entrada = 0;
    velha->estado = Pedida;
    return velha;
}

}

std::string FichaGuardada(const std::string &url) { return Guardada(url) + ".sfo"; }

void IniciarImagens() {
    g_trava = new Trava;
    g_abrindo = new Trava;
    g_quadro = 10;
    for(Vaga &v : g_vagas) { v.capa.arte = NovaTextura(kCapaL, kCapaA); v.capa.halo = NovaTextura(kHaloL, kHaloA); }
    for(Vaga &v : g_fundos) v.capa.arte = NovaTextura(kFundoL, kFundoA);
    for(Vaga &v : g_minis) v.capa.arte = NovaTextura(kMiniL, kMiniA);
    for(Vaga &v : g_faixas) v.capa.arte = NovaTextura(kFaixaL, kFaixaA);
    CriarTarefa("imagens", []() {
        CriarPastas(kPastaCapas);
        Trabalhar(false);
    });
    for(int i = 0; i < kTarefasDeRede; ++i) CriarTarefa("icones", []() { Trabalhar(true); });
    CriarTarefa("limpeza", []() {
        // As capas baixadas não crescem para sempre: passou da conta, saem as mais antigas.
        Dormir(20000);
        std::vector<std::pair<u64, std::string> > l;
        for(const Entrada &e : Listar(kPastaCapas)) l.push_back(std::make_pair(u64(0), e.nome));
        if(l.size() <= 4000) return;
        for(auto &x : l) { x.first = DataDe(std::string(kPastaCapas) + "/" + x.second); Dormir(1); }
        std::sort(l.begin(), l.end());
        for(std::size_t i = 0; i < l.size() - 3000; ++i) ApagarTudo(std::string(kPastaCapas) + "/" + l[i].second);
        Registrar("capas: %d das mais antigas apagadas", int(l.size() - 3000));
    }, 2500);
}

Capa *PedirCapa(const std::string &fonte, u64 pos, u64 tam) {
    if(fonte.empty()) return 0;
    Guarda g(*g_trava);
    Vaga *v = Achar(g_vagas, kVagas, fonte, pos, tam);
    return v ? &v->capa : 0;
}

Capa *PedirMini(const std::string &fonte) {
    if(fonte.empty()) return 0;
    Guarda g(*g_trava);
    Vaga *v = Achar(g_minis, kMinis, fonte, 0, 0);
    return v ? &v->capa : 0;
}

Capa *PedirFaixa(const std::string &fonte) {
    if(fonte.empty()) return 0;
    Guarda g(*g_trava);
    Vaga *v = Achar(g_faixas, 2, fonte, 0, 0);
    return v ? &v->capa : 0;
}

const Textura *PedirFundo(const std::string &fonte, u64 pos, u64 tam, float &opacidade) {
    opacidade = 0;
    if(fonte.empty()) return 0;
    Guarda g(*g_trava);
    Vaga *v = Achar(g_fundos, 2, fonte, pos, tam);
    if(!v || !v->capa.pronta) return 0;
    opacidade = v->capa.entrada;
    return &v->capa.arte;
}

void AvancarImagens(float dt) {
    ++g_quadro;
    for(Vaga &v : g_vagas) if(v.capa.pronta && v.capa.entrada < 1) { v.capa.entrada += dt * 5; if(v.capa.entrada > 1) v.capa.entrada = 1; }
    for(Vaga &v : g_minis) if(v.capa.pronta && v.capa.entrada < 1) { v.capa.entrada += dt * 5; if(v.capa.entrada > 1) v.capa.entrada = 1; }
    for(Vaga &v : g_faixas) if(v.capa.pronta && v.capa.entrada < 1) { v.capa.entrada += dt * 4; if(v.capa.entrada > 1) v.capa.entrada = 1; }
    for(Vaga &v : g_fundos) if(v.capa.pronta && v.capa.entrada < 1) { v.capa.entrada += dt * 2.5f; if(v.capa.entrada > 1) v.capa.entrada = 1; }
}

}
