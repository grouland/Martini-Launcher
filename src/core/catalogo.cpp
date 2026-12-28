#include "catalogo.hpp"

#include <algorithm>
#include <cstdlib>
#include "json.hpp"
#include "texto.hpp"

namespace martini {
namespace {

std::string Sha256Valido(const std::string &s) {  // formato errado é ignorado: recusaria todo download
    const std::string m = Minusculas(Aparar(s));
    return m.size() == 64 && m.find_first_not_of("0123456789abcdef") == std::string::npos ? m : std::string();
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

void Item(const Json &j, bool pasta, const std::string &base, std::vector<ItemLoja> &saida) {
    ItemLoja it;
    it.pasta = pasta;
    std::string url;
    if(j.EhTexto()) url = j.Str();
    else {
        url = Primeiro(j, "url", "link");
        it.nome = Primeiro(j, "name", "title", "nome");
        it.versao = Primeiro(j, "version", "versao");
        it.descricao = Primeiro(j, "description", "descricao");
        it.autor = Primeiro(j, "author", "publisher", "autor");
        it.categoria = Primeiro(j, "category", "genre", "categoria");
        it.titulo_id = Primeiro(j, "title_id", "titleid", "id");
        it.sha256 = Sha256Valido(Primeiro(j, "sha256", "checksum"));
        it.tamanho = j["size"].Num();
        const std::string ic = Primeiro(j, "icon", "iconUrl", "icone"), fu = Primeiro(j, "banner", "background", "fundo");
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
    bool aspas = false;
    for(std::size_t i = 0; i < l.size(); ++i) {
        if(l[i] == '"') { if(aspas && i + 1 < l.size() && l[i + 1] == '"') { r.back() += '"'; ++i; } else aspas = !aspas; }
        else if(l[i] == sep && !aspas) r.push_back("");
        else r.back() += l[i];
    }
    return r;
}

bool LerTexto(const std::string &corpo, const std::string &base, std::vector<ItemLoja> &saida) {
    for(std::size_t i = 0; i < corpo.size() && saida.size() < kMaximo;) {
        std::size_t f = corpo.find('\n', i);
        if(f == std::string::npos) f = corpo.size();
        const std::string l = Aparar(corpo.substr(i, f - i));
        i = f + 1;
        if(l.empty() || l[0] == '#') continue;
        if(EhHttp(l) && l.find('\t') == std::string::npos) { Item(Json(l), false, base, saida); continue; }
        const std::vector<std::string> c = Colunas(l, l.find('\t') != std::string::npos ? '\t' : ',');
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

bool Ordem(const ItemLoja &a, const ItemLoja &b) {
    if(a.pasta != b.pasta) return a.pasta;
    return ParaBusca(a.nome) < ParaBusca(b.nome);
}

}

std::string TituloDoConteudo(const std::string &c) {
    return c.size() >= 16 && c[6] == '-' ? c.substr(7, 9) : c.size() == 9 ? c : std::string();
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
        const char *listas[] = {"files", "packages", "items"};
        if(j.EhLista()) for(const Json &x : j.Itens()) Item(x, false, base, saida);
        for(const Json &x : j["directories"].Itens()) Item(x, true, base, saida);
        for(const char *n : listas) for(const Json &x : j[n].Itens()) Item(x, false, base, saida);
        if(saida.empty()) {
            erro = j["error"].Str();
            if(erro.empty()) erro = "A loja não tem nenhum arquivo que eu consiga baixar.";
            return false;
        }
    } else if(!LerTexto(corpo, base, saida)) { erro = "Não reconheci o formato desta lista."; return false; }
    std::stable_sort(saida.begin(), saida.end(), Ordem);
    return true;
}

}
