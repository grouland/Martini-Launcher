// Regras da abertura do Martini pelo webMAN MOD que dá para conferir no PC: o trecho do autoexec.bat e o item do menu.
#pragma once
#include <string>

namespace martini {

const char kInstaladorDoWebman[] = "UPDWEBMOD";  // o título do instalador oficial

// O instalador e os títulos que ele deixa em /dev_hdd0/game: nunca estão no menu do PS3, e isso não é defeito.
bool PecaDoWebman(const std::string &id);

// O arquivo do webMAN numa lista de módulos de início; "" se não está nela.
std::string PluginDoWebman(const std::string &lista);

// Os comandos que o webMAN roda depois de ligar. |pelaCopia|: o menu não tem o ícone /app_home, e a abertura usa uma cópia dele com um item do Martini.
std::string TrechoDoWebman(const std::string &pastaDoTitulo, bool pelaCopia);
// autoexec.bat com |trecho| no lugar do que o Martini pôs antes, ou sem ele se for vazio. O que é da pessoa fica igual.
std::string EditarAutoexec(const std::string &texto, const std::string &trecho);
bool TemTrecho(const std::string &texto);

// O webMAN só procura o ícone no começo do arquivo.
bool MenuTemIcone(const std::string &xml);
// category_game.xml com um item que aponta para |titulo|; "" se o arquivo não é o esperado.
std::string MenuComItem(const std::string &xml, const std::string &titulo);

}
