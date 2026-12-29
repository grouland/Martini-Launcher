// Texto, endereços e nomes de arquivo. Sem dependência do PS3.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace martini {

std::string Minusculas(std::string s);
std::string Aparar(const std::string &s);
bool TerminaCom(const std::string &s, const std::string &fim);  // ignora maiúsculas
bool ComecaCom(const std::string &s, const std::string &inicio);

// Minúsculas e sem acento, para buscar e ordenar.
std::string ParaBusca(const std::string &s);

std::string TamanhoLegivel(std::uint64_t bytes);   // "1,4 GB"
std::string DataCurta(const std::string &d);        // "2026-12-04" -> "04/12/2026"; "" se não é uma data
std::string Numeral(unsigned long n);               // "42": o compilador do PS3 não tem std::to_string
std::string DuracaoLegivel(std::uint32_t segundos); // "3 min 20 s"

// --- Endereços ---
std::string CodificarUrl(const std::string &url);   // espaço e acento viram %XX
std::string DecodificarUrl(const std::string &s);
std::string UrlDireta(const std::string &url);      // página /blob/ do GitHub vira o arquivo
std::string ServidorDe(const std::string &url);
bool EhHttp(const std::string &url);
// Endereço absoluto de |url| visto a partir de |base|; "" se não é http(s).
std::string ResolverUrl(const std::string &url, const std::string &base);

// --- Nomes ---
// O nome vem do servidor e vira arquivo no console: sem barra, sem "..".
std::string NomeSeguro(const std::string &nome);
std::string NomeDoArquivo(const std::string &url);  // usa o que vem depois de '#', se houver
std::string Extensao(const std::string &nome);      // minúscula e sem ponto
std::string TituloDoArquivo(const std::string &nome); // sem extensão nem marcas [..] (..)

}
