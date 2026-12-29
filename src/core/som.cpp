#include "som.hpp"

#include <algorithm>
#include "texto.hpp"

namespace martini {
namespace {

const float kVolumeMusica = 0.18f, kVolumeSons = 0.45f;  // os da página em que o usuário escolheu
const float kSobe = 1 / (48000 * 2.0f), kDesce = 1 / (48000 * 0.4f);
const std::uint32_t kSemBloco = 0xFFFFFFFFu;

const int kPassos[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
const int kAnda[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

std::uint32_t L16(const std::string &s, std::size_t i) { return std::uint8_t(s[i]) | std::uint32_t(std::uint8_t(s[i + 1])) << 8; }
std::uint32_t L32(const std::string &s, std::size_t i) { return L16(s, i) | L16(s, i + 2) << 16; }

}

bool Onda::Abrir(std::string &b) {
    if(b.size() < 12 || b.size() > 32 * 1024 * 1024 || b.compare(0, 4, "RIFF") || b.compare(8, 4, "WAVE")) return false;
    std::uint32_t canais = 0, bloco = 0, por = 0, quadros = 0;
    for(std::size_t i = 12; i + 8 <= b.size();) {
        const std::size_t n = L32(b, i + 4), d = i + 8;
        const std::string nome = b.substr(i, 4);
        if(n > b.size() - d) return false;
        if(nome == "fmt ") {
            if(n < 20 || L16(b, d) != 0x11 || L32(b, d + 4) != 48000 || L16(b, d + 14) != 4) return false;
            canais = L16(b, d + 2); bloco = L16(b, d + 12); por = L16(b, d + 18);
            if((canais != 1 && canais != 2) || bloco <= 4 * canais || (bloco - 4 * canais) % (4 * canais) || por != (bloco - 4 * canais) * 2 / canais + 1) return false;
        } else if(nome == "fact" && n >= 4) quadros = L32(b, d);
        else if(nome == "data") {
            if(!bloco) return false;
            const std::uint32_t cabem = std::uint32_t(n / bloco) * por;
            quadros_ = quadros && quadros < cabem ? quadros : cabem;
            if(!quadros_) return false;
            canais_ = int(canais); bloco_ = bloco; porBloco_ = por; inicio_ = d;
            dados_.swap(b);
            return true;
        }
        i = d + n + (n & 1);
    }
    return false;
}

void Onda::Bloco(std::uint32_t i, std::int16_t *s) const {
    const std::uint8_t *p = reinterpret_cast<const std::uint8_t *>(dados_.data()) + inicio_ + std::size_t(i) * bloco_;
    for(int c = 0; c < canais_; ++c) {
        int v = std::int16_t(p[4 * c] | p[4 * c + 1] << 8), ind = std::min<int>(p[4 * c + 2], 88);
        s[c] = std::int16_t(v);
        const std::uint8_t *q = p + 4 * canais_ + 4 * c;
        for(std::uint32_t k = 0; k + 1 < porBloco_; ++k) {
            const std::uint32_t g = k / 8, o = k % 8;  // grupos de 4 bytes, um canal de cada vez
            const int n = (q[g * 4 * canais_ + o / 2] >> (o & 1 ? 4 : 0)) & 15, passo = kPassos[ind];
            int d = passo >> 3;
            if(n & 4) d += passo;
            if(n & 2) d += passo >> 1;
            if(n & 1) d += passo >> 2;
            v = std::max(-32768, std::min(32767, n & 8 ? v - d : v + d));
            ind = std::max(0, std::min(88, ind + kAnda[n & 7]));
            s[(k + 1) * canais_ + c] = std::int16_t(v);
        }
    }
}

void Onda::Tudo(std::vector<std::int16_t> &s) const {
    s.clear();
    if(!quadros_) return;
    const std::uint32_t n = (quadros_ + porBloco_ - 1) / porBloco_;
    s.resize(std::size_t(n) * porBloco_ * canais_);
    for(std::uint32_t i = 0; i < n; ++i) Bloco(i, &s[std::size_t(i) * porBloco_ * canais_]);
    s.resize(std::size_t(quadros_) * canais_);
}

void LerListaDeSons(const std::string &t, std::vector<ItemDeSom> &musicas, std::vector<ItemDeSom> &sons) {
    musicas.clear();
    sons.clear();
    for(std::size_t i = 0; i < t.size();) {
        const std::size_t f = std::min(t.find('\n', i), t.size());
        const std::string l = Aparar(t.substr(i, f - i));
        i = f + 1;
        if(l.empty() || l[0] == '#') continue;
        std::string c[4];
        std::size_t a = 0;
        for(int k = 0; k < 4 && a <= l.size(); ++k) { const std::size_t e = std::min(l.find('\t', a), l.size()); c[k] = l.substr(a, e - a); a = e + 1; }
        // O código vira nome de arquivo.
        if(c[1].empty() || c[2].empty() || c[1].find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != std::string::npos) continue;
        const ItemDeSom x = {c[1], c[2], c[3]};
        if(c[0] == "musica") musicas.push_back(x);
        else if(c[0] == "sons") sons.push_back(x);
    }
}

std::string SomEscolhido(const std::vector<ItemDeSom> &l, const std::string &c) {
    if(c.empty() || l.empty()) return "";
    for(const ItemDeSom &x : l) if(x.codigo == c) return c;
    return l[0].codigo;
}

Mesa::Mesa() : musica_(0), proxima_(0), trocar_(false), pausa_(false), pos_(0), noBloco_(kSemBloco), volume_(0), vez_(0) { for(Voz &v : voz_) { v.som = -1; v.pos = 0; } }
Mesa::~Mesa() { delete musica_; delete proxima_; }

void Mesa::TrocarMusica(Onda *n) { delete proxima_; proxima_ = n; trocar_ = true; }
void Mesa::TrocarSom(int q, std::vector<std::int16_t> &m) {
    for(Voz &v : voz_) if(v.som == q) v.som = -1;
    som_[q].swap(m);
}
void Mesa::Tocar(int q) {
    if(som_[q].empty()) return;
    voz_[vez_].som = q;
    voz_[vez_].pos = 0;
    vez_ = (vez_ + 1) % 4;
}
bool Mesa::Calada() const {
    for(const Voz &v : voz_) if(v.som >= 0) return false;
    return !musica_ || volume_ <= 0;
}

void Mesa::AvancarMusica(float &e, float &d) {
    if(trocar_ && (!musica_ || volume_ <= 0)) {
        delete musica_;
        musica_ = proxima_;
        proxima_ = 0;
        trocar_ = false;
        pos_ = 0;
        noBloco_ = kSemBloco;
        volume_ = 0;
        aberto_.resize(musica_ ? std::size_t(musica_->PorBloco()) * musica_->Canais() : 0);
    }
    if(!musica_) return;
    volume_ = trocar_ || pausa_ ? std::max(0.0f, volume_ - kDesce) : std::min(1.0f, volume_ + kSobe);
    if(volume_ <= 0) return;
    const std::uint32_t b = pos_ / musica_->PorBloco(), k = pos_ % musica_->PorBloco();
    if(b != noBloco_) { musica_->Bloco(b, &aberto_[0]); noBloco_ = b; }
    const int c = musica_->Canais();
    const float v = kVolumeMusica * volume_ * volume_ / 32768;  // ao quadrado, sobe e desce por igual para o ouvido
    e += aberto_[k * c] * v;
    d += aberto_[k * c + c - 1] * v;
    if(++pos_ >= musica_->Quadros()) pos_ = 0;
}

void Mesa::Misturar(float *s, int quadros) {
    for(int i = 0; i < quadros; ++i) {
        float e = 0, d = 0;
        AvancarMusica(e, d);
        for(Voz &v : voz_) if(v.som >= 0) {
            const float a = som_[v.som][v.pos] * (kVolumeSons / 32768);
            e += a;
            d += a;
            if(++v.pos >= som_[v.som].size()) v.som = -1;
        }
        s[2 * i] = std::max(-1.0f, std::min(1.0f, e));
        s[2 * i + 1] = std::max(-1.0f, std::min(1.0f, d));
    }
}

}
