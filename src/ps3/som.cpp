#include "som.hpp"

#include <audio/audio.h>
#include "sistema.hpp"

namespace martini {
namespace {

const int kBlocos = 16, kFrente = 5;  // blocos de 256 quadros, 5,3 ms cada: o som sai uns 27 ms depois do botão
Trava *g_t = 0;                       // protege |g_mesa| e os pedidos
Mesa g_mesa;
std::vector<ItemDeSom> g_musicas, g_conjuntos;
std::string g_pedeMusica, g_pedeSons;
volatile bool g_temMusica = false, g_temSons = false, g_fim = false, g_tocando = false;
volatile int g_pausada = 0;

std::string Local(const std::string &n) { return std::string(kPasta) + "/sons/" + n + ".wav"; }

// Lê os arquivos pedidos. Fica numa tarefa própria, porque o disco pode demorar mais do que a saída tem de folga.
void Carregar() {
    while(!g_fim) {
        std::string m, s, b;
        bool vm, vs;
        {
            Guarda g(*g_t);
            m = g_pedeMusica; s = g_pedeSons; vm = g_temMusica; vs = g_temSons;
            g_temMusica = g_temSons = false;
        }
        if(vs) {
            static const char *n[SomTotal] = {"-mover", "-entrar", "-voltar", "-aviso"};
            for(int i = 0; i < SomTotal; ++i) {
                Onda o;
                std::vector<std::int16_t> v;
                if(!s.empty()) { if(LerArquivo(Local(s + n[i]), b) && o.Abrir(b) && o.Canais() == 1) o.Tudo(v); else Registrar("som: não li %s%s", s.c_str(), n[i]); }
                Guarda g(*g_t);
                g_mesa.TrocarSom(i, v);
            }
        }
        if(vm) {
            Onda *o = m.empty() ? 0 : new Onda;
            if(o && !(LerArquivo(Local("musica-" + m), b) && o->Abrir(b))) { Registrar("som: não li a música %s", m.c_str()); delete o; o = 0; }
            Guarda g(*g_t);
            g_mesa.TrocarMusica(o);
        }
        if(vm || vs) Registrar("som: música \"%s\", sons \"%s\"", m.c_str(), s.c_str());
        Dormir(50);
    }
}

// Enche o anel de áudio alguns blocos à frente do que o console está tocando.
void Saida() {
    audioPortParam p;
    p.numChannels = AUDIO_PORT_2CH;
    p.numBlocks = kBlocos;
    p.attrib = 0;
    p.level = 1;
    audioPortConfig c;
    u32 porta = 0;
    s32 r = audioInit();
    if(r == 0) r = audioPortOpen(&p, &porta);
    if(r == 0) r = audioGetPortConfig(porta, &c);
    if(r == 0) r = audioPortStart(porta);
    if(r != 0) { Registrar("som: a saída não abriu (%08x)", (unsigned)r); return; }
    g_tocando = true;
    volatile u64 *lendo = (volatile u64 *)(u64)c.readIndex;
    float *anel = (float *)(u64)c.audioDataStart;
    unsigned faltou = 0;
    u32 escreve = (u32(*lendo) + 1) % kBlocos;
    for(;;) {
        u32 l = u32(*lendo) % kBlocos, folga = (escreve + kBlocos - l) % kBlocos;
        if(folga == 0 || folga > u32(kFrente) + 1) { escreve = (l + 1) % kBlocos; folga = 1; ++faltou; }  // o console passou à frente
        for(; folga <= u32(kFrente); ++folga) {
            float *s = anel + escreve * AUDIO_BLOCK_SAMPLES * 2;
            { Guarda g(*g_t); g_mesa.Misturar(s, AUDIO_BLOCK_SAMPLES); }
            escreve = (escreve + 1) % kBlocos;
        }
        if(g_fim) { Guarda g(*g_t); if(g_mesa.Calada()) break; }
        Dormir(4);
    }
    Dormir(kBlocos * 6);  // o que já está no anel
    audioPortStop(porta);
    audioPortClose(porta);
    audioQuit();
    Registrar("som: encerrado, %u atrasos", faltou);
    g_tocando = false;
}

}

void IniciarSom(const std::string &musica, const std::string &sons) {
    g_t = new Trava;
    std::string l;
    LerArquivo(std::string(kPasta) + "/sons/lista.tsv", l);
    LerListaDeSons(l, g_musicas, g_conjuntos);
    MudarMusica(musica);
    MudarSons(sons);
    CriarTarefa("sons", Carregar);
    CriarTarefa("audio", Saida, 900);  // antes da tela: um quadro demorado não pode cortar o som
}

void EncerrarSom() {
    if(!g_t || g_fim) return;
    PausarMusica(true);
    g_fim = true;
    for(int i = 0; i < 100 && g_tocando; ++i) Dormir(10);
}

const std::vector<ItemDeSom> &Musicas() { return g_musicas; }
const std::vector<ItemDeSom> &ConjuntosDeSons() { return g_conjuntos; }
void MudarMusica(const std::string &c) { Guarda g(*g_t); g_pedeMusica = SomEscolhido(g_musicas, c); g_temMusica = true; }
void MudarSons(const std::string &c) { Guarda g(*g_t); g_pedeSons = SomEscolhido(g_conjuntos, c); g_temSons = true; }
void Tocar(Som s) { if(!g_t) return; Guarda g(*g_t); g_mesa.Tocar(s); }
void PausarMusica(bool sim) {
    if(!g_t || g_pausada == int(sim)) return;
    g_pausada = sim;
    Guarda g(*g_t);
    g_mesa.Pausar(sim);
}

}
