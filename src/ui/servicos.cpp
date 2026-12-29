#include "servicos.hpp"

#include <algorithm>
#include <cstdio>
#include <map>
#include <new>
#include <set>

#include "../core/json.hpp"
#include "../core/residente.hpp"
#include "../core/formatos.hpp"
#include "../core/texto.hpp"
#include "../core/webman.hpp"
#include "../core/zip.hpp"
#include "../ps3/rede.hpp"
#include "atualizador.hpp"
#include "componentes.hpp"

namespace martini {

Config g_config;
Usos g_usos;
Organizacao g_org;

namespace {
Trava *g_t;
std::string Local(const char *n) { return std::string(kPasta) + "/" + n; }

volatile bool g_varrer = false, g_varrendo = false, g_varreu = false;
std::vector<Jogo> g_lista;
std::vector<Conjunto> g_trofeus;
volatile bool g_trofeusNovos = false, g_baseLida = false;
std::string g_base;  // só escrita antes de g_baseLida
Classes g_classes;   // só da tarefa do disco

Pagina g_pagina;
int g_paginaVista = 0;
bool g_paginaPedida = false;

std::vector<Transferencia> g_fila;
int g_proximo = 1;

bool g_pausa = false;  // o Martini está trocando os próprios arquivos
Trava *g_td;  // uma gravação da fila por vez
volatile bool g_salvar = false, g_sobras = false;
struct Remocao { std::string caminho, nome; bool feita, ok; };
volatile bool g_medindo = false, g_procurar = false, g_procurando = false;
Medidas g_medidas;
bool g_mediu = false;
std::vector<PacoteLocal> g_pacotes;
volatile u64 g_livre = 0;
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
            x.Por("icone", t.item.icone); x.Por("sha256", t.item.sha256); x.Por("sha1", t.item.sha1); x.Por("titulo_id", t.item.titulo_id); x.Por("sistema", t.item.sistema);
            x.Por("tipo", Json::DeNumero(double(t.item.tipo)));
            x.Por("tamanho", Json::DeNumero(double(t.item.tamanho)));
            if(!t.pronto.empty()) { x.Por("pronto", t.pronto); x.Por("titulo", t.titulo); x.Por("entregue", Json::DeLogico(t.entregue)); }
            if(t.estado == Falhou) x.Por("falha", t.mensagem);
            // Se o programa cair instalando, não tenta sozinho de novo: poderia cair em ciclo.
            if(t.estado == Instalando && !t.entregue) x.Por("falha", "A instalação foi interrompida.");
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
        it.icone = x["icone"].Str(); it.sha256 = x["sha256"].Str(); it.sha1 = x["sha1"].Str(); it.titulo_id = x["titulo_id"].Str(); it.sistema = x["sistema"].Str(); it.tamanho = x["tamanho"].Num();
        if(x["tipo"].Num() == ItemAtualizacao) it.tipo = ItemAtualizacao;  // as seguintes dependem dela
        if(it.url.empty() || it.arquivo.empty()) continue;
        t.id = g_proximo++;
        t.total = it.tamanho;
        t.mensagem = x["falha"].Str();
        t.pronto = x["pronto"].Str();
        if(!t.mensagem.empty()) t.estado = Falhou;
        else if(!t.pronto.empty() && Existe(t.pronto)) { t.titulo = x["titulo"].Str(); t.entregue = x["entregue"].Log(); t.estado = t.entregue ? Instalando : ParaInstalar; }
        if(t.estado != ParaInstalar && !t.entregue) t.pronto.clear();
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

// Imagem de uma faixa só, sem a folha CUE que o Cobra pede.
void CriarCue(const std::string &bin) {
    const std::string cue = bin.substr(0, bin.size() - 4) + ".cue";
    if(!Existe(cue)) GravarArquivo(cue, "FILE \"" + bin.substr(bin.rfind('/') + 1) + "\" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n");
}

// Um arquivo de dentro do ZIP. |feito| soma os que já saíram; |estragado|: não adianta tentar com o mesmo ZIP.
bool ExtrairUm(Arquivo &a, const ItemZip &i, const std::string &destino, const std::function<bool(u64, u64)> &andar, u64 &feito, u64 total, std::string &erro, bool &estragado) {
    const std::string pasta = destino.substr(0, destino.rfind('/'));
    Arquivo s;
    if(Existe(destino)) { erro = "Já existe um arquivo com este nome em " + pasta + "."; return false; }
    if(!s.AbrirEscrita(destino + ".parcial", false)) { erro = "Não consegui gravar em " + pasta + "."; return false; }
    const bool ok = ExtrairDoZip(a, i, [&](const void *d, std::size_t n) { feito += n; return s.Gravar(d, n) && andar(feito, total); });
    if(s.Fechar() && ok && Renomear(destino + ".parcial", destino)) return true;
    erro = "Não consegui extrair o arquivo ZIP.";
    estragado = true;
    ApagarTudo(destino + ".parcial");
    return false;
}

// Tira do ZIP os pacotes. Um só vai para |unico|, para ser instalado; vários vão para |pasta|, porque podem ser versões
// do mesmo programa e a escolha é da pessoa. |quantos| 0: o ZIP não tem pacote.
bool ExtrairPacotes(const std::string &zip, const std::string &unico, const std::string &pasta, const std::function<bool(u64, u64)> &andar, int &quantos, std::string &erro, bool &estragado) {
    Arquivo a;
    std::vector<ItemZip> l, usar;
    quantos = 0;
    estragado = true;
    if(!a.AbrirLeitura(zip) || !LerZip(a, l)) { erro = "O arquivo ZIP está estragado."; return false; }
    estragado = false;
    u64 total = 0, feito = 0;
    for(const ItemZip &i : l) if(Extensao(i.nome) == "pkg" && !ComecaCom(i.nome, "__MACOSX/")) { usar.push_back(i); total += i.tamanho; }
    quantos = int(usar.size());
    if(usar.empty()) return true;
    if(EspacoLivre() < total) { erro = "Falta espaço no disco para " + TamanhoLegivel(total) + "."; return false; }
    std::vector<std::string> prontos;
    for(const ItemZip &i : usar) {
        const std::string destino = usar.size() == 1 ? unico : NomeLivre(pasta, NomeSeguro(i.nome));
        if(ExtrairUm(a, i, destino, andar, feito, total, erro, estragado)) { prontos.push_back(destino); continue; }
        for(const std::string &p : prontos) ApagarTudo(p);
        return false;
    }
    return true;
}

// Tira do ZIP os arquivos de disco. Nada é trocado por cima do que já existe.
bool ExtrairDisco(const std::string &zip, const std::string &pasta, const std::function<bool(u64, u64)> &andar, std::string &erro, bool &estragado) {
    Arquivo a;
    std::vector<ItemZip> l, usar;
    estragado = true;
    if(!a.AbrirLeitura(zip) || !LerZip(a, l)) { erro = "O arquivo ZIP está estragado."; return false; }
    u64 total = 0, feito = 0;
    for(const ItemZip &i : l) {
        const std::string x = Extensao(i.nome);
        if(x != "iso" && x != "bin" && x != "cue" && x != "img") continue;
        usar.push_back(i);
        total += i.tamanho;
    }
    if(usar.empty()) { erro = "O ZIP não tem uma imagem de disco."; return false; }
    estragado = false;
    if(EspacoLivre() < total) { erro = "Falta espaço no disco para " + TamanhoLegivel(total) + "."; return false; }
    std::vector<std::string> prontos;
    for(const ItemZip &i : usar) {
        const std::string destino = pasta + "/" + NomeSeguro(i.nome);
        if(ExtrairUm(a, i, destino, andar, feito, total, erro, estragado)) { prontos.push_back(destino); continue; }
        for(const std::string &p : prontos) ApagarTudo(p);
        return false;
    }
    bool folha = false;
    std::string bin;
    for(const std::string &p : prontos) { const std::string x = Extensao(p); if(x == "cue") folha = true; else if(x == "bin") bin = bin.empty() ? p : "?"; }
    if(!folha && bin.size() > 1 && ComecaCom(pasta, "/dev_hdd0/PSXISO")) CriarCue(bin);
    return true;
}

void Processar(const Transferencia &t) {
    const std::string ext = Extensao(t.item.arquivo);
    // Local: já está no console ou num pendrive; nada é baixado, e o original só sai do HD, e só se deu certo.
    const bool local = !t.item.url.empty() && t.item.url[0] == '/', zip = ext == "zip", disco = DiscoEmZip(t.item);
    bool pkg = ext == "pkg";
    const std::string pasta = "/dev_hdd0/" + PastaDoItem(t.item);
    const std::string espera = CaminhoDeEspera(t.item.url), dentro = espera + ".dentro.pkg";  // o pacote que saiu do ZIP
    std::string destino = local ? t.item.url : pkg || zip ? espera + "." + ext : pasta + "/" + t.item.arquivo;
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
    if(local && !Existe(destino)) { Mudar(t.id, Falhou, "O arquivo não está mais no console."); return; }
    CriarPastas(pasta);
    if(!pkg && !zip && Existe(destino)) { Mudar(t.id, Falhou, "Já existe um arquivo com este nome em " + pasta + "."); return; }
    // O pacote que veio dentro do Martini dispensa a internet, desde que seja mesmo o anunciado pela loja.
    const std::string junto = pkg && VemJunto(t.item) && SomaDoArquivo(Junto(t.item)) == t.item.sha256 ? Junto(t.item) : "";
    bool ok = ((pkg || zip) && Existe(destino)) || !junto.empty(), estragado = false;  // pacote já baixado, de uma instalação que não terminou
    std::string aviso = pkg ? "Instalado" : "Salvo em " + pasta;
    if(pasta == "/dev_hdd0/PS2ISO" || pasta == "/dev_hdd0/PSPISO") aviso += ". O HEN não abre este formato.";
    if(zip && !disco && Existe(dentro)) ok = true;  // já extraído, de uma instalação que não terminou
    if(!ok) {
        const u64 ja = TamanhoDe(espera + ".parcial");
        if(t.item.tamanho > ja && EspacoLivre() < t.item.tamanho - ja) { Mudar(t.id, Falhou, "Falta espaço no disco para " + TamanhoLegivel(t.item.tamanho) + "."); return; }
        Mudar(t.id, Baixando);
        ok = Baixar(t.item.url, destino, t.item.sha256, andar, erro);
        if(ok && !t.item.sha1.empty() && SomaDoPacoteOficial(destino) != t.item.sha1) { ok = false; estragado = true; erro = "O arquivo veio diferente do anunciado. Tente de novo."; }
    }
    if(ok && zip && !disco) {
        int quantos = 1;
        if(!Existe(dentro)) {
            Mudar(t.id, Instalando);
            m = Medidor();
            ok = ExtrairPacotes(destino, dentro, pasta, andar, quantos, erro, estragado);
        }
        if(ok && !quantos) {  // sem pacote dentro: fica guardado inteiro
            if(!Renomear(destino, NomeLivre(pasta, t.item.arquivo))) { ok = false; erro = "Não consegui gravar em " + pasta + "."; }
        } else if(ok) {
            ApagarTudo(destino);
            if(quantos == 1) { pkg = true; destino = dentro; aviso = "Instalado"; }
            else { char n[80]; snprintf(n, sizeof n, "O ZIP tem %d pacotes: escolha em Ajustes, Pacotes.", quantos); aviso = n; g_procurar = true; }
        }
    } else if(ok && zip) {
        Mudar(t.id, Instalando);
        m = Medidor();
        ok = ExtrairDisco(destino, pasta, andar, erro, estragado);
        if(ok) ApagarTudo(destino);
    } else if(ok && ext == "bin" && pasta == "/dev_hdd0/PSXISO") CriarCue(destino);
    const std::string pacote = junto.empty() ? destino : junto;
    // O módulo é carregado alguns segundos depois de a tela abrir.
    for(int i = 0; ok && pkg && !local && i < 400 && Modulo() == ModuloCarregando; ++i) Dormir(100);
    const bool doWebman = t.item.titulo_id == kInstaladorDoWebman;  // só precisa ser aberto uma vez: não passa pelo menu do PS3
    if(ok && pkg && !local && !doWebman && g_config.instalarPeloPs3 && Modulo() == ModuloAtivo) {
        std::string titulo;
        const Conferencia c = ConferirPacote(pacote, titulo, erro, true);
        ok = c == PacoteEntrou;
        estragado = c == PacoteInvalido;
        if(ok) {
            Guarda g(*g_t);
            Transferencia *x = PorId(t.id);
            if(x && !x->cancelar) {
                x->pronto = pacote; x->titulo = titulo; x->estado = ParaInstalar; x->oferecer = true; x->velocidade = 0;
                g_salvar = true;
                Registrar("%s: pronto para o instalador do PS3", t.item.arquivo.c_str());
                return;
            }
            ok = false;
        }
    } else if(ok && pkg) {
        std::string titulo;
        for(bool espera = true; espera;) {
            { Guarda g(*g_t); espera = g_pausa; Transferencia *x = PorId(t.id); if(!espera && x) x->estado = Instalando; }
            if(espera) Dormir(50);
        }
        Mudar(t.id, Instalando);
        m = Medidor();
        const ResultadoPkg r = InstalarPkg(pacote, andar, titulo, erro);
        ok = r == PkgInstalado || r == PkgPeloMenu;
        estragado = r == PkgInvalido;
        if(r == PkgPeloMenu) aviso = local ? "Este só o PS3 instala: escolha o instalador do PS3 em Ajustes, Pacotes." : "Este só o PS3 instala: abra em Ajustes, Pacotes.";
        if(r == PkgInstalado) { Guarda g(*g_t); Transferencia *x = PorId(t.id); if(x) x->titulo = titulo; }
        if(local) { if(r == PkgInstalado && g_config.apagarPkg && ComecaCom(destino, "/dev_hdd0/")) ApagarTudo(destino); g_procurar = true; }
        else if(!junto.empty()) ;  // é do Martini: fica onde está
        else if(ok && (r == PkgPeloMenu || !g_config.apagarPkg)) { if(!Renomear(destino, NomeLivre(pasta, zip ? t.item.arquivo.substr(0, t.item.arquivo.size() - 4) + ".pkg" : t.item.arquivo))) aviso += ", mas não consegui guardar o pacote"; }
        else if(ok) ApagarTudo(destino);
    }
    bool cancelado = false;
    { Guarda g(*g_t); Transferencia *x = PorId(t.id); cancelado = !x || x->cancelar; }
    // Falha do console (espaço, disco) guarda o pacote: tentar de novo não baixa outra vez.
    if(!ok && (pkg || zip) && !local && (cancelado || estragado)) ApagarTudo(destino);
    Registrar("%s: %s", t.item.arquivo.c_str(), ok ? aviso.c_str() : erro.c_str());
    if(ok) { Mudar(t.id, Concluido, aviso); PedirVarredura(); }
    else Mudar(t.id, cancelado ? Cancelado : Falhou, cancelado ? "Cancelado." : erro);
}

// Uma atualização que não entrou leva junto as mais novas do mesmo jogo: elas podem depender dela. Com a trava g_t na mão.
void PararSeguintes(const Transferencia &t) {
    if(t.item.tipo != ItemAtualizacao || t.estado <= Concluido || t.item.titulo_id.empty()) return;
    for(Transferencia &x : g_fila) if(x.id > t.id && (x.estado == NaFila || x.estado == ParaInstalar) && x.item.tipo == ItemAtualizacao && x.item.titulo_id == t.item.titulo_id) {
        x.estado = t.estado;
        x.pronto.clear();  // o arquivo fica: repetir não baixa de novo
        x.mensagem = "A atualização anterior não foi instalada. Repita aquela primeiro.";
        g_salvar = true;
    }
}

std::set<std::string> g_licencas;
bool g_licencasLidas = false;
void GuardarLicencas(std::set<std::string> l) { Guarda g(*g_t); g_licencas.swap(l); g_licencasLidas = true; }
int g_entraram = 0, g_faltaram = 0, g_semCerteza = 0;  // para a tela contar, uma vez
// De volta do instalador do PS3. Da última para a primeira: uma atualização troca os arquivos da anterior.
void ConferirEntregues() {
    std::vector<Transferencia> v;
    { Guarda g(*g_t); for(const Transferencia &t : g_fila) if(t.entregue) v.push_back(t); }
    std::set<std::string> entraram;
    for(std::size_t i = v.size(); i-- > 0;) {
        const Transferencia &t = v[i];
        std::string titulo, erro;
        Conferencia c = ConferirPacote(t.pronto, titulo, erro);
        if(c == PacoteNaoEntrou && entraram.count(titulo)) c = PacoteEntrou;
        if(c == PacoteEntrou) entraram.insert(titulo);
        const bool baixado = ComecaCom(t.pronto, std::string(kPastaParciais) + "/");
        std::string aviso = "Instalado";
        if(c == PacoteSemComoSaber) aviso = "Entregue ao instalador do PS3, sem confirmação de que entrou";
        if(c == PacoteEntrou && baixado && g_config.apagarPkg) ApagarTudo(t.pronto);
        else if(c <= PacoteSemComoSaber && c != PacoteNaoEntrou && baixado && CriarPastas("/dev_hdd0/packages")) {
            const std::string n = NomeLivre("/dev_hdd0/packages", TituloDoArquivo(t.item.arquivo) + ".pkg");
            if(Renomear(t.pronto, n)) { g_procurar = true; aviso += ". O pacote ficou em /dev_hdd0/packages"; }
        }
        if(c == PacoteEntrou || c == PacoteSemComoSaber) Mudar(t.id, Concluido, aviso);
        else Mudar(t.id, Falhou, "O instalador do PS3 não terminou. Aperte X para tentar de novo.");
        Guarda g(*g_t);
        ++(c == PacoteEntrou ? g_entraram : c == PacoteSemComoSaber ? g_semCerteza : g_faltaram);
        if(Transferencia *x = PorId(t.id)) { x->entregue = false; x->pronto.clear(); PararSeguintes(Transferencia(*x)); }
    }
    if(!v.empty()) { g_salvar = true; PedirVarredura(); }
}

void TarefaFila() {
    ConferirEntregues();
    for(;;) {
        Transferencia t;
        { Guarda g(*g_t); for(const Transferencia &x : g_fila) if(x.estado == NaFila) { t = x; break; } }
        if(t.id) {
            try { Processar(t); } catch(const std::bad_alloc &) { Mudar(t.id, Falhou, "Faltou memória para este arquivo."); }
            Guarda g(*g_t);
            if(const Transferencia *x = PorId(t.id)) PararSeguintes(Transferencia(*x));
        }
        else Dormir(100);
    }
}

std::vector<LojaDeArquivo> g_fabrica;  // o lojas.json do pacote; só muda em CarregarConfig, antes das tarefas
const char *g_arquivoConfig = "config.json";

std::string EnderecoNoConsole(const std::string &e) { return EhHttp(e) || e[0] == '/' ? e : Local(e.c_str()); }
const LojaDeArquivo *DoPacote(const std::string &endereco) {
    for(const LojaDeArquivo &f : g_fabrica) if(EnderecoNoConsole(f.endereco) == endereco) return &f;
    return 0;
}

struct Inclusao { Inclusao() : pronta(false) {} bool pronta; std::vector<Loja> lojas; std::string erro; };
Inclusao g_inclusao;

// A lista que está ao lado do lojas.json num pendrive é copiada: a loja continua abrindo sem ele.
void ProcurarLojas() {
    Inclusao r;
    std::vector<std::string> pastas;
    for(int i = 0; i < 8; ++i) { char u[16]; snprintf(u, sizeof u, "/dev_usb%03d", i); pastas.push_back(u); }
    pastas.push_back("/dev_hdd0");
    std::string corpo, pasta;
    for(const std::string &p : pastas) if(LerArquivo(p + "/lojas.json", corpo, 1024 * 1024)) { pasta = p; break; }
    std::vector<LojaDeArquivo> l;
    if(pasta.empty()) r.erro = "Não achei o arquivo lojas.json na raiz de um pendrive.";
    else if(LerLojas(corpo, l, r.erro)) for(const LojaDeArquivo &a : l) {
        if(CatalogoDescontinuado(a.endereco)) continue;
        Loja x;
        x.nome = a.nome; x.endereco = a.endereco; x.ativa = a.ativa; x.jogos = a.jogos;
        if(!EhHttp(a.endereco) && a.endereco[0] != '/') {
            std::string lista;
            x.endereco = Local(("listas/" + NomeSeguro(a.endereco)).c_str());
            CriarPastas(Local("listas"));
            if(!LerArquivo(pasta + "/" + a.endereco, lista) || !GravarArquivo(x.endereco, lista)) { r.erro += (r.erro.empty() ? "" : " ") + ("Não consegui ler " + a.endereco + "."); continue; }
        }
        r.lojas.push_back(x);
    }
    Registrar("lojas.json em %s: %d lojas %s", pasta.c_str(), int(r.lojas.size()), r.erro.c_str());
    r.pronta = true;
    Guarda g(*g_t);
    g_inclusao = r;
}

std::string ChaveDoItem(const ItemLoja &it) { return it.titulo_id + "|" + ParaBusca(it.nome); }

// Mostra a lista guardada, busca a nova e troca uma pela outra. Os ícones do pacote valem para as duas.
// Sem |rede|, para na guardada.
void LerCatalogoGuardado(Pagina &p, const std::string &guardada, bool rede, const std::function<void()> &publicar) {
    const std::string doPacote = Local(guardada.c_str()), ultima = doPacote + ".ultima";
    std::string corpo, antes, base, erro;
    std::vector<ItemLoja> l;
    std::map<std::string, std::string> icones;
    if(LerArquivo(doPacote, corpo) && LerCatalogo(corpo, doPacote, l, erro)) for(const ItemLoja &it : l) if(!it.icone.empty()) icones[ChaveDoItem(it)] = it.icone;
    const auto porIcones = [&icones](std::vector<ItemLoja> &v) {
        for(ItemLoja &it : v) { const auto i = icones.find(ChaveDoItem(it)); if(i != icones.end()) it.icone = i->second + (it.icone.empty() ? "" : "\n" + it.icone); }
    };
    std::vector<ItemLoja> u;
    if(LerGravado(ultima, antes) && LerCatalogo(antes, p.endereco, u, erro)) { porIcones(u); l.swap(u); }
    if(!l.empty()) { p.itens = l; p.estado = ListaPronta; p.atualizando = rede; publicar(); }
    p.atualizando = false;
    if(!rede) return;
    corpo.clear();
    if(!Buscar(p.endereco, corpo, base, erro, 12 * 1024 * 1024) || !LerCatalogo(corpo, base, u, erro)) {
        if(p.itens.empty()) { p.estado = ListaErro; p.erro = erro; } else p.guardada = true;
        return;
    }
    porIcones(u);
    p.mudou = true;
    p.itens.swap(u);
    p.estado = ListaPronta;
    std::string semLicencas;
    if(!CatalogoSemLicencas(corpo, semLicencas)) { Registrar("catálogo: cache não gravado; TSV de licenças malformado"); return; }
    static Trava gravando;  // a Loja e o acervo podem baixar a mesma lista ao mesmo tempo
    Guarda g(gravando);
    p.mudou = semLicencas != antes;
    if(p.mudou) GravarArquivo(ultima, semLicencas);
}

// Lida na primeira tarefa que precisar; depois disso não muda mais.
const TabelaDeNotas &TabelaDasNotas() {
    static Trava lendo;
    static bool lida = false;
    static TabelaDeNotas t;
    Guarda g(lendo);
    if(!lida) {
        std::string s;
        const u64 t0 = Milis();
        if(LerArquivo(Local("catalogos/notas.tsv"), s)) LerNotas(s, t);
        Registrar("notas: %d em %d ms", int(t.size()), int(Milis() - t0));
        lida = true;
    }
    return t;
}
void DarNotas(std::vector<ItemLoja> &v) {
    Jogo j;
    for(ItemLoja &it : v) if(!it.pasta) it.nota = NotaDe(TabelaDasNotas(), it.titulo_id, !it.sistema.empty() ? it.sistema : TipoDaCategoria("", it.titulo_id, j.tipo) && j.tipo == TipoPs3Hd ? "PS3" : "", it.nome);
}

void LerPagina(Pagina &p, const std::function<void()> &publicar) {
    std::string corpo, base = p.endereco;
    const LojaDeArquivo *f = DoPacote(p.endereco);
    if(f && !f->guardada.empty()) { LerCatalogoGuardado(p, f->guardada.c_str(), true, publicar); return; }
    p.estado = ListaErro;
    if(EhHttp(p.endereco)) { if(!Buscar(CodificarUrl(UrlDireta(p.endereco)), corpo, base, p.erro, 12 * 1024 * 1024)) return; }
    else if(!LerArquivo(p.endereco, corpo)) { p.erro = "Não achei o arquivo " + p.endereco + "."; return; }
    if(LerCatalogo(corpo, base, p.itens, p.erro)) p.estado = ListaPronta;
}

// A contagem do shared_ptr não é protegida entre tarefas neste compilador: só se copia ou solta com a trava g_t.
// O antigo passa por g_acervosVelhos e é apagado pela tarefa do disco, porque são dezenas de megabytes e a tela pararia. Só entra
// ali quem não tem outro dono: a tarefa o solta já sem a trava.
AcervoLido g_acervo;
std::vector<AcervoLido> g_acervosVelhos;
EstadoDoAcervo g_acervoEstado;
int g_acervoId = 0, g_acervoVisto = 0;
std::string g_acervoDe;  // os endereços ligados na última leitura

// Primeiro o que está no disco, para a tela abrir na hora; depois, de novo, com o que vier da internet.
void LerAcervo(const std::string &de, const std::vector<Loja> &lojas) {
    std::string tabela, base, texto;
    Classes classes;
    LerArquivo(Local("catalogos/generos.tsv"), tabela);
    LerArquivo(Local("jogos.tsv"), base, 4 << 20);
    if(LerArquivo(Local("catalogos/classes.tsv"), texto, 1 << 20)) LerClasses(texto, classes);
    for(int volta = 0; volta < 2; ++volta) {
        std::vector<std::vector<ItemLoja> > listas;
        bool guardado = false, mudou = volta == 0;
        for(const Loja &loja : lojas) {
            const std::string &e = loja.endereco;
            const LojaDeArquivo *f = DoPacote(e);
            const bool copia = f && !f->guardada.empty();
            if(volta == 0 && !copia && EhHttp(e)) continue;
            Pagina p;
            p.endereco = e;
            const auto nada = []() {};
            try {
                if(copia) LerCatalogoGuardado(p, f->guardada.c_str(), volta == 1, nada); else LerPagina(p, nada);
                DarNotas(p.itens);
                const bool homebrews = f && (f->endereco == "homebrews.json" || f->guardada == "catalogos/homebrew.json");
                for(ItemLoja &it : p.itens) {
                    it.loja = loja.nome;
                    if(homebrews && Extensao(it.arquivo) == "pkg") { it.caseiro = true; it.nota = 0; }
                }
                listas.push_back(std::vector<ItemLoja>());
            } catch(const std::bad_alloc &) { Registrar("acervo: faltou memória para %s", e.c_str()); continue; }
            guardado = guardado || p.guardada || (EhHttp(e) && p.estado == ListaErro);
            mudou = mudou || p.mudou || (!copia && EhHttp(e) && !p.itens.empty());
            listas.back().swap(p.itens);
        }
        std::shared_ptr<Acervo> a;
        const u64 t0 = Milis();
        // Nada novo na internet: o que está na tela já é isto, e montar de novo só gastaria memória.
        try { if(mudou) { a.reset(new Acervo); MontarAcervo(listas, tabela, base, classes, *a); } } catch(const std::bad_alloc &) { a.reset(); Registrar("acervo: faltou memória"); }
        if(a) Registrar("acervo: %d jogos em %d ms%s", int(a->jogos.size()), int(Milis() - t0), volta ? ", atualizado" : "");
        else Registrar("acervo: nada novo%s", guardado ? ", sem internet" : "");
        Guarda g(*g_t);
        if(g_acervoDe != de) return;  // ligaram ou desligaram um catálogo no meio: outra leitura já começou
        if(a) {
            if(g_acervo && g_acervo.use_count() == 1) { g_acervosVelhos.push_back(AcervoLido()); g_acervosVelhos.back().swap(g_acervo); }  // a tela nem o viu
            g_acervo = a;
            a.reset();
        }
        g_acervoEstado.atualizando = volta == 0;
        g_acervoEstado.guardado = guardado;
        ++g_acervoId;
    }
}

// Os lugares em que as pessoas guardam pacotes; os mesmos do menu do PS3 e do webMAN.
std::vector<PacoteLocal> ProcurarPacotes() {
    std::vector<std::string> pastas(1, "/dev_hdd0/packages");
    for(int i = 0; i < 8; ++i) {
        char u[16];
        snprintf(u, sizeof u, "/dev_usb%03d", i);
        if(Existe(u)) for(const char *s : {"", "/packages", "/PKG"}) pastas.push_back(std::string(u) + s);
    }
    std::vector<PacoteLocal> r;
    for(const std::string &p : pastas) for(const Entrada &e : Listar(p)) {
        const std::string x = Extensao(e.nome);
        if(e.pasta || (x != "pkg" && x != "p3t") || r.size() >= 200) continue;
        PacoteLocal q = {p + "/" + e.nome, TituloDoArquivo(e.nome), "", TamanhoDe(p + "/" + e.nome), x == "p3t"};
        Arquivo a;
        Pkg k;
        std::string erro, sfo;
        if(!q.tema && a.AbrirLeitura(q.caminho) && k.Abrir(a, erro)) {
            q.codigo = k.Titulo();
            q.tema = k.TipoDeConteudo() == 9;
            for(std::size_t i = 0; i < k.Itens().size(); ++i) if(k.Itens()[i].nome == "PARAM.SFO" && k.LerItem(a, i, sfo)) {
                Sfo s;
                if(LerSfo(sfo.data(), sfo.size(), s) && !s["TITLE"].empty()) { q.nome = Aparar(s["TITLE"]); for(char &c : q.nome) if(c == '\n') c = ' '; }
                break;
            }
        }
        bool repetido = false;  // no FAT32, /PKG e /pkg são a mesma pasta
        for(const PacoteLocal &o : r) repetido = repetido || Minusculas(o.caminho) == Minusculas(q.caminho);
        if(!repetido) r.push_back(q);
    }
    return r;
}

void TarefaDisco() {
    u64 livreEm = 0;
    for(;;) {
        if(!livreEm || Milis() - livreEm > 10000) { livreEm = Milis(); g_livre = EspacoLivre(); }
        if(g_procurar) {
            g_procurando = true;
            g_procurar = false;
            std::vector<PacoteLocal> l = ProcurarPacotes();
            Guarda g(*g_t);
            g_pacotes.swap(l);
            g_procurando = false;
        }
        if(g_salvar) SalvarFila();
        if(g_sobras) LimparSobras();
        { std::vector<AcervoLido> velhos; { Guarda g(*g_t); velhos.swap(g_acervosVelhos); } }
        std::string apagar;
        { Guarda g(*g_t); for(const Remocao &r : g_remover) if(!r.feita) { apagar = r.caminho; break; } }
        if(!apagar.empty()) {
            const bool ok = ApagarTudo(apagar);
            { Guarda g(*g_t); for(Remocao &r : g_remover) if(r.caminho == apagar) { r.feita = true; r.ok = ok; } }
            g_varrer = g_procurar = true;
        }
        if(g_varrer) {
            g_varrendo = true;
            g_varrer = false;
            const u64 t0 = Milis();
            std::vector<Jogo> l = VarrerBiblioteca();
            GuardarLicencas(LicencasDoConsole());
            if(!g_baseLida) { if(!LerArquivo(Local("jogos.tsv"), g_base, 4 << 20)) g_base.clear(); g_baseLida = true; }
            if(g_classes.empty()) { std::string t; if(LerArquivo(Local("catalogos/classes.tsv"), t, 1 << 20)) LerClasses(t, g_classes); }
            for(Jogo &j : l) {
                DarClasse(j, g_classes);
                const std::string s = j.Caseiro() ? "" : SistemaDe(j);
                j.nota = NotaDe(TabelaDasNotas(), j.id, s, j.nome);
                Ficha f;  // o nome do arquivo pode não ser o do jogo; o da base é
                if(!j.nota && !s.empty() && FichaDoCodigo(j.id, f)) j.nota = NotaDe(TabelaDasNotas(), j.id, s, f.nome);
            }
            int fora = 0, faltam = 0;
            for(const Jogo &j : l) { fora += j.foraDoMenu; faltam += j.semLicenca; }
            Registrar("biblioteca: %d itens em %d ms; %d fora do menu do PS3, %d sem licença", int(l.size()), int(Milis() - t0), fora, faltam);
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
        Dormir(30);
    }
}

void TarefaLoja() {
    for(;;) {
        Pagina p;
        bool pedida = false;
        { Guarda g(*g_t); pedida = g_paginaPedida; if(pedida) { p = g_pagina; g_paginaPedida = false; } }
        if(pedida) {
            int id = p.id;
            // Se já pediram outra, esta é descartada.
            std::string tabela;
            LerArquivo(Local("catalogos/generos.tsv"), tabela);
            const auto publicar = [&]() {
                FiltrarCatalogoPs3(p.itens, tabela);
                DarNotas(p.itens);
                Guarda g(*g_t);
                if(g_pagina.id == id) { p.id = ++id; g_pagina = p; }
            };
            const u64 t0 = Milis();
            try { LerPagina(p, publicar); } catch(const std::bad_alloc &) { p.itens.clear(); p.estado = ListaErro; p.erro = "A lista é grande demais para o PS3."; }
            Registrar("loja \"%s\": %d itens em %d ms%s%s", p.titulo.c_str(), int(p.itens.size()), int(Milis() - t0), p.guardada ? ", lista guardada" : p.erro.empty() ? "" : ", ", p.erro.c_str());
            publicar();
        }
        Dormir(30);
    }
}
}

bool CatalogoDescontinuado(const std::string &endereco) {
    const std::string nome = Minusculas(NomeDoArquivo(endereco));
    return nome == "ports.json" || nome == "ps3-pro-ports.json" || nome == "ported_games_downloader.xml";
}

void CarregarConfig() {
    std::string s, e;
    Json j;
    Config c;
    g_arquivoConfig = "config.json";
    if(LerGravado(Local("usos.json"), s)) LerUsos(s, g_usos);
    if(LerGravado(Local("organizacao.json"), s)) LerOrganizacao(s, g_org);
    if(!LerArquivo(Local("lojas.json"), s)) s.clear();
    if(!LerLojas(s, g_fabrica, e)) { g_inclusao.pronta = true; g_inclusao.erro = e; Registrar("lojas.json: %s", e.c_str()); }  // alguém o mudou por FTP e errou
#ifdef MARTINI_TESTE
    if(LerArquivo(Local("teste-lojas-internas.txt"), s, 16) && Aparar(s) == "1") {
        g_arquivoConfig = "config-interno.json";
        std::vector<LojaDeArquivo> internas;
        e.clear();
        if(!LerArquivo(Local("lojas-internas.json"), s, 1024 * 1024)) e = "Não achei o arquivo lojas-internas.json, ou ele passou de 1 MiB.";
        else if(LerLojas(s, internas, e)) {
            for(const LojaDeArquivo &l : internas) if(std::none_of(g_fabrica.begin(), g_fabrica.end(), [&l](const LojaDeArquivo &f) { return f.endereco == l.endereco; })) g_fabrica.push_back(l);
            Registrar("lojas internas: %d lojas; configuração em %s", int(internas.size()), g_arquivoConfig);
        }
        if(!e.empty()) { g_inclusao.pronta = true; g_inclusao.erro = e; Registrar("lojas-internas.json: %s", e.c_str()); }
    }
#endif
    // As sessões que o módulo residente anotou desde a última vez.
    const std::string sessoes = RecolherSessoes();
    if(!sessoes.empty() && (!SomarSessoes(sessoes, g_usos) || SalvarUsos())) EsquecerSessoes();
    if(LerGravado(Local(g_arquivoConfig), s) && Json::Ler(s, j, e)) {
        c.discoDireto = j["disco_direto"].Log(true);
        c.apagarPkg = j["apagar_pkg"].Log(true);
        c.atualizarSozinho = j["atualizar_sozinho"].Log();
        c.versoesBeta = j["versoes_beta"].Log();
        c.contarHoras = j["contar_horas"].Log(true);
        c.voltar = j["voltar"].Log(true);
        c.instalarPeloPs3 = j["instalador_do_ps3"].Log(true);  // a chave antiga, instalar_pelo_ps3, nascia desligada
        c.foraAvisados = j["fora_avisados"].Str();
        c.webmanInstalando = int(j["webman_instalando"].Num() % 3);
        c.webmanPerguntado = j["webman_perguntado"].Str();
        c.mostrarFps = j["mostrar_fps"].Log();
        c.telaLenta = j["tela_lenta"].Log();
        c.lojasReunidas = j["lojas_reunidas"].Log();
        c.resolucao = int(j["resolucao"].Num() % 3);
        c.ventoinha = int(j["ventoinha"].Num() % 3);
        if(j["alvo"].Num()) c.alvo = int(j["alvo"].Num() % 100);
        if(j["fixa"].Num()) c.fixa = int(j["fixa"].Num() % 100);
        c.musica = j["musica"].Str("*");
        c.sons = j["sons"].Str("*");
        for(const Json &x : j["lojas"].Itens()) {
            Loja l;
            l.nome = x["nome"].Str(); l.endereco = x["endereco"].Str(); l.ativa = x["ativa"].Log(true);
            if(l.endereco.empty() || CatalogoDescontinuado(l.endereco)) continue;
            const LojaDeArquivo *f = DoPacote(l.endereco);
            l.jogos = x["jogos"].Log(!f || f->jogos);
            // Antes, loja digitada entrava fora destas telas, e os complementos e as demonstrações não tinham lugar nelas.
            if(!c.lojasReunidas && (!f || f->jogos)) l.jogos = true;
            c.lojas.push_back(l);
        }
        for(const Json &x : j["lojas_vistas"].Itens()) c.lojasVistas.push_back(x.Str());
        // Configurações antigas não identificam as lojas vistas por endereço.
        // Preserva-se a decisão sobre a primeira loja, sem marcar fontes novas como vistas.
        if(!j["lojas_vistas"].EhLista()) c.lojasVistas.push_back("homebrews.json");
    }
    // Cada loja que vem no pacote entra uma vez só: quem a tirar da lista não a recebe de novo.
    for(const LojaDeArquivo &f : g_fabrica) {
        if(CatalogoDescontinuado(f.endereco)) continue;
        if(std::find(c.lojasVistas.begin(), c.lojasVistas.end(), f.endereco) != c.lojasVistas.end()) continue;
        c.lojasVistas.push_back(f.endereco);
        Loja l;
        l.nome = f.nome;
        l.endereco = EnderecoNoConsole(f.endereco);
        l.ativa = f.ativa;
        l.jogos = f.jogos;
        if(std::any_of(c.lojas.begin(), c.lojas.end(), [&l](const Loja &x) { return x.endereco == l.endereco; })) continue;  // a pessoa já tinha cadastrado
        c.lojas.push_back(l);
    }
    if(!j["catalogos_ps3"].Log()) {
        for(Loja &l : c.lojas) if(l.endereco == Local("homebrews.json")) l.jogos = true;
    }
    std::stable_partition(c.lojas.begin(), c.lojas.end(), [](const Loja &l) {
        const LojaDeArquivo *f = DoPacote(l.endereco);
        return f && f->guardada.compare(0, 14, "catalogos/nps-") == 0;
    });
    c.lojasReunidas = true;
    g_config = c;
}

void SalvarConfig() {
    Json j = Json::NovoObjeto(), l = Json::NovaLista();
    j.Por("disco_direto", Json::DeLogico(g_config.discoDireto));
    j.Por("apagar_pkg", Json::DeLogico(g_config.apagarPkg));
    j.Por("atualizar_sozinho", Json::DeLogico(g_config.atualizarSozinho));
    j.Por("versoes_beta", Json::DeLogico(g_config.versoesBeta));
    j.Por("contar_horas", Json::DeLogico(g_config.contarHoras));
    j.Por("voltar", Json::DeLogico(g_config.voltar));
    j.Por("instalador_do_ps3", Json::DeLogico(g_config.instalarPeloPs3));
    j.Por("fora_avisados", g_config.foraAvisados);
    j.Por("webman_instalando", Json::DeNumero(g_config.webmanInstalando));
    j.Por("webman_perguntado", g_config.webmanPerguntado);
    j.Por("mostrar_fps", Json::DeLogico(g_config.mostrarFps));
    Json vistas = Json::NovaLista();
    for(const std::string &x : g_config.lojasVistas) vistas.Juntar(x);
    j.Por("lojas_vistas", vistas);
    j.Por("catalogos_ps3", Json::DeLogico(true));
    j.Por("lojas_reunidas", Json::DeLogico(g_config.lojasReunidas));
    j.Por("tela_lenta", Json::DeLogico(g_config.telaLenta));
    j.Por("resolucao", Json::DeNumero(g_config.resolucao));
    j.Por("ventoinha", Json::DeNumero(g_config.ventoinha));
    j.Por("alvo", Json::DeNumero(g_config.alvo));
    j.Por("fixa", Json::DeNumero(g_config.fixa));
    j.Por("musica", g_config.musica);
    j.Por("sons", g_config.sons);
    for(const Loja &x : g_config.lojas) {
        Json o = Json::NovoObjeto();
        o.Por("nome", x.nome); o.Por("endereco", x.endereco); o.Por("ativa", Json::DeLogico(x.ativa)); o.Por("jogos", Json::DeLogico(x.jogos));
        l.Juntar(o);
    }
    j.Por("lojas", l);
    GravarArquivo(Local(g_arquivoConfig), j.Escrever());
}
bool SalvarOrganizacao() { return GravarArquivo(Local("organizacao.json"), EscreverOrganizacao(g_org)); }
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
    SalvarConfig();
    CriarTarefa("modulo", [liga, insistir]() { if(liga) LigarModulo(insistir); else DesligarModulo(); });
}
bool LicencaNoConsole(const std::string &conteudo) { Guarda g(*g_t); return !g_licencasLidas || g_licencas.count(conteudo); }
namespace { int g_saiuDoInicio = 0; std::string g_erroDoInicio; }
bool SaiuDoInicio(std::string &erro) {
    Guarda g(*g_t);
    if(!g_saiuDoInicio) return false;
    g_saiuDoInicio = 0;
    erro = g_erroDoInicio;
    return true;
}

void PedirMedidas() {
    if(g_medindo || Modulo() != ModuloAtivo) return;
    g_medindo = true;
    CriarTarefa("medidas", []() {
        Medidas m;
        const bool ok = Medir(m);
        { Guarda g(*g_t); if(ok) { g_medidas = m; g_mediu = true; } }
        g_medindo = false;
    });
}
bool MedidasAtuais(Medidas &m) { Guarda g(*g_t); m = g_medidas; return g_mediu; }

// --- Configurações do PS3 ---
namespace {
struct Recadinho { std::string texto; bool erro; };
EstadoDoPs3 g_ps3;
int g_ps3Vista = 0;
std::vector<std::function<void()> > g_ordens;
std::vector<Recadinho> g_recados;
volatile bool g_ps3Ocupado = false, g_ps3Vivo = false;

void AvisarDoPs3(const std::string &t, bool erro = false) { Guarda g(*g_t); const Recadinho r = {t, erro}; g_recados.push_back(r); }
void TarefaPs3() {
    for(;;) {
        std::function<void()> f;
        { Guarda g(*g_t); g_ps3Ocupado = !g_ordens.empty(); if(g_ps3Ocupado) { f = g_ordens.front(); g_ordens.erase(g_ordens.begin()); } }
        if(f) f(); else Dormir(50);
    }
}
void Ordenar(std::function<void()> f) {
    Guarda g(*g_t);
    if(!g_ps3Vivo) { g_ps3Vivo = true; CriarTarefa("ps3", TarefaPs3); }
    g_ps3Ocupado = true;
    g_ordens.push_back(f);
}
bool Conversar(const std::string &linhas, int segundos, Opcoes &o) {
    std::vector<RedeSemFio> redes;
    const bool ok = ConversarComMenu(linhas, segundos, o, redes);
    Guarda g(*g_t);
    ++g_ps3.versao;
    g_ps3.falhou = !ok;
    if(!ok) return false;
    for(const auto &x : o) if(x.first[0] != '=') g_ps3.valores[x.first] = x.second;
    if(o.count("!procurar") || linhas == "!procurar\n") { g_ps3.redes = redes; g_ps3.procurou = true; }
    return true;
}
// O estado 3 é "com endereço". O roteador pode demorar para dar um.
bool EsperarConexao() {
    for(int i = 0; i < 20; ++i) {
        Opcoes o;
        if(Conversar("!rede\n", 3, o) && ValorDe(o, "!rede")[0] == '3') return true;
        Dormir(1000);
    }
    return false;
}
bool InternetResponde() {
    std::string corpo, fim, erro;
    return Buscar("http://fus01.ps3.update.playstation.net/update/ps3/list/us/ps3-updatelist.txt", corpo, fim, erro, 64 * 1024) && !VersaoNaLista(corpo).empty();
}
}

bool PegarDoPs3(EstadoDoPs3 &e) {
    Guarda g(*g_t);
    if(g_ps3Vista == g_ps3.versao) return false;
    g_ps3Vista = g_ps3.versao;
    e = g_ps3;
    return true;
}
bool OcupadoComPs3() { return g_ps3Ocupado; }
bool AvisoDoPs3(std::string &t, bool &erro) {
    Guarda g(*g_t);
    if(g_recados.empty()) return false;
    t = g_recados[0].texto; erro = g_recados[0].erro;
    g_recados.erase(g_recados.begin());
    return true;
}
void LerDoPs3(int pagina) {
    if(Modulo() != ModuloAtivo) return;
    Ordenar([pagina]() { Opcoes o; Conversar(PedidoDaPagina(pagina) + (pagina == PagRede ? "!rede\n" : ""), 4, o); });
}
void GravarNoPs3(const std::vector<std::string> &linhas, const std::string &feito, bool religar, const std::string &senha) {
    if(linhas.empty()) return;
    Ordenar([linhas, feito, religar, senha]() {
        std::string p = senha.empty() ? "" : "!senha\t" + senha + "\n";
        for(const std::string &l : linhas) p += l + "\n";
        for(const std::string &l : linhas) p += "?" + l.substr(0, l.find('\t')) + "\n";
        Opcoes o;
        if(!Conversar(p, 5, o)) { AvisarDoPs3("O menu do PS3 não respondeu. Nada foi mudado", true); return; }
        if(ValorDe(o, "=!senha") == "erro") { AvisarDoPs3("Senha errada", true); return; }
        if(Recusou(o)) { AvisarDoPs3("O PS3 não aceitou essa mudança", true); return; }
        if(!religar) { if(!feito.empty()) AvisarDoPs3(feito); return; }
        if(ValorDe(o, "net/enable") == "0") { Opcoes r; Conversar("!desligar\n!rede\n", 10, r); AvisarDoPs3(feito); return; }
        AvisarDoPs3("Conectando");
        Opcoes r;
        if(!Conversar("!ligar\n", 25, r) || ValorDe(r, "!ligar") != "1") { AvisarDoPs3("Gravado. Vale quando o console reiniciar"); return; }
        if(EsperarConexao()) AvisarDoPs3(feito); else AvisarDoPs3("Não conectou. Confira a senha e o roteador", true);
    });
}
void PedirRedes() {
    { Guarda g(*g_t); g_ps3.procurou = false; ++g_ps3.versao; }
    Ordenar([]() { Opcoes o; if(!Conversar("!procurar\n", 25, o)) AvisarDoPs3("Não consegui procurar redes", true); });
}
void TestarInternet() {
    AvisarDoPs3("Testando a conexão");
    Ordenar([]() {
        Opcoes o;
        const bool rede = Conversar("!rede\n", 3, o) && ValorDe(o, "!rede")[0] == '3';
        if(InternetResponde()) AvisarDoPs3("A internet está funcionando");
        else AvisarDoPs3(rede ? "O console está na rede, mas a internet não responde" : "O console não está conectado à rede", true);
    });
}
void PedirFirmware() {
    { Guarda g(*g_t); g_ps3.oficial = g_ps3.pendrive = ""; ++g_ps3.versao; }
    Ordenar([]() {
        const std::string u = FirmwareNoPendrive();
        { Guarda g(*g_t); g_ps3.pendrive = u.empty() ? "?" : u; ++g_ps3.versao; }
        std::string corpo, fim, erro;
        if(!Buscar("http://fus01.ps3.update.playstation.net/update/ps3/list/us/ps3-updatelist.txt", corpo, fim, erro, 64 * 1024)) corpo.clear();
        const std::string v = VersaoNaLista(corpo);
        Guarda g(*g_t);
        g_ps3.oficial = v.empty() ? "?" : v;
        ++g_ps3.versao;
    });
}

void PedirPacotes() { g_procurar = true; }
bool ProcurandoPacotes() { return g_procurar || g_procurando; }
std::vector<PacoteLocal> Pacotes() { Guarda g(*g_t); return g_pacotes; }
bool InstalarPacote(const PacoteLocal &p, std::string &erro) {
    ItemLoja it;
    it.nome = p.nome;
    it.url = p.caminho;
    it.arquivo = p.caminho.substr(p.caminho.rfind('/') + 1);
    it.titulo_id = p.codigo;
    it.tamanho = p.tamanho;
    return Enfileirar(it, erro);
}
void ApagarPacote(const PacoteLocal &p) { Guarda g(*g_t); const Remocao r = {p.caminho, p.nome, false, false}; g_remover.push_back(r); }

u64 LivreNoDisco() { return g_livre; }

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

void PedirAcervo() {
    std::string de = "\n";
    std::vector<Loja> lojas;
    for(const Loja &l : g_config.lojas) if(l.ativa && l.jogos && !CatalogoDescontinuado(l.endereco)) { de += l.endereco + "\n"; lojas.push_back(l); }
    {
        Guarda g(*g_t);
        if(de == g_acervoDe) return;
        g_acervoDe = de;
        g_acervoEstado = EstadoDoAcervo();
        g_acervoEstado.atualizando = true;
        ++g_acervoId;
    }
    CriarTarefa("acervo", [de, lojas]() { LerAcervo(de, lojas); });
}
void IncluirLojasDeArquivo() { CriarTarefa("lojas", ProcurarLojas); }
bool LojasIncluidas(std::string &titulo, std::string &texto) {
    Inclusao r;
    { Guarda g(*g_t); if(!g_inclusao.pronta) return false; r = g_inclusao; g_inclusao = Inclusao(); }
    int novas = 0;
    for(const Loja &l : r.lojas) {
        if(std::any_of(g_config.lojas.begin(), g_config.lojas.end(), [&l](const Loja &x) { return x.endereco == l.endereco; })) continue;
        g_config.lojas.push_back(l);
        ++novas;
    }
    if(novas) SalvarConfig();
    char t[96];
    const int ja = int(r.lojas.size()) - novas;
    snprintf(t, sizeof t, novas == 1 ? "%d loja incluída" : "%d lojas incluídas", novas);
    titulo = r.lojas.empty() ? "Não incluí nenhuma loja" : novas ? t : "Nenhuma loja nova";
    snprintf(t, sizeof t, ja == 1 ? "%d já estava na lista. " : "%d já estavam na lista. ", ja);
    texto = (ja ? t : "") + r.erro;
    return true;
}
bool AcervoMudou(AcervoLido &s, EstadoDoAcervo &e) {
    Guarda g(*g_t);
    if(g_acervoVisto == g_acervoId) return false;
    g_acervoVisto = g_acervoId;
    if(s && s != g_acervo) { g_acervosVelhos.push_back(AcervoLido()); g_acervosVelhos.back().swap(s); }
    s = g_acervo;
    e = g_acervoEstado;
    return true;
}

// --- Ficha da loja oficial e atualizações de um título ---
namespace {
struct Pedido { Pedido() : estado(PedidoEmCurso), quando(0) {} EstadoPedido estado; u64 quando; FichaDaLoja ficha; std::vector<ItemLoja> itens; };
std::map<std::string, Pedido> g_pedidos;   // "f" e os conteúdos, ou "a" e o código
std::vector<std::string> g_aBuscar;        // o último pedido é o primeiro atendido: é o da página aberta
const u64 kDiasDaFicha = 30;

EstadoPedido BuscarFicha(const std::string &conteudos, FichaDaLoja &f) {
    EstadoPedido r = PedidoSemDados;
    FichaDaLoja reserva;  // só tem imagens: o texto é de uma loja do Oriente
    bool guardou = false;
    const auto serve = [&]() {
        if(Oriental(f.descricao)) f.descricao.clear();
        if(Oriental(f.generos)) f.generos.clear();
        if(Oriental(f.editora)) f.editora.clear();
        if(!f.descricao.empty()) return true;
        if(!guardou) { reserva = f; guardou = true; }
        return false;
    };
    CriarPastas(Local("fichas"));
    for(std::size_t i = 0; i < conteudos.size();) {
        const std::size_t fim = std::min(conteudos.size(), conteudos.find('\n', i));
        const std::string c = conteudos.substr(i, fim - i), url = EnderecoDaFicha(c), arq = Local("fichas/") + c + ".json";
        i = fim + 1;
        if(url.empty()) continue;  // também garante que |c| serve de nome de arquivo
        std::string s, x, e;
        const u64 feita = DataDe(arq), agora = Agora();
        const bool vale = feita && agora < feita + kDiasDaFicha * 86400;
        if(vale && LerGravado(arq, s)) { if(LerFicha(s, f)) { if(serve()) return PedidoPronto; continue; } if(s == "nada") continue; }
        int http = 0;
        const bool veio = Buscar(url, s, x, e, 1024 * 1024, &http);
        if(veio && LerFichaDaLoja(s, f)) { GravarArquivo(arq, EscreverFicha(f)); if(serve()) return PedidoPronto; continue; }
        if(veio || http == 404 || http == 410) GravarArquivo(arq, "nada"); else r = PedidoFalhou;
    }
    if(guardou) { f = reserva; return PedidoPronto; }
    f = FichaDaLoja();
    return r;
}
void TarefaPedidos() {
    for(;;) {
        std::string k;
        { Guarda g(*g_t); if(!g_aBuscar.empty()) { k = g_aBuscar.back(); g_aBuscar.pop_back(); } }
        if(k.empty()) { Dormir(50); continue; }
        Pedido p;
        try {
            if(k[0] == 'f') p.estado = BuscarFicha(k.substr(1), p.ficha);
            else {
                std::string s, x, e;
                int http = 0;
                const std::string url = EnderecoDasAtualizacoes(k.substr(1));
                const bool veio = !url.empty() && Buscar(url, s, x, e, 256 * 1024, &http);
                p.estado = veio && LerAtualizacoes(s, k.substr(1), p.itens) && !p.itens.empty() ? PedidoPronto : veio || http == 404 || url.empty() ? PedidoSemDados : PedidoFalhou;
                Registrar("atualizações de %s: %d", k.c_str() + 1, p.estado == PedidoFalhou ? -1 : int(p.itens.size()));
            }
        } catch(const std::bad_alloc &) { p.estado = PedidoFalhou; }
        p.quando = Milis();
        Guarda g(*g_t);
        g_pedidos[k] = p;
    }
}
// Falha da rede vale por um minuto; depois, a página pede de novo.
const Pedido *Pedir_(const std::string &k) {  // com a trava g_t na mão
    static bool viva = false;
    if(!viva) { viva = true; CriarTarefa("fichas", TarefaPedidos); }
    const auto i = g_pedidos.find(k);
    if(i != g_pedidos.end() && (i->second.estado != PedidoFalhou || Milis() < i->second.quando + 60000)) return &i->second;
    if(g_pedidos.size() > 80) for(auto x = g_pedidos.begin(); x != g_pedidos.end();) { if(x->second.estado != PedidoEmCurso) g_pedidos.erase(x++); else ++x; }
    g_aBuscar.push_back(k);
    return &(g_pedidos[k] = Pedido());
}
}
EstadoPedido PedirFicha(const std::string &conteudos, FichaDaLoja &f) {
    if(conteudos.empty()) return PedidoSemDados;
    Guarda g(*g_t);
    const Pedido *p = Pedir_("f" + conteudos);
    if(p->estado == PedidoPronto) f = p->ficha;
    return p->estado;
}
EstadoPedido PedirAtualizacoes(const std::string &codigo, std::vector<ItemLoja> &v) {
    if(EnderecoDasAtualizacoes(codigo).empty()) return PedidoSemDados;
    Guarda g(*g_t);
    const Pedido *p = Pedir_("a" + codigo);
    if(p->estado == PedidoPronto) v = p->itens;
    return p->estado;
}

bool VemJunto(const ItemLoja &it) { return !it.titulo_id.empty() && !it.sha256.empty() && it.tamanho && TamanhoDe(Junto(it)) == it.tamanho; }

bool Enfileirar(const ItemLoja &it, std::string &erro) {
    if(it.url.empty() || it.arquivo.empty() || it.arquivo.find('/') != std::string::npos) { erro = "Este item não tem um arquivo para baixar."; return false; }
    Guarda g(*g_t);
    for(const Transferencia &t : g_fila) if(t.item.url == it.url && t.estado < Concluido) { erro = "Este item já está na fila."; return false; }
    for(std::size_t i = 0; i < g_fila.size(); ++i) if(g_fila[i].item.url == it.url) { g_fila.erase(g_fila.begin() + i); break; }
    Transferencia t;
    t.id = g_proximo++;
    t.item = it;
    t.total = it.tamanho;
    g_fila.push_back(t);
    g_salvar = true;
    return true;
}
bool PrepararWebman(std::string &erro) {
    std::string corpo;
    std::vector<ItemLoja> l;
    const std::string lista = Local("homebrews.json");
    if(!LerArquivo(lista, corpo) || !LerCatalogo(corpo, lista, l, erro)) { erro = "Não achei o instalador do webMAN MOD no pacote do Martini."; return false; }
    for(const ItemLoja &it : l) if(it.titulo_id == kInstaladorDoWebman) return Enfileirar(it, erro);
    erro = "Não achei o instalador do webMAN MOD no pacote do Martini.";
    return false;
}
EstadoItem EstadoDoInstaladorDoWebman(std::string &mensagem) {
    Guarda g(*g_t);
    for(const Transferencia &t : g_fila) if(t.item.titulo_id == kInstaladorDoWebman) { mensagem = t.mensagem; return t.estado; }
    // A fila não guarda o que terminou: o Martini foi fechado entre a extração e a pergunta.
    return Existe(std::string("/dev_hdd0/game/") + kInstaladorDoWebman + "/USRDIR/EBOOT.BIN") ? Concluido : Cancelado;
}
void ApagarInstaladorDoWebman() { CriarTarefa("webman", []() { if(ApagarTudo(std::string("/dev_hdd0/game/") + kInstaladorDoWebman)) PedirVarredura(); }); }
void CancelarItem(int id) {
    Guarda g(*g_t);
    Transferencia *t = PorId(id);
    if(!t) return;
    t->cancelar = true;
    if(t->estado == NaFila || t->estado == ParaInstalar) { t->pronto.clear(); t->estado = Cancelado; t->mensagem = "Cancelado."; g_salvar = g_sobras = true; PararSeguintes(Transferencia(*t)); }
}
void RepetirItem(int id) {
    Guarda g(*g_t);
    Transferencia *t = PorId(id);
    if(t && t->estado > Concluido) { t->cancelar = false; t->estado = NaFila; t->mensagem.clear(); g_salvar = true; }
}
void LimparTerminados() {
    Guarda g(*g_t);
    std::vector<Transferencia> r;
    for(const Transferencia &t : g_fila) if(t.estado < Concluido) r.push_back(t);
    g_fila.swap(r);
    g_salvar = g_sobras = true;
}
std::vector<Transferencia> Fila() { Guarda g(*g_t); return g_fila; }
int EmAndamento() { Guarda g(*g_t); int n = 0; for(const Transferencia &t : g_fila) n += t.estado <= Instalando; return n; }
int Prontos() { Guarda g(*g_t); int n = 0; for(const Transferencia &t : g_fila) n += t.estado == ParaInstalar; return n; }
bool HaProntoNovo() {
    Guarda g(*g_t);
    bool ha = false;
    for(const Transferencia &t : g_fila) { if(t.estado <= Instalando) return false; ha = ha || (t.estado == ParaInstalar && t.oferecer); }
    if(ha) for(Transferencia &t : g_fila) t.oferecer = false;
    return ha;
}
bool EntregaConferida(int &entraram, int &faltaram, int &semCerteza) {
    Guarda g(*g_t);
    for(const Transferencia &t : g_fila) if(t.entregue) return false;  // ainda conferindo
    entraram = g_entraram; faltaram = g_faltaram; semCerteza = g_semCerteza;
    g_entraram = g_faltaram = g_semCerteza = 0;
    return entraram + faltaram + semCerteza > 0;
}
bool InstalarProntos(std::string &erro) {
    std::vector<std::string> l;
    std::vector<int> quais;
    std::size_t letras = 0;
    {
        Guarda g(*g_t);
        for(Transferencia &t : g_fila) if(t.estado == ParaInstalar && (letras += t.pronto.size() + 1) < kMaxListaDeInstalacao) { l.push_back(t.pronto); quais.push_back(t.id); t.entregue = true; t.estado = Instalando; }
    }
    if(l.empty()) { erro = "Nenhum pacote esperando."; return false; }
    // Gravado antes do pedido: ao voltar, é a fila que diz o que conferir.
    SalvarFila();
    if(PedirInstalacao(l)) return true;
    { Guarda g(*g_t); for(int id : quais) if(Transferencia *t = PorId(id)) { t->entregue = false; t->estado = ParaInstalar; } }
    SalvarFila();
    erro = "O módulo do Martini não está rodando. Veja em Ajustes, Jogos.";
    return false;
}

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
    PedirPacotes();
    if(g_config.contarHoras) AnunciarCarga();
    CriarTarefa("modulo", []() {
        std::string erro;
        const bool saiu = SairDoInicio(erro);
        if(saiu || !erro.empty()) { Guarda g(*g_t); g_saiuDoInicio = saiu ? 1 : 2; g_erroDoInicio = erro; }
        if(!g_config.contarHoras) return;
        Dormir(3000);  // com a tela já no ar: se a carga travar o console, dá para ver que foi ela
        LigarModulo();
        MudarVolta(g_config.voltar);
        if(g_config.ventoinha) MudarVentoinha(g_config.ventoinha, g_config.alvo, g_config.fixa);
    });
    CriarTarefa("disco", TarefaDisco);
    CriarTarefa("loja", TarefaLoja);
    CriarTarefa("fila", TarefaFila);
}

}
