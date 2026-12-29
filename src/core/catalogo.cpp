#include "catalogo.hpp"

#include <algorithm>
#include <cstdlib>
#include <map>
#include "json.hpp"
#include "texto.hpp"

namespace martini {
namespace {

std::string Sha256Valido(const std::string &s) {  // formato errado é ignorado: recusaria todo download
    const std::string m = Minusculas(Aparar(s));
    return m.size() == 64 && m.find_first_not_of("0123456789abcdef") == std::string::npos ? m : std::string();
}

std::string SistemaValido(const std::string &s) {
    const std::string m = Minusculas(s);
    if(m == "ps1" || m == "psx" || m == "psone") return "PS1";
    if(m == "ps2" || m == "ps3" || m == "psp") return m == "ps2" ? "PS2" : m == "ps3" ? "PS3" : "PSP";
    return "";
}

// Os catálogos conhecidos dão às mesmas prateleiras nomes diferentes, e em inglês.
std::string Categoria(const std::string &s) {
    static const char *nomes[][2] = {{"games", "Jogos"}, {"emulators", "Emuladores"}, {"retro", "Emuladores"}, {"utilities", "Utilitários"}, {"tools", "Utilitários"},
        {"media", "Vídeo e música"}, {"system", "Sistema"}, {"other", "Outros"}};
    const std::string m = Minusculas(s);
    for(const auto &n : nomes) if(m == n[0]) return n[1];
    return s;
}

std::string Primeiro(const Json &j, const char *a, const char *b, const char *c = "") {
    std::string s = j[a].Str();
    if(s.empty()) s = j[b].Str();
    if(s.empty()) s = j[c].Str();
    return Aparar(s);
}

// Numa lista que está no console, a imagem é um arquivo ao lado dela.
std::string ImagemDe(const std::string &s, const std::string &base) {
    if(base.empty() || base[0] != '/' || EhHttp(s)) return ResolverUrl(s, base);
    return s.empty() || s[0] == '/' || s.find("..") != std::string::npos ? std::string() : base.substr(0, base.rfind('/') + 1) + s;
}

void Completar(ItemLoja &it, const std::string &url, const std::string &base) {
    it.arquivo = NomeDoArquivo(url);
    it.url = ResolverUrl(url, base);
    if(it.arquivo.empty() && !it.nome.empty()) it.arquivo = NomeSeguro(it.nome + ".pkg");
    if(it.nome.empty()) it.nome = it.pasta ? Aparar(DecodificarUrl(url)) : TituloDoArquivo(it.arquivo);
}

const std::size_t kMaximo = 20000;  // itens por lista: mais que isso não cabe na memória do PS3

void Item(const Json &j, bool pasta, const std::string &base, std::vector<ItemLoja> &saida, const std::string &chave = "") {
    ItemLoja it;
    it.pasta = pasta;
    std::string url;
    if(j.EhTexto()) url = j.Str();
    else {
        const Json &pacote = j["package"], &midia = j["media"];
        const bool dentro = pacote.EhObjeto();
        url = !chave.empty() ? chave : dentro ? pacote["url"].Str() : Primeiro(j, "url", "link");
        it.nome = Primeiro(j, "name", "title", "nome");
        it.versao = Primeiro(j, "version", "versao");
        it.descricao = Primeiro(j, "description", "descricao");
        it.autor = Primeiro(j, "author", "publisher", "autor");
        if(it.autor.empty()) it.autor = Aparar(j["developer"].Str());
        it.categoria = Categoria(chave.empty() ? Primeiro(j, "category", "genre", "categoria") : Primeiro(j, "homebrew_category", "category"));
        it.titulo_id = dentro ? pacote["titleId"].Str() : Primeiro(j, "title_id", "titleid", "id");
        it.versaoApp = dentro ? pacote["appVer"].Str() : j["app_ver"].Str();
        it.sha256 = Sha256Valido(dentro ? pacote["sha256"].Str() : Primeiro(j, "sha256", "checksum"));
        it.sistema = SistemaValido(Primeiro(j, "system", "platform", "sistema"));
        it.tamanho = j["size"].Num();
        if(!it.tamanho && j["sizeMB"].Real() > 0 && j["sizeMB"].Real() < 1e6) it.tamanho = std::uint64_t(j["sizeMB"].Real() * 1048576);
        it.downloads = std::uint32_t(std::min<std::uint64_t>(j["downloads"].Num(), 0xFFFFFFFF));
        it.data = Primeiro(j, "date", "release_date", "updated");
        if(it.data.size() != 10 || it.data[4] != '-') it.data.clear();
        for(const Json &x : j["tags"].Itens()) it.etiquetas += (it.etiquetas.empty() ? "," : "") + Minusculas(x.Str()) + ",";
        const std::vector<Json> &serve = j["compat"].Itens();
        it.soCfw = !serve.empty() && std::none_of(serve.begin(), serve.end(), [](const Json &x) { return x.Str() == "HEN"; });
        std::string ic = Primeiro(j, "icon", "iconUrl", "icone"), fu = Primeiro(j, "banner", "background", "fundo");
        if(ic.empty()) ic = midia.EhObjeto() ? midia["cover"].Str() : j["cover_url"].Str();
        if(fu.empty()) fu = midia["banner"].Str();
        if(!ic.empty()) it.icone = ImagemDe(ic, base);
        if(!fu.empty()) it.fundo = ImagemDe(fu, base);
        if(it.titulo_id.size() > 9) it.titulo_id = TituloDoConteudo(it.titulo_id);
    }
    Completar(it, url, base);
    if(!it.url.empty() && (pasta || !it.arquivo.empty()) && saida.size() < kMaximo) saida.push_back(it);
}

// Uma linha com aspas opcionais: a,"b, com vírgula",c
std::vector<std::string> Colunas(const std::string &l, char sep) {
    std::vector<std::string> r(1);
    bool aspas = false, inicio = true;
    for(std::size_t i = 0; i < l.size(); ++i) {
        if(l[i] == '"' && aspas) { if(i + 1 < l.size() && l[i + 1] == '"') { r.back() += '"'; ++i; } else aspas = false; }
        else if(l[i] == '"' && inicio) { aspas = true; inicio = false; }
        else if(l[i] == sep && !aspas) { r.push_back(""); inicio = true; }
        else { r.back() += l[i]; inicio = false; }
    }
    return r;
}

bool CabecalhoNps(const std::vector<std::string> &c, std::map<std::string, std::size_t> &campos) {
    campos.clear();
    for(std::size_t k = 0; k < c.size(); ++k) campos[Minusculas(Aparar(c[k]))] = k;
    return campos.count("title id") && campos.count("name") && campos.count("pkg direct link");
}

// Mantém as aspas originais: tirar uma coluna não deve alterar o texto das outras.
bool ColunasBrutasTsv(const std::string &l, std::vector<std::string> &c) {
    c.clear();
    bool aspas = false;
    std::size_t inicio = 0;
    for(std::size_t i = 0; i < l.size(); ++i) {
        if(l[i] == '"' && aspas) { if(i + 1 < l.size() && l[i + 1] == '"') ++i; else aspas = false; }
        else if(l[i] == '"' && i == inicio) aspas = true;
        else if(l[i] == '\t' && !aspas) { c.push_back(l.substr(inicio, i - inicio)); inicio = i + 1; }
    }
    c.push_back(l.substr(inicio));
    return !aspas;
}

std::uint64_t TamanhoDecimal(const std::string &s) {
    std::uint64_t n = 0;
    for(char c : s) {
        if(c < '0' || c > '9' || n > (std::uint64_t(-1) - (c - '0')) / 10) return 0;
        n = n * 10 + (c - '0');
    }
    return n;
}

std::string DataNps(const std::string &s) {
    if((s.size() != 10 && s.size() != 19) || s[4] != '-' || s[7] != '-') return "";
    for(std::size_t i = 0; i < 10; ++i) if(i != 4 && i != 7 && (s[i] < '0' || s[i] > '9')) return "";
    if(s.size() == 19) {
        if((s[10] != ' ' && s[10] != 'T') || s[13] != ':' || s[16] != ':') return "";
        for(std::size_t i = 11; i < 19; ++i) if(i != 13 && i != 16 && (s[i] < '0' || s[i] > '9')) return "";
        if(std::atoi(s.substr(11, 2).c_str()) > 23 || std::atoi(s.substr(14, 2).c_str()) > 59 || std::atoi(s.substr(17, 2).c_str()) > 59) return "";
    }
    const int ano = std::atoi(s.substr(0, 4).c_str()), mes = std::atoi(s.substr(5, 2).c_str()), dia = std::atoi(s.substr(8, 2).c_str());
    static const int dias[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if(!ano || mes < 1 || mes > 12) return "";
    const int maximo = dias[mes - 1] + (mes == 2 && ano % 4 == 0 && (ano % 100 != 0 || ano % 400 == 0));
    return dia >= 1 && dia <= maximo ? s.substr(0, 10) : std::string();
}

std::string ColunaNps(const std::vector<std::string> &c, const std::map<std::string, std::size_t> &campos, const char *nome) {
    const auto p = campos.find(nome);
    return p != campos.end() && p->second < c.size() ? Aparar(c[p->second]) : std::string();
}

bool LerTexto(const std::string &corpo, const std::string &base, std::vector<ItemLoja> &saida) {
    std::map<std::string, std::size_t> camposNps;
    const std::string arquivo = Minusculas(NomeDoArquivo(base));
    const bool jogosPs3 = arquivo == "ps3_games.tsv" || arquivo == "nps-jogos.tsv";
    for(std::size_t i = corpo.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0; i < corpo.size() && saida.size() < kMaximo;) {
        std::size_t f = corpo.find('\n', i);
        if(f == std::string::npos) f = corpo.size();
        std::string l = corpo.substr(i, f - i);
        if(!l.empty() && l.back() == '\r') l.pop_back();
        i = f + 1;
        const std::string aparada = Aparar(l);
        if(aparada.empty() || aparada[0] == '#') continue;
        const bool tsv = l.find('\t') != std::string::npos;
        if(camposNps.empty() && EhHttp(aparada) && !tsv) { Item(Json(aparada), false, base, saida); continue; }
        const std::vector<std::string> c = Colunas(tsv ? l : aparada, tsv ? '\t' : ',');
        if(camposNps.empty() && tsv) {
            std::map<std::string, std::size_t> cabecalho;
            if(CabecalhoNps(c, cabecalho)) { camposNps.swap(cabecalho); continue; }
        }
        if(!camposNps.empty()) {
            const std::string url = ColunaNps(c, camposNps, "pkg direct link");
            if(!EhHttp(url) || ServidorDe(url).empty()) continue;
            ItemLoja it;
            it.nome = ColunaNps(c, camposNps, "name");
            it.titulo_id = TituloDoConteudo(ColunaNps(c, camposNps, "title id"));
            if(it.titulo_id.empty()) it.titulo_id = TituloDoConteudo(ColunaNps(c, camposNps, "content id"));
            it.tamanho = TamanhoDecimal(ColunaNps(c, camposNps, "file size"));
            it.sha256 = Sha256Valido(ColunaNps(c, camposNps, "sha256"));
            it.data = DataNps(ColunaNps(c, camposNps, "last modification date"));
            if(jogosPs3) { it.categoria = "Jogos"; it.sistema = "PS3"; }
            // As colunas RAP e Download .RAP file não participam do item.
            Completar(it, url, base);
            if(!it.url.empty() && !it.arquivo.empty()) saida.push_back(it);
            continue;
        }
        if(c.size() < 6 || !EhHttp(Aparar(c[5]))) continue;
        ItemLoja it;
        it.titulo_id = TituloDoConteudo(c[0]);
        it.nome = Aparar(c[2]);
        it.descricao = Aparar(c[3]);
        if(c.size() > 6) it.tamanho = strtoull(c[6].c_str(), 0, 10);
        if(c.size() > 7) it.sha256 = Sha256Valido(c[7]);
        Completar(it, Aparar(c[5]), base);
        if(!it.url.empty() && !it.arquivo.empty()) saida.push_back(it);
    }
    return !saida.empty();
}

bool PelaPasta(const ItemLoja &a, const ItemLoja &b) {
    if(a.pasta != b.pasta) return a.pasta;
    return ParaBusca(a.nome) < ParaBusca(b.nome);
}

}

namespace {
struct Classe { char aba; std::string genero, nome; };

std::map<std::string, Classe> LerTabela(const std::string &t) {
    std::map<std::string, Classe> r;
    for(std::size_t i = 0; i < t.size();) {
        std::size_t f = t.find('\n', i);
        if(f == std::string::npos) f = t.size();
        const std::vector<std::string> c = Colunas(Aparar(t.substr(i, f - i)), '\t');
        i = f + 1;
        if(c.size() < 4 || c[0].empty() || c[0][0] == '#' || c[1].size() != 1) continue;
        const Classe k = {c[1][0], c[2], c[3]};
        r[c[0]] = k;
    }
    return r;
}

bool EhJogo(const ItemLoja &it) { return it.categoria == "Ports" || it.categoria.compare(0, 5, "Jogos") == 0; }

void Classificar(ItemLoja &it) {
    static const char *generos[][2] = {{"racing", "Corrida"}, {"fighting", "Luta"}, {"platform", "Plataforma"}, {"strategy", "Estratégia"}, {"rpg", "RPG"}, {"horror", "Terror"},
        {"puzzle", "Quebra-cabeça"}, {"rhythm", "Música"}, {"music", "Música"}, {"table game", "Tabuleiro"}, {"shooter", "Tiro"}, {"adventure", "Aventura"}, {"action", "Ação"}, {"arcade", "Arcade"}};
    const auto tem = [&it](const std::string &e) { return it.etiquetas.find("," + e + ",") != std::string::npos; };
    it.genero = "Outros";
    for(const auto &g : generos) if(tem(g[0])) { it.genero = g[1]; break; }
    const std::string d = ParaBusca(it.descricao + " " + it.nome);
    it.portado = it.categoria == "Ports" || tem("port") || tem("source port");
    for(const char *s : {"own copy", "own game data", "source port", "port of", "native port"}) it.portado = it.portado || d.find(s) != std::string::npos;
}
}

std::vector<ItemLoja> MontarAcervo(const std::vector<std::vector<ItemLoja> > &listas, const std::string &tabela) {
    const std::map<std::string, Classe> t = LerTabela(tabela);
    std::vector<ItemLoja> r;
    std::map<std::string, std::size_t> onde;
    for(const std::vector<ItemLoja> &l : listas) for(const ItemLoja &it : l) {
        if(it.pasta || !EhJogo(it)) continue;
        const std::string chave = it.titulo_id.empty() ? "?" + it.nome : it.titulo_id;
        const auto k = t.find(chave);
        if(k != t.end() && k->second.aba == '-') continue;
        const auto o = onde.find(chave);
        if(o == onde.end()) {
            onde[chave] = r.size();
            r.push_back(it);
            ItemLoja &n = r.back();
            Classificar(n);
            if(k != t.end()) { n.genero = k->second.genero; n.nome = k->second.nome; n.portado = k->second.aba == 'P'; }
            continue;
        }
        ItemLoja &n = r[o->second];
        if(it.data > n.data) {
            n.url = it.url; n.arquivo = it.arquivo; n.versao = it.versao; n.versaoApp = it.versaoApp;
            n.sha256 = it.sha256; n.tamanho = it.tamanho; n.data = it.data; n.soCfw = it.soCfw;
        }
        if(n.descricao.empty()) n.descricao = it.descricao;
        if(n.icone.empty()) n.icone = it.icone;
        if(n.fundo.empty()) n.fundo = it.fundo;
        if(!n.nota) n.nota = it.nota;
        n.downloads = std::max(n.downloads, it.downloads);
    }
    return r;
}

void Ordenar(std::vector<int> &q, const std::vector<ItemLoja> &a, int ordem) {
    std::stable_sort(q.begin(), q.end(), [&a, ordem](int i, int j) {
        const ItemLoja &x = a[i], &y = a[j];
        if(ordem == MelhorNota && x.nota != y.nota) return x.nota > y.nota;
        if(ordem == PiorNota && x.nota != y.nota) return x.nota && (!y.nota || x.nota < y.nota);
        if(ordem <= MaisBaixados && x.downloads != y.downloads) return x.downloads > y.downloads;
        if(ordem == MenosBaixados && x.downloads != y.downloads) return x.downloads && (!y.downloads || x.downloads < y.downloads);
        if(ordem == Novidades && x.data != y.data) return x.data > y.data;
        if(ordem == Menores && x.tamanho != y.tamanho) return x.tamanho && (!y.tamanho || x.tamanho < y.tamanho);
        if(ordem == Maiores && x.tamanho != y.tamanho) return x.tamanho > y.tamanho;
        return ParaBusca(x.nome) < ParaBusca(y.nome);
    });
}

bool CasaBusca(const ItemLoja &it, const std::string &busca) {
    const std::string onde = ParaBusca(it.nome + " " + it.autor + " " + it.genero + " " + it.descricao), b = ParaBusca(busca);
    for(std::size_t i = 0; i < b.size();) {
        const std::size_t f = std::min(b.size(), b.find(' ', i));
        if(f > i && onde.find(b.substr(i, f - i)) == std::string::npos) return false;
        i = f + 1;
    }
    return true;
}

std::string PastaDoItem(const ItemLoja &it) {
    const std::string x = Extensao(it.arquivo);
    const bool disco = x == "iso" || x == "bin" || x == "cue" || x == "img" || x == "zip";
    if(disco && it.sistema == "PS1") return "PSXISO";
    if(disco && it.sistema == "PS2") return "PS2ISO";
    if(disco && it.sistema == "PSP") return "PSPISO";
    return x == "iso" || (x == "zip" && it.sistema == "PS3") ? "PS3ISO" : "packages";
}

bool DiscoEmZip(const ItemLoja &it) { return Extensao(it.arquivo) == "zip" && !it.sistema.empty(); }

bool MexeNoSistema(const ItemLoja &it) {
    for(const char *c : {"INSTALLER", "ULTOOLBOX", "RBGTLBOX2", "PS1NMPTCH", "PS2NMPTCH"}) if(it.titulo_id == c) return true;
    return false;
}

std::string TituloDoConteudo(const std::string &c) {
    return c.size() >= 16 && c[6] == '-' ? c.substr(7, 9) : c.size() == 9 ? c : std::string();
}

bool LerLojas(const std::string &corpo, std::vector<LojaDeArquivo> &saida, std::string &erro) {
    saida.clear();
    Json j;
    if(!Json::Ler(corpo.compare(0, 3, "\xEF\xBB\xBF") == 0 ? corpo.substr(3) : corpo, j, erro)) { erro = "O arquivo de lojas tem um erro: " + erro + "."; return false; }
    for(const Json &x : (j.EhLista() ? j : j["lojas"].EhLista() ? j["lojas"] : j["stores"]).Itens()) {
        LojaDeArquivo l;
        l.endereco = x.EhTexto() ? Aparar(x.Str()) : Primeiro(x, "endereco", "url");
        l.nome = Primeiro(x, "nome", "name");
        l.guardada = x["guardada"].Str();
        l.ativa = x["ativa"].Log(true);
        l.jogos = x["jogos"].Log();
        if(l.endereco.empty() || l.endereco.find("..") != std::string::npos || (l.endereco[0] == '/' && l.endereco.compare(0, 5, "/dev_"))) continue;
        if(!l.guardada.empty() && (l.guardada[0] == '/' || l.guardada.find("..") != std::string::npos)) l.guardada.clear();
        if(l.nome.empty()) l.nome = EhHttp(l.endereco) ? ServidorDe(l.endereco) : TituloDoArquivo(NomeSeguro(l.endereco));
        saida.push_back(l);
    }
    if(saida.empty()) erro = "O arquivo de lojas não tem nenhuma loja com endereço.";
    return !saida.empty();
}

bool CatalogoSemLicencas(const std::string &corpo, std::string &saida) {
    saida = corpo;
    std::size_t inicio = corpo.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
    const std::size_t primeiro = corpo.find_first_not_of(" \t\r\n", inicio);
    if(primeiro != std::string::npos && (corpo[primeiro] == '{' || corpo[primeiro] == '[')) return true;
    std::map<std::string, std::size_t> campos;
    std::vector<std::string> cabecalho;
    bool nps = false;
    // Como LerTexto, admite avisos antes do cabeçalho; JSON não entra neste caminho.
    while(inicio < corpo.size()) {
        const std::size_t fim = corpo.find('\n', inicio);
        std::string l = corpo.substr(inicio, fim == std::string::npos ? fim : fim - inicio);
        if(!l.empty() && l.back() == '\r') l.pop_back();
        const std::string aparada = Aparar(l);
        if(!aparada.empty() && aparada[0] != '#') {
            cabecalho = Colunas(l, '\t');
            if(CabecalhoNps(cabecalho, campos)) { nps = true; break; }
        }
        if(fim == std::string::npos) return true;
        inicio = fim + 1;
    }
    if(!nps) return true;
    if(!campos.count("rap") && !campos.count("download .rap file")) return true;
    std::vector<bool> manter(cabecalho.size(), true);
    for(std::size_t k = 0; k < cabecalho.size(); ++k) {
        const std::string nome = Minusculas(Aparar(cabecalho[k]));
        manter[k] = nome != "rap" && nome != "download .rap file";
    }
    std::string limpa = corpo.substr(0, inicio);
    for(std::size_t i = inicio; i < corpo.size();) {
        std::size_t fim = corpo.find('\n', i);
        const bool quebra = fim != std::string::npos;
        if(!quebra) fim = corpo.size();
        std::string l = corpo.substr(i, fim - i);
        const bool cr = !l.empty() && l.back() == '\r';
        if(cr) l.pop_back();
        std::vector<std::string> c;
        if(!ColunasBrutasTsv(l, c) || c.size() > manter.size()) { saida.clear(); return false; }
        bool primeira = true;
        for(std::size_t k = 0; k < c.size(); ++k) if(manter[k]) { if(!primeira) limpa += '\t'; limpa += c[k]; primeira = false; }
        if(cr) limpa += '\r';
        if(quebra) limpa += '\n';
        i = fim + 1;
    }
    saida.swap(limpa);
    return true;
}

bool LerCatalogo(const std::string &corpo, const std::string &base, std::vector<ItemLoja> &saida, std::string &erro) {
    saida.clear();
    std::size_t i = corpo.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
    i = corpo.find_first_not_of(" \t\r\n", i);
    if(i == std::string::npos) { erro = "A loja respondeu vazio."; return false; }
    if(corpo[i] == '<') { erro = "O endereço abriu uma página, não uma lista de arquivos."; return false; }
    if(corpo[i] == '{' || corpo[i] == '[') {
        Json j;
        if(!Json::Ler(corpo, j, erro)) { erro = "A lista da loja tem um erro: " + erro + "."; return false; }
        const char *listas[] = {"files", "packages", "zipped", "items"};
        if(j.EhLista()) for(const Json &x : j.Itens()) Item(x, false, base, saida);
        for(const Json &x : j["directories"].Itens()) Item(x, true, base, saida);
        for(const char *n : listas) for(const Json &x : j[n].Itens()) Item(x, false, base, saida);
        for(const auto &x : j["DATA"].Campos()) if(EhHttp(x.first)) Item(x.second, false, base, saida, x.first);
        if(saida.empty()) {
            erro = j["error"].Str();
            if(erro.empty()) erro = "A loja não tem nenhum arquivo que eu consiga baixar.";
            return false;
        }
    } else if(!LerTexto(corpo, base, saida)) { erro = "Não reconheci o formato desta lista."; return false; }
    std::stable_sort(saida.begin(), saida.end(), PelaPasta);
    return true;
}

}
