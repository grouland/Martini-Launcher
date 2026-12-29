// JSON pequeno: ler índices de loja e gravar as configurações.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace martini {

class Json {
public:
    enum Tipo { Nulo, Logico, Numero, Texto, Lista, Objeto };
    Json() : tipo_(Nulo), num_(0) {}
    Json(const std::string &s) : tipo_(Texto), num_(0), txt_(s) {}
    Json(const char *s) : tipo_(Texto), num_(0), txt_(s) {}
    static Json DeNumero(double n) { Json j; j.tipo_ = Numero; j.num_ = n; return j; }
    static Json DeLogico(bool b) { Json j; j.tipo_ = Logico; j.num_ = b; return j; }
    static Json NovaLista() { Json j; j.tipo_ = Lista; return j; }
    static Json NovoObjeto() { Json j; j.tipo_ = Objeto; return j; }

    // Devolve false e explica em |erro| (com a linha) quando o texto não é JSON.
    static bool Ler(const std::string &texto, Json &saida, std::string &erro);
    std::string Escrever() const;

    Tipo QualTipo() const { return tipo_; }
    bool EhLista() const { return tipo_ == Lista; }
    bool EhObjeto() const { return tipo_ == Objeto; }
    bool EhTexto() const { return tipo_ == Texto; }
    // Campo ausente ou de outro tipo devolve o valor vazio: loja mal formada não derruba o app.
    const Json &operator[](const char *chave) const;
    std::string Str(const std::string &padrao = "") const { return tipo_ == Texto ? txt_ : padrao; }
    std::uint64_t Num(std::uint64_t padrao = 0) const;  // aceita número em texto
    double Real() const { return tipo_ == Numero ? num_ : 0; }
    bool Log(bool padrao = false) const { return tipo_ == Logico ? num_ != 0 : padrao; }
    const std::vector<Json> &Itens() const { return lista_; }
    const std::vector<std::pair<std::string, Json> > &Campos() const { return campos_; }
    void Juntar(const Json &j) { lista_.push_back(j); }
    void Por(const std::string &chave, const Json &j) { campos_.push_back(std::make_pair(chave, j)); }

private:
    friend struct LeitorJson;
    Tipo tipo_;
    double num_;
    std::string txt_;
    std::vector<Json> lista_;
    std::vector<std::pair<std::string, Json> > campos_;
};

}
