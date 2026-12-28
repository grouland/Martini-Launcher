#include "servicos.hpp"

#include <cstdio>
#include <new>

#include "../core/json.hpp"
#include "../core/residente.hpp"
#include "../core/texto.hpp"
#include "../ps3/console.hpp"
#include "../ps3/rede.hpp"
#include "atualizador.hpp"
#include "componentes.hpp"

namespace martini {

Config g_config;
Usos g_usos;

namespace {
Trava *g_t;
std::string Local(const char *n) { return std::string(kPasta) + "/" + n; }

volatile bool g_varrer = false, g_varrendo = false, g_varreu = false;
std::vector<Jogo> g_lista;
std::vector<Conjunto> g_trofeus;
volatile bool g_trofeusNovos = false, g_baseLida = false;
std::string g_base;  // só escrita antes de g_baseLida

Pagina g_pagina;
int g_paginaVista = 0;
bool g_paginaPedida = false;

std::vector<Transferencia> g_fila;
int g_proximo = 1;

bool g_pausa = false;  // o Martini está trocando os próprios arquivos
Trava *g_td;  // uma gravação da fila por vez
volatile bool g_salvar = false, g_sobras = false;
struct Remocao { std::string caminho, nome; bool feita, ok; };
std::vector<Remocao> g_remover;

void SalvarFila() {  // sem a trava g_t na mão
    Guarda d(*g_td);
    g_salvar = false;
    Json j = Json::NovaLista();
    {
        Guarda g(*g_t);
        for(const Transferencia &t : g_fila) {
            if(t.estado == Concluido || t.estado == Cancelado) continue;
            Json x = Json::NovoObjeto();
            x.Por("url", t.item.url); x.Por("nome", t.item.nome); x.Por("arquivo", t.item.arquivo);
            x.Por("icone", t.item.icone); x.Por("sha256", t.item.sha256); x.Por("titulo_id", t.item.titulo_id);
            x.Por("tamanho", Json::DeNumero(double(t.item.tamanho)));
            if(t.estado == Falhou) x.Por("falha", t.mensagem);
            // Se o programa cair instalando, não tenta sozinho de novo: poderia cair em ciclo.
            if(t.estado == Instalando) x.Por("falha", "A instalação foi interrompida.");
            j.Juntar(x);
        }
    }
    GravarArquivo(Local("fila.json"), j.Escrever());
}

void CarregarFila() {
    std::string s, e;
    Json j;
    if(!LerGravado(Local("fila.json"), s) || !Json::Ler(s, j, e)) return;
    for(const Json &x : j.Itens()) {
        Transferencia t;
        ItemLoja &it = t.item;
        it.url = x["url"].Str(); it.nome = x["nome"].Str(); it.arquivo = NomeSeguro(x["arquivo"].Str());
        it.icone = x["icone"].Str(); it.sha256 = x["sha256"].Str(); it.titulo_id = x["titulo_id"].Str(); it.tamanho = x["tamanho"].Num();
        if(it.url.empty() || it.arquivo.empty()) continue;
        t.id = g_proximo++;
        t.total = it.tamanho;
        t.mensagem = x["falha"].Str();
        if(!t.mensagem.empty()) t.estado = Falhou;
        g_fila.push_back(t);
    }
}

// Apaga da pasta de espera o que não pertence a nenhum item da fila.
void LimparSobras() {
    // Sem saber qual é a versão nova, o parcial dela pareceria sobra.
    const Fase fase = AtualizacaoAtual().fase;
    if(fase == FaseProcurando) return;
    g_sobras = false;
    if(fase == FaseParada || fase == FaseFalhou) return;
    const std::vector<Entrada> l = Listar(kPastaParciais);  // antes da fila: item novo não perde o arquivo
    std::vector<std::string> usados;
    const std::string propria = UrlDaAtualizacao();
    if(!propria.empty()) usados.push_back(CaminhoDeEspera(propria));
    { Guarda g(*g_t); for(const Transferencia &t : g_fila) if(t.estado != Concluido && t.estado != Cancelado) usados.push_back(CaminhoDeEspera(t.item.url)); }
    for(const Entrada &e : l) {
        const std::string c = std::string(kPastaParciais) + "/" + e.nome;
        bool uso = false;
        for(const std::string &u : usados) uso = uso || ComecaCom(c, u);
        if(!uso) ApagarTudo(c);
    }
}

std::string NomeLivre(const std::string &pasta, const std::string &arquivo) {
    const std::size_t p = arquivo.rfind('.');
    const std::string base = arquivo.substr(0, p), ext = p == std::string::npos ? "" : arquivo.substr(p);
    std::string r = pasta + "/" + arquivo;
    for(int i = 2; Existe(r) && i < 100; ++i) { char n[8]; snprintf(n, sizeof n, " (%d)", i); r = pasta + "/" + base + n + ext; }
    return r;
}

Transferencia *PorId(int id) { for(Transferencia &t : g_fila) if(t.id == id) return &t; return 0; }

struct Medidor {
    u64 inicio, base, ultimo;
    Medidor() : inicio(Milis()), base(~0ull), ultimo(0) {}
    u32 Medir(u64 feito) {
        if(base == ~0ull) base = feito;
        const u64 ms = Milis() - inicio;
        return ms < 500 || feito < base ? 0 : u32((feito - base) * 1000 / ms);
    }
};

void Mudar(int id, EstadoItem e, const std::string &msg = "") {
    {
        Guarda g(*g_t);
        Transferencia *t = PorId(id);
        if(!t) return;
        t->estado = e;
        t->mensagem = msg;
        t->velocidade = 0;
        if(e == Instalando) t->feito = t->total = 0;
    }
    SalvarFila();
}

std::string Junto(const ItemLoja &it) { return Local("loja/") + NomeSeguro(it.titulo_id) + ".pkg"; }

void Processar(const Transferencia &t) {
    const std::string ext = Extensao(t.item.arquivo);
    const bool pkg = ext == "pkg", iso = ext == "iso";
    const std::string pasta = iso ? "/dev_hdd0/PS3ISO" : "/dev_hdd0/packages";
    const std::string espera = CaminhoDeEspera(t.item.url), destino = pkg ? espera + ".pkg" : pasta + "/" + t.item.arquivo;
    std::string erro;
    Medidor m;
    const auto andar = [&](u64 feito, u64 total) {
        Guarda g(*g_t);
        Transferencia *x = PorId(t.id);
        if(!x || x->cancelar) return false;
        x->feito = feito;
        if(total) x->total = total;
        x->velocidade = m.Medir(feito);
        return true;
    };
    CriarPastas(pasta);
    if(!pkg && Existe(destino)) { Mudar(t.id, Falhou, "Já existe um arquivo com este nome em " + pasta + "."); return; }
    // O pacote que veio dentro do Martini dispensa a internet, desde que seja mesmo o anunciado pela loja.
    const std::string junto = pkg && VemJunto(t.item) && SomaDoArquivo(Junto(t.item)) == t.item.sha256 ? Junto(t.item) : "";
    bool ok = pkg && (Existe(destino) || !junto.empty()), estragado = false;  // pacote já baixado, de uma instalação que não terminou
    std::string aviso = pkg ? "Instalado" : "Salvo em " + pasta;
    if(!ok) {
        const u64 ja = TamanhoDe(espera + ".parcial");
        if(t.item.tamanho > ja && EspacoLivre() < t.item.tamanho - ja) { Mudar(t.id, Falhou, "Falta espaço no disco para " + TamanhoLegivel(t.item.tamanho) + "."); return; }
        Mudar(t.id, Baixando);
        ok = Baixar(t.item.url, destino, t.item.sha256, andar, erro);
    }
    if(ok && pkg) {
        std::string titulo;
        for(bool espera = true; espera;) {
            { Guarda g(*g_t); espera = g_pausa; Transferencia *x = PorId(t.id); if(!espera && x) x->estado = Instalando; }
            if(espera) Dormir(50);
        }
        Mudar(t.id, Instalando);
        m = Medidor();
        const ResultadoPkg r = InstalarPkg(junto.empty() ? destino : junto, andar, titulo, erro);
        ok = r == PkgInstalado || r == PkgPeloMenu;
        estragado = r == PkgInvalido;
        if(r == PkgPeloMenu) aviso = "Este só o PS3 instala. O pacote está em " + pasta + ".";
        if(r == PkgInstalado) { Guarda g(*g_t); Transferencia *x = PorId(t.id); if(x) x->titulo = titulo; }
        if(!junto.empty()) ;  // é do Martini: fica onde está
        else if(ok && (r == PkgPeloMenu || !g_config.apagarPkg)) { if(!Renomear(destino, NomeLivre(pasta, t.item.arquivo))) aviso += ", mas não consegui guardar o pacote"; }
        else if(ok) ApagarTudo(destino);
    }
    bool cancelado = false;
    { Guarda g(*g_t); Transferencia *x = PorId(t.id); cancelado = !x || x->cancelar; }
    // Falha do console (espaço, disco) guarda o pacote: tentar de novo não baixa outra vez.
    if(!ok && pkg && (cancelado || estragado)) ApagarTudo(destino);
    Registrar("%s: %s", t.item.arquivo.c_str(), ok ? aviso.c_str() : erro.c_str());
    if(ok) { Mudar(t.id, Concluido, aviso); PedirVarredura(); }
    else Mudar(t.id, cancelado ? Cancelado : Falhou, cancelado ? "Cancelado." : erro);
}

void TarefaFila() {
    for(;;) {
        Transferencia t;
        { Guarda g(*g_t); for(const Transferencia &x : g_fila) if(x.estado == NaFila) { t = x; break; } }
        if(t.id) {
            try { Processar(t); } catch(const std::bad_alloc &) { Mudar(t.id, Falhou, "Faltou memória para este arquivo."); }
        }
        else Dormir(100);
    }
}

void LerPagina(Pagina &p) {
    std::string corpo, base = p.endereco;
    p.estado = ListaErro;
    if(EhHttp(p.endereco)) { if(!Buscar(CodificarUrl(UrlDireta(p.endereco)), corpo, base, p.erro, 12 * 1024 * 1024)) return; }
    else if(!LerArquivo(p.endereco, corpo)) { p.erro = "Não achei o arquivo " + p.endereco + "."; return; }
    if(LerCatalogo(corpo, base, p.itens, p.erro)) p.estado = ListaPronta;
}

void TarefaDisco() {
    for(;;) {
        if(g_salvar) SalvarFila();
        if(g_sobras) LimparSobras();
        std::string apagar;
        { Guarda g(*g_t); for(const Remocao &r : g_remover) if(!r.feita) { apagar = r.caminho; break; } }
        if(!apagar.empty()) {
            const bool ok = ComecaCom(apagar, "/dev_hdd0/game/") && ApagarTudo(apagar);
            { Guarda g(*g_t); for(Remocao &r : g_remover) if(r.caminho == apagar) { r.feita = true; r.ok = ok; } }
            g_varrer = true;
        }
        if(g_varrer) {
            g_varrendo = true;
            g_varrer = false;
            const u64 t0 = Milis();
            std::vector<Jogo> l = VarrerBiblioteca();
            Registrar("biblioteca: %d itens em %d ms", int(l.size()), int(Milis() - t0));
            {
                Guarda g(*g_t);
                g_lista.swap(l);
                g_varrendo = false;
                g_varreu = true;
            }
            const u64 t1 = Milis();
            std::vector<Conjunto> c = LerTrofeus();
            Registrar("troféus: %d conjuntos em %d ms", int(c.size()), int(Milis() - t1));
            Guarda g(*g_t);
            g_trofeus.swap(c);
            g_trofeusNovos = true;
        }
        if(!g_baseLida) { if(!LerArquivo(Local("jogos.tsv"), g_base, 4 << 20)) g_base.clear(); g_baseLida = true; }
        Dormir(30);
    }
}

void TarefaLoja() {
    for(;;) {
        Pagina p;
        bool pedida = false;
        { Guarda g(*g_t); pedida = g_paginaPedida; if(pedida) { p = g_pagina; g_paginaPedida = false; } }
        if(pedida) {
            const int id = p.id;
            const u64 t0 = Milis();
            try { LerPagina(p); } catch(const std::bad_alloc &) { p.itens.clear(); p.estado = ListaErro; p.erro = "A lista é grande demais para o PS3."; }
            Registrar("loja \"%s\": %d itens em %d ms%s%s", p.titulo.c_str(), int(p.itens.size()), int(Milis() - t0), p.erro.empty() ? "" : ", ", p.erro.c_str());
            Guarda g(*g_t);
            if(g_pagina.id == id) { p.id = g_pagina.id + 1; g_pagina = p; }  // se já pediram outra, esta é descartada
        }
        Dormir(30);
    }
}
}

void CarregarConfig() {
    std::string s, e;
    Json j;
    Config c;
    if(LerGravado(Local("usos.json"), s)) LerUsos(s, g_usos);
    // As sessões que o módulo residente anotou desde a última vez.
    const std::string sessoes = RecolherSessoes();
    if(!sessoes.empty() && (!SomarSessoes(sessoes, g_usos) || SalvarUsos())) EsquecerSessoes();
    if(LerGravado(Local("config.json"), s) && Json::Ler(s, j, e)) {
        c.discoDireto = j["disco_direto"].Log(true);
        c.apagarPkg = j["apagar_pkg"].Log(true);
        c.atualizarSozinho = j["atualizar_sozinho"].Log();
        c.versoesBeta = j["versoes_beta"].Log();
        c.contarHoras = j["contar_horas"].Log(true);
        c.telaInicial = j["tela_inicial"].Log();
        c.perguntouInicio = j["perguntou_inicio"].Log();
        for(const Json &x : j["lojas"].Itens()) {
            Loja l;
            l.nome = x["nome"].Str(); l.endereco = x["endereco"].Str(); l.ativa = x["ativa"].Log(true);
            if(!l.endereco.empty()) c.lojas.push_back(l);
        }
    } else {
        Loja l;
        l.nome = "Homebrews essenciais";
        l.endereco = Local("homebrews.json");
        c.lojas.push_back(l);
    }
    g_config = c;
}

void SalvarConfig() {
    Json j = Json::NovoObjeto(), l = Json::NovaLista();
    j.Por("disco_direto", Json::DeLogico(g_config.discoDireto));
    j.Por("apagar_pkg", Json::DeLogico(g_config.apagarPkg));
    j.Por("atualizar_sozinho", Json::DeLogico(g_config.atualizarSozinho));
    j.Por("versoes_beta", Json::DeLogico(g_config.versoesBeta));
    j.Por("contar_horas", Json::DeLogico(g_config.contarHoras));
    j.Por("tela_inicial", Json::DeLogico(g_config.telaInicial));
    j.Por("perguntou_inicio", Json::DeLogico(g_config.perguntouInicio));
    for(const Loja &x : g_config.lojas) {
        Json o = Json::NovoObjeto();
        o.Por("nome", x.nome); o.Por("endereco", x.endereco); o.Por("ativa", Json::DeLogico(x.ativa));
        l.Juntar(o);
    }
    j.Por("lojas", l);
    GravarArquivo(Local("config.json"), j.Escrever());
}
bool SalvarUsos() { return GravarArquivo(Local("usos.json"), EscreverUsos(g_usos)); }

void PedirVarredura() { g_varrer = true; }
bool Varrendo() { return g_varrer || g_varrendo; }
bool VarreduraPronta(std::vector<Jogo> &s) {
    if(!g_varreu) return false;
    Guarda g(*g_t);
    g_varreu = false;
    s = g_lista;
    if(LigarSessoes(s, g_usos)) SalvarUsos();
    return true;
}
bool TrofeusProntos(std::vector<Conjunto> &s) {
    if(!g_trofeusNovos) return false;
    Guarda g(*g_t);
    g_trofeusNovos = false;
    s = g_trofeus;
    return true;
}
bool FichaDoCodigo(const std::string &id, Ficha &f) { return g_baseLida && AcharNaBase(g_base, id, f); }

void MudarContagem(bool liga) {
    const bool insistir = Modulo() == ModuloTravou || Modulo() == ModuloFalhou;
    g_config.contarHoras = liga;
    if(!liga) g_config.telaInicial = false;  // sem o módulo não há quem abra
    SalvarConfig();
    CriarTarefa("modulo", [liga, insistir]() { if(liga) LigarModulo(insistir); else DesligarModulo(); });
}
bool MudarInicio(bool liga) {
    std::string e;
    g_config.perguntouInicio = true;
    const bool ok = MudarTelaInicial(liga, e);
    if(ok) g_config.telaInicial = liga;
    SalvarConfig();
    if(!ok) Avisar("Não consegui mudar o início", e);
    else Recado(liga ? "O Martini abre junto com o HEN" : "O console volta a abrir no menu do PS3");
    return ok;
}

void AbrirPagina(const std::string &titulo, const std::string &endereco) {
    Guarda g(*g_t);
    const int id = g_pagina.id + 1;
    g_pagina = Pagina();
    g_pagina.id = id;
    g_pagina.estado = ListaCarregando;
    g_pagina.titulo = titulo;
    g_pagina.endereco = endereco;
    g_paginaPedida = true;
}
bool PaginaMudou(Pagina &p) {
    Guarda g(*g_t);
    if(g_pagina.id == g_paginaVista) return false;
    g_paginaVista = g_pagina.id;
    p = g_pagina;
    return true;
}

bool VemJunto(const ItemLoja &it) { return !it.titulo_id.empty() && !it.sha256.empty() && it.tamanho && TamanhoDe(Junto(it)) == it.tamanho; }

bool Enfileirar(const ItemLoja &it, std::string &erro) {
    if(it.url.empty() || it.arquivo.empty() || it.arquivo.find('/') != std::string::npos) { erro = "Este item não tem um arquivo para baixar."; return false; }
    Guarda g(*g_t);
    for(const Transferencia &t : g_fila) if(t.item.url == it.url && t.estado <= Instalando) { erro = "Este item já está na fila."; return false; }
    for(std::size_t i = 0; i < g_fila.size(); ++i) if(g_fila[i].item.url == it.url) { g_fila.erase(g_fila.begin() + i); break; }
    Transferencia t;
    t.id = g_proximo++;
    t.item = it;
    t.total = it.tamanho;
    g_fila.push_back(t);
    g_salvar = true;
    return true;
}
void CancelarItem(int id) {
    Guarda g(*g_t);
    Transferencia *t = PorId(id);
    if(!t) return;
    t->cancelar = true;
    if(t->estado == NaFila) { t->estado = Cancelado; t->mensagem = "Cancelado."; g_salvar = g_sobras = true; }
}
void RepetirItem(int id) {
    Guarda g(*g_t);
    Transferencia *t = PorId(id);
    if(t && t->estado > Concluido) { t->cancelar = false; t->estado = NaFila; t->mensagem.clear(); g_salvar = true; }
}
void LimparTerminados() {
    Guarda g(*g_t);
    std::vector<Transferencia> r;
    for(const Transferencia &t : g_fila) if(t.estado <= Instalando) r.push_back(t);
    g_fila.swap(r);
    g_salvar = g_sobras = true;
}
std::vector<Transferencia> Fila() { Guarda g(*g_t); return g_fila; }
int EmAndamento() { Guarda g(*g_t); int n = 0; for(const Transferencia &t : g_fila) n += t.estado <= Instalando; return n; }

namespace { bool Instalando_() { for(const Transferencia &t : g_fila) if(t.estado == Instalando) return true; return false; } }
bool AlgoInstalando() { Guarda g(*g_t); return g_pausa || Instalando_(); }
bool PausarInstalacoes(bool pausa) {
    Guarda g(*g_t);
    if(pausa && Instalando_()) return false;
    g_pausa = pausa;
    return true;
}

void Desinstalar(const Jogo &j) { Guarda g(*g_t); const Remocao r = {j.caminho, j.nome, false, false}; g_remover.push_back(r); }
bool DesinstalacaoPronta(std::string &nome, bool &ok) {
    Guarda g(*g_t);
    for(std::size_t i = 0; i < g_remover.size(); ++i) if(g_remover[i].feita) {
        nome = g_remover[i].nome; ok = g_remover[i].ok;
        g_remover.erase(g_remover.begin() + i);
        return true;
    }
    return false;
}

void EncerrarServicos() {
    for(int i = 0; i < 1000 && TrocandoArquivos(); ++i) Dormir(10);
    if(g_salvar) SalvarFila();
}

void IniciarServicos() {
    g_t = new Trava;
    g_td = new Trava;
    CarregarFila();
    g_sobras = true;
    PedirVarredura();
    CriarTarefa("modulo", []() {
        if(!g_config.contarHoras && !g_config.telaInicial) return;
        Dormir(3000);  // com a tela já no ar: se a carga travar o console, dá para ver que foi ela
        LigarModulo();
        std::string e;
        // Reinstalar o HEN apaga a lista de início; a escolha da pessoa continua valendo.
        if(g_config.telaInicial && Modulo() == ModuloAtivo && !ListaDeInicioEmDia() && !MudarTelaInicial(true, e)) Registrar("tela inicial: %s", e.c_str());
    });
    CriarTarefa("disco", TarefaDisco);
    CriarTarefa("loja", TarefaLoja);
    CriarTarefa("fila", TarefaFila);
}

}
