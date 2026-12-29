// Catálogos de Ajustes e aba Downloads (fila).
#include "telas.hpp"

#include <algorithm>
#include <cstdio>
#include <map>
#include "../core/formatos.hpp"
#include "../core/texto.hpp"
#include "ajustes.hpp"
#include "../ps3/console.hpp"

namespace martini {
namespace {

Pagina g_pag;
struct Passo { std::string titulo, endereco; };
std::vector<Passo> g_caminho;      // pastas abertas dentro da loja
std::vector<int> g_visiveis;
std::string g_busca, g_categoria, g_lojaAberta;
bool g_temCategorias = false;
int g_lado = 0;                    // 0 lojas, 1 itens
int g_loja = 0, g_item = 0, g_dFoco = 0;
float g_rola = 0, g_dRola = 0;

std::vector<int> Ativas() { std::vector<int> r; for(std::size_t i = 0; i < g_config.lojas.size(); ++i) if(g_config.lojas[i].ativa) r.push_back(int(i)); return r; }

void Filtrar() {
    g_visiveis.clear();
    const std::string b = ParaBusca(g_busca);
    for(std::size_t i = 0; i < g_pag.itens.size(); ++i) {
        const ItemLoja &it = g_pag.itens[i];
        if((g_categoria.empty() || it.categoria == g_categoria) && (b.empty() || ParaBusca(it.nome).find(b) != std::string::npos)) g_visiveis.push_back(int(i));
    }
    g_item = std::min(g_item, std::max(0, int(g_visiveis.size()) - 1));
}
std::map<std::string, int> Categorias() {
    std::map<std::string, int> r;
    for(const ItemLoja &it : g_pag.itens) if(!it.categoria.empty()) ++r[it.categoria];
    return r;
}
void EscolherCategoria() {
    const std::map<std::string, int> c = Categorias();
    if(g_pag.estado != ListaPronta || c.size() < 2) return;
    std::vector<Opcao> op;
    int foco = 0;
    const auto por = [&op](const std::string &nome, int n, const std::string &valor) {
        char t[16];
        snprintf(t, sizeof t, " (%d)", n);
        op.push_back(Opcao{nome + t, [valor]() { g_categoria = valor; g_item = 0; g_rola = 0; Filtrar(); if(!g_visiveis.empty()) g_lado = 1; }, false});
    };
    por("Todas", int(g_pag.itens.size()), "");
    for(const auto &x : c) { if(x.first == g_categoria) foco = int(op.size()); por(x.first, x.second, x.first); }
    AbrirMenu("Categoria", g_caminho.empty() ? "" : g_caminho.back().titulo, op, foco);
}
// A lista guardada dá lugar à nova com a pessoa já andando nela: o foco continua no mesmo item.
void TrocarLista() {
    const std::string antes = g_pag.estado == ListaPronta && g_item < int(g_visiveis.size()) ? g_pag.itens[g_visiveis[g_item]].nome : "";
    if(!PaginaMudou(g_pag) || g_lojaAberta.empty()) return;
    g_temCategorias = Categorias().size() > 1;
    if(g_pag.estado == ListaPronta && !g_categoria.empty() && !Categorias().count(g_categoria)) g_categoria.clear();
    Filtrar();
    if(!antes.empty()) for(std::size_t i = 0; i < g_visiveis.size(); ++i) if(g_pag.itens[g_visiveis[i]].nome == antes) { g_item = int(i); break; }
    if(g_visiveis.empty() && g_lado == 1 && g_pag.estado != ListaCarregando) g_lado = 0;
}
void AbrirLoja(const Loja &l) {
    g_lojaAberta = l.endereco;
    g_caminho.assign(1, Passo{l.nome, l.endereco});
    g_busca.clear();
    g_categoria.clear();
    g_item = 0;
    AbrirPagina(l.nome, l.endereco);
}
void Recarregar() { if(!g_caminho.empty()) AbrirPagina(g_caminho.back().titulo, g_caminho.back().endereco); }

// Só compara versões no formato do PS3 (01.00). Outro formato não vira "atualização" por engano.
bool TemAtualizacao(const std::string &loja, const std::string &aqui) {
    const auto ok = [](const std::string &v) { return v.size() == 5 && v[2] == '.' && v.find_first_not_of("0123456789.") == std::string::npos; };
    return ok(loja) && ok(aqui) && loja > aqui;
}

std::string Rotulo(const ItemLoja &it) {
    std::string r = it.pasta ? "Pasta" : Extensao(it.arquivo);
    if(!it.pasta) for(char &c : r) if(c >= 'a' && c <= 'z') c -= 32;
    return r.size() > 5 ? "" : r;
}
void MiniaturaDoItem(const ItemLoja &it, float x, float y, float w, float h, float a) { Miniatura(Pedir(CapaDe(it)), it.nome, Rotulo(it), x, y, w, h, a); }

}
const char *NomeDoEstado(EstadoItem e) {
    static const char *n[] = {"Na fila", "Baixando", "Instalando", "Pronto para instalar", "Concluído", "Falhou", "Cancelado"};
    return n[e];
}
void OferecerInstalacao() {
    const int n = Prontos(), falta = EmAndamento();
    if(!n) return;
    char t[48];
    snprintf(t, sizeof t, n == 1 ? "Instalar agora" : "Instalar os %d agora", n);
    std::vector<Opcao> op;
    op.push_back(Opcao{t, []() {
        std::string e;
        if(!PodeFechar()) return;
        if(InstalarProntos(e)) g.sair = true; else Recado(e, true);
    }, false});
    op.push_back(Opcao{"Depois", std::function<void()>(), false});
    AbrirMenu(n == 1 ? "Download pronto para instalar" : "Downloads prontos para instalar", std::string(VoltaTravou() ? "O Martini fecha e o PS3 instala. Depois, abra o Martini de novo. Assim" : "O Martini fecha, o PS3 instala e o Martini volta. Assim") + std::string(" o jogo também aparece no menu do PS3. ") +
              (falta ? "O que ainda está baixando continua de onde parou." : n == 1 ? "Se escolher depois, ele espera em Downloads." : "Se escolher depois, eles esperam em Downloads."), op);
}

namespace {
void PorNaFila(const ItemLoja &it) {
    std::string e;
    if(Enfileirar(it, e)) Recado(it.nome + " entrou na fila");
    else Recado(e, true);
}
}
void PedirDownload(const ItemLoja &it) {
    for(const Transferencia &t : Fila()) if(t.item.url == it.url && t.estado == ParaInstalar) { OferecerInstalacao(); return; }
    std::string aviso;
    const bool daStore = (it.tipo == ItemJogo || it.tipo == ItemDlc) && CodigoDeJogo(it.titulo_id) && !it.conteudo.empty() && it.url.find(".playstation.net/") != std::string::npos;
    if(MexeNoSistema(it)) aviso = "Este pacote pode trocar arquivos do sistema do PS3. Na versão de firmware errada, o console pode parar de ligar. Confira antes na página do autor.";
    else if(it.soCfw && !VersaoDoHen().empty()) aviso = "A loja diz que este é só para CFW. Neste console, com HEN, ele pode não abrir.";
    else if(daStore && !LicencaNoConsole(it.conteudo)) aviso = "Este é da PlayStation Store. Se for pago, o PS3 só abre com a licença da conta que o comprou, e ela não está neste console. O Martini não fornece licenças.";
    if(aviso.empty()) { PorNaFila(it); return; }
    std::vector<Opcao> op;
    op.push_back(Opcao{"Não instalar", std::function<void()>(), false});
    op.push_back(Opcao{"Instalar assim mesmo", [it]() { PorNaFila(it); }, true});
    AbrirMenu("Instalar " + it.nome + "?", aviso, op);
}

namespace {
void DigitarLoja() {
    std::string e = "https://";
    if(!Teclado("Endereço da loja, ou caminho de um arquivo", e, true) || e.empty() || e == "https://") return;
    if(e[0] != '/' && !EhHttp(e)) e = "https://" + e;
    if(CatalogoDescontinuado(e)) { Recado("Este catálogo foi descontinuado.", true); return; }
    for(const Loja &l : g_config.lojas) if(l.endereco == e) { Recado("Esta loja já está na lista", true); return; }
    std::string n = EhHttp(e) ? ServidorDe(e) : TituloDoArquivo(NomeSeguro(e));
    Teclado("Nome da loja", n);
    Loja l;
    l.endereco = e;
    l.nome = n.empty() ? "Loja" : n;
    l.jogos = true;  // inclui a loja em Jogos e Homebrews
    g_config.lojas.push_back(l);
    SalvarConfig();
    g_loja = int(Ativas().size()) - 1;
    g_lado = 0;
    AbrirCatalogosNosAjustes();
    AbrirLoja(l);
}
}
void AdicionarLoja() {
    std::vector<Opcao> op;
    op.push_back(Opcao{"Digitar o endereço", DigitarLoja, false});
    op.push_back(Opcao{"Ler o lojas.json de um pendrive", []() { Recado("Procurando o arquivo"); IncluirLojasDeArquivo(); }, false});
    AbrirMenu("Adicionar loja", "Uma loja é uma lista de arquivos, na internet ou no console. Use as que você tem o direito de usar.", op);
}

u32 PosicaoDaLoja() { return Juntar(Juntar(Juntar(g_lado, g_loja), Juntar(g_item, u32(g_caminho.size()))), u32(g_busca.size() * 64 + g_categoria.size())); }
u32 PosicaoDosDownloads() { return g_dFoco; }
void TratarLoja(u32 b) {
    const std::vector<int> at = Ativas();
    const int n = int(g_visiveis.size());
    if(g_lado == 0) {
        if(b & BO) { FecharCatalogosNosAjustes(); return; }
        if(b & BCima) { if(g_loja > 0) --g_loja; else { SubirAoTopo(); return; } }
        if((b & BBaixo) && g_loja < int(at.size())) ++g_loja;  // a última posição é "Adicionar loja"
        if((b & BX) && g_loja == int(at.size())) { AdicionarLoja(); return; }
        if((b & (BCima | BBaixo | BX)) && g_loja < int(at.size()) && g_config.lojas[at[g_loja]].endereco != g_lojaAberta) AbrirLoja(g_config.lojas[at[g_loja]]);
        else if((b & (BDir | BX)) && g_loja < int(at.size()) && n) g_lado = 1;
    } else {
        if(b & BCima) { if(g_item > 0) --g_item; else SubirAoTopo(); }
        if((b & BBaixo) && g_item + 1 < n) ++g_item;
        if(b & BL1) g_item = std::max(0, g_item - 5);
        if(b & BR1) g_item = std::max(0, std::min(n - 1, g_item + 5));
        if(b & BEsq) g_lado = 0;
        if(b & BO) {
            if(!g_busca.empty()) { g_busca.clear(); Filtrar(); }
            else if(!g_categoria.empty()) { g_categoria.clear(); g_item = 0; Filtrar(); }
            else if(g_caminho.size() > 1) { g_caminho.pop_back(); g_item = 0; Recarregar(); }
            else g_lado = 0;
            return;
        }
        if((b & BX) && g_item < n) {
            const int k = g_visiveis[g_item];
            const ItemLoja it = g_pag.itens[k];
            if(it.pasta) { g_caminho.push_back(Passo{it.nome, it.url}); g_busca.clear(); g_categoria.clear(); g_item = 0; Recarregar(); }
            else AbrirTitulo(it);
            return;
        }
    }
    if(b & BQuadrado) { Recado("Atualizando a lista"); Recarregar(); }
    if(b & BTriangulo) { EscolherCategoria(); return; }
    if((b & BSelect) && g_pag.estado == ListaPronta && Teclado("Buscar nesta loja", g_busca)) { g_item = 0; Filtrar(); if(!g_visiveis.empty()) g_lado = 1; }
}

void DesenharLoja(float dt) {
    const std::vector<int> at = Ativas();
    g_loja = std::min(g_loja, int(at.size()));
    // A loja aberta pode ter sido removida, desativada ou mudado de endereço nos Ajustes.
    if(!g_lojaAberta.empty() && std::none_of(at.begin(), at.end(), [](int i) { return g_config.lojas[i].endereco == g_lojaAberta; })) {
        g_pag = Pagina();
        g_visiveis.clear();
        g_caminho.clear();
        g_lojaAberta.clear();
        g_busca.clear();
        g_categoria.clear();
        g_temCategorias = false;
        g_lado = g_loja = g_item = 0;
    }
    if(g_lojaAberta.empty() && !at.empty()) AbrirLoja(g_config.lojas[at[0]]);
    TrocarLista();

    const float gx = 341, gy = 156, passo = 82, gw = 1280 - kMargem - gx;
    const int n = int(g_visiveis.size());
    if(g_pag.estado == ListaCarregando) { Girador(gx + gw / 2, 330, g.tempo); }
    else if(g_pag.estado == ListaErro) Vazio("Esta loja não abriu", g_pag.erro + "\nAperte quadrado para tentar de novo.", gx + gw / 2, 280);
    else if(at.empty()) Vazio("Nenhuma loja ainda", "Adicione o endereço de uma lista de arquivos,\nou um arquivo de lista que está no console.", gx + gw / 2, 280);
    else if(n == 0 && g_pag.estado == ListaPronta) Vazio("Nenhum resultado", "Aperte SELECT para buscar outra coisa.", gx + gw / 2, 280);
    const float alvo = std::max(0.0f, std::min((g_item - 2) * passo, n * passo - 460));
    g_rola = Aproximar(g_rola, alvo, dt, 15);
    const std::vector<Transferencia> fila = Fila();
    for(int k = std::max(0, int(g_rola / passo) - 1); g_pag.estado == ListaPronta && k < n; ++k) {
        const float y = gy + k * passo - g_rola;
        if(y > 720) break;
        const ItemLoja &it = g_pag.itens[g_visiveis[k]];
        const std::string aqui = VersaoAqui(it.titulo_id);
        const bool f = g_lado == 1 && k == g_item;
        const float a = y < gy ? std::max(0.0f, 1 - (gy - y) / 60) : 1;
        LinhaDeVidro(gx, y, gw, 74, 14, f, a);
        MiniaturaDoItem(it, gx + 9, y + 9, 56, 56, a);

        std::string est;
        u32 cor = kTexto2;
        for(const Transferencia &t : fila) if(t.item.url == it.url && t.estado < Concluido) {
            est = NomeDoEstado(t.estado);
            cor = kOliva;
            if((t.estado == Baixando || t.estado == Instalando) && t.total) { char p[8]; snprintf(p, sizeof p, " %d%%", int(t.feito * 100 / t.total)); est += p; }
        }
        if(est.empty() && !aqui.empty()) { est = TemAtualizacao(it.versaoApp.empty() ? it.versao : it.versaoApp, aqui) ? "Atualização" : "Instalado"; if(est != "Instalado") cor = kOliva; }
        const float we = est.empty() ? 0 : LarguraTexto(FPequena, est) + 20;
        if(we > 0) Texto(FPequena, gx + gw - we, y + 25, est, ComAlfa(cor, a));
        Texto(FCorpo, gx + 80, y + 9, it.nome, ComAlfa(kTexto, a), gw - 100 - we);
        std::string sub;
        if(!it.versao.empty()) sub = "v" + it.versao + "   ";
        if(it.tamanho) sub += TamanhoLegivel(it.tamanho) + "   ";
        const std::string resumo = ResumoDe(it.titulo_id);
        sub += !resumo.empty() ? resumo : it.categoria.empty() ? it.descricao : it.categoria + (it.descricao.empty() ? "" : "   " + it.descricao);
        Texto(FPequena, gx + 80, y + 40, sub, ComAlfa(kTexto2, a), gw - 100 - we);
    }

    if(g_lado == 1 && g_item < n && !g_pag.itens[g_visiveis[g_item]].pasta) Iluminar(CapaDe(g_pag.itens[g_visiveis[g_item]]));
    Texto(FTitulo, kMargem, 92, "Lojas", kTexto);
    std::string cab;
    for(std::size_t i = 0; i < g_caminho.size(); ++i) cab += (i ? " / " : "") + g_caminho[i].titulo;
    if(!g_categoria.empty()) cab += " / " + g_categoria;
    if(!g_busca.empty()) cab = "Busca: " + g_busca;
    const float wt = Texto(FMedia, gx, 98, cab, kTexto, 640);
    if(g_pag.estado == ListaPronta) { char t[64]; snprintf(t, sizeof t, n == 1 ? "%d item%s" : "%d itens%s", n, g_pag.atualizando ? "   atualizando" : g_pag.guardada ? "   sem internet, lista guardada" : ""); Texto(FPequena, gx + wt + 14, 106, t, kTexto2); }
    for(int i = 0; i <= int(at.size()); ++i) {
        const bool loja = i < int(at.size());
        ItemLateral(loja ? SLoja : SMais, loja ? g_config.lojas[at[i]].nome : "Adicionar loja", "", 156 + i * 50, loja && g_config.lojas[at[i]].endereco == g_lojaAberta, g_lado == 0 && i == g_loja);
    }
    Rodape();
    std::vector<Dica> d = {{BX, g_lado ? "Ver" : "Abrir"}, {BQuadrado, "Atualizar"}, {BSelect, "Buscar"}};
    if(g_temCategorias) d.push_back(Dica{BTriangulo, "Categoria"});
    d.push_back(Dica{BO, "Voltar"});
    Dicas(d);
}

void TratarDownloads(u32 b) {
    const std::vector<Transferencia> f = Fila();
    const int n = int(f.size());
    if(b & BCima) { if(g_dFoco > 0) --g_dFoco; else SubirAoTopo(); }
    if((b & BBaixo) && g_dFoco + 1 < n) ++g_dFoco;
    if(b & BQuadrado) { LimparTerminados(); g_dFoco = 0; return; }
    if(!(b & BX) || g_dFoco >= n) return;
    const Transferencia t = f[g_dFoco];
    if(t.estado == ParaInstalar) {
        std::vector<Opcao> op;
        op.push_back(Opcao{"Instalar", OferecerInstalacao, false});
        op.push_back(Opcao{"Fechar", std::function<void()>(), false});
        op.push_back(Opcao{"Apagar o que foi baixado", [t]() { CancelarItem(t.id); }, true});
        AbrirMenu(t.item.nome, "Já foi baixado e espera a instalação.", op);
    } else if(t.estado <= Instalando) {
        std::vector<Opcao> op;
        op.push_back(Opcao{"Continuar baixando", std::function<void()>(), false});
        op.push_back(Opcao{"Cancelar", [t]() { CancelarItem(t.id); }, true});
        AbrirMenu("Cancelar " + t.item.nome + "?", t.estado == Instalando ? "O pacote baixado é apagado. O que já estava instalado não muda." : "O que já foi baixado é apagado.", op);
    } else if(t.estado == Concluido) {
        const Jogo *p = JogoPeloCodigo(t.titulo);
        if(p) Abrir(Jogo(*p));
    } else RepetirItem(t.id);
}

void DesenharDownloads(float dt) {
    const std::vector<Transferencia> f = Fila();
    const int n = int(f.size());
    g_dFoco = std::min(g_dFoco, std::max(0, n - 1));
    if(!n) Vazio("Nenhum download", "O que você baixar pela Loja aparece aqui.", 640, 290);
    const float gy = 160, passo = 104, gw = 1280 - 2 * kMargem;
    g_dRola = Aproximar(g_dRola, std::max(0.0f, std::min((g_dFoco - 2) * passo, n * passo - 470)), dt, 15);
    for(int k = 0; k < n; ++k) {
        const Transferencia &t = f[k];
        const float x = kMargem, y = gy + k * passo - g_dRola;
        if(y < 0 || y > 720) continue;
        const bool foco = k == g_dFoco, anda = t.estado == Baixando || t.estado == Instalando;
        const float a = y < gy ? std::max(0.0f, 1 - (gy - y) / 60) : 1;
        LinhaDeVidro(x, y, gw, 94, 14, foco, a);
        ItemLoja it = t.item;
        if(!t.titulo.empty()) it.titulo_id = t.titulo;
        MiniaturaDoItem(it, x + 14, y + 13, 68, 68, a);
        const std::string e = NomeDoEstado(t.estado);
        const u32 cor = t.estado == Falhou ? kErro : t.estado == Concluido || t.estado == ParaInstalar || anda ? kOliva : kTexto2;
        const float we = LarguraTexto(FBotao, e);
        Texto(FBotao, x + gw - 22 - we, y + 14, e, ComAlfa(cor, a));
        Texto(FCorpo, x + 102, y + 14, t.item.nome, ComAlfa(kTexto, a), gw - 156 - we);
        std::string s = t.mensagem;
        if(anda) {
            s = TamanhoLegivel(t.feito) + (t.total ? " de " + TamanhoLegivel(t.total) : "");
            if(t.velocidade) {
                s += "   " + TamanhoLegivel(t.velocidade) + "/s";
                if(t.total > t.feito) s += "   faltam " + DuracaoLegivel(u32((t.total - t.feito) / t.velocidade) + 1);
            }
            Barra(x + 102, y + 76, gw - 124, t.total ? float(double(t.feito) / t.total) : 0, kOliva);
        } else if(t.estado == NaFila) s = t.item.tamanho ? TamanhoLegivel(t.item.tamanho) : "Aguardando a vez";
        else if(t.estado == ParaInstalar) s = (t.item.tamanho ? TamanhoLegivel(t.item.tamanho) + "   " : "") + "Baixado. Aperte X para instalar pelo PS3.";
        Texto(FPequena, x + 102, y + 45, s, ComAlfa(kTexto2, a), gw - 124);
    }
    Texto(FTitulo, kMargem, 92, "Downloads", kTexto);
    Rodape();
    if(n) {
        const Transferencia &t = f[g_dFoco];
        std::vector<Dica> d;
        if(t.estado != Concluido || JogoPeloCodigo(t.titulo)) d.push_back(Dica{BX, t.estado == ParaInstalar ? "Instalar" : t.estado <= Instalando ? "Cancelar" : t.estado == Concluido ? "Abrir" : "Tentar de novo"});
        if(EmAndamento() + Prontos() < n) d.push_back(Dica{BQuadrado, "Limpar terminados"});
        Dicas(d);
    }
}

}
