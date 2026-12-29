// Arquivos, tarefas em segundo plano e registro. Nada aqui desenha na tela.
#pragma once
#include <functional>
#include <string>
#include <vector>
#include <ppu-types.h>
#include <sys/mutex.h>
#include "../core/leitor.hpp"
#include "../core/pkg.hpp"

namespace martini {

#define MARTINI_ID "MARTINI00"
#define MARTINI_VERSAO "1.2.3-beta.1"  // única fonte da versão; a tag da release é "v" mais isto
extern const char kPasta[];   // /dev_hdd0/game/MARTINI00/USRDIR

void IniciarSistema();        // antes de tudo: carrega a biblioteca de disco do console
void Registrar(const char *formato, ...) __attribute__((format(printf, 1, 2)));

class Trava {
public:
    Trava();
    void Pegar();
    void Soltar();
private:
    sys_mutex_t m_;
};
struct Guarda { explicit Guarda(Trava &t) : t_(t) { t_.Pegar(); } ~Guarda() { t_.Soltar(); } Trava &t_; };

void CriarTarefa(const char *nome, std::function<void()> f, int prioridade = 1500);  // menor passa na frente; a tela é 1001
void Dormir(unsigned ms);
u64 Agora();       // segundos desde 1970, UTC
u64 Micros();
u64 Milis();

struct Entrada { std::string nome; bool pasta; };
std::vector<Entrada> Listar(const std::string &pasta);
bool Existe(const std::string &caminho);
u64 TamanhoDe(const std::string &caminho);
u64 DataDe(const std::string &caminho);            // última mudança; 0 se não existe
bool CriarPastas(const std::string &caminho);      // com as pastas de cima
bool ApagarTudo(const std::string &caminho);       // só dentro de /dev_hdd0/game, /dev_hdd0/PS3ISO e afins
bool ApagarArquivo(const std::string &caminho);    // um arquivo de /dev_hdd0, mesmo da raiz; nunca uma pasta
bool Renomear(const std::string &de, const std::string &para);
bool LerArquivo(const std::string &caminho, std::string &saida, u64 limite = 16 * 1024 * 1024);
bool GravarArquivo(const std::string &caminho, const std::string &dados);  // troca de uma vez, sem deixar pela metade
bool LerGravado(const std::string &caminho, std::string &saida);           // par de GravarArquivo
u64 EspacoLivre();
std::string SomaDoArquivo(const std::string &caminho);                     // SHA-256; "" se não deu para ler
std::string SomaDoPacoteOficial(const std::string &caminho);               // SHA-1 sem os 32 bytes do fim, onde o pacote a guarda

class Arquivo : public Leitor {
public:
    Arquivo() : fd_(-1), tam_(0) {}
    ~Arquivo() { Fechar(); }
    bool AbrirLeitura(const std::string &caminho);
    bool AbrirEscrita(const std::string &caminho, bool continuar);
    bool Ler(std::uint64_t pos, void *destino, std::size_t n);
    bool Gravar(const void *dados, std::size_t n);
    std::uint64_t Tamanho() { return tam_; }
    bool Fechar();
private:
    Arquivo(const Arquivo &);
    s32 fd_;
    u64 tam_;
};

// ISO inteira ou dividida em .iso.0, .iso.1, ...
class ArquivoDividido : public Leitor {
public:
    ~ArquivoDividido();
    bool Abrir(const std::string &caminho);
    bool Ler(std::uint64_t pos, void *destino, std::size_t n);
    std::uint64_t Tamanho();
    static std::vector<std::string> Partes(const std::string &caminho);
private:
    std::vector<Arquivo *> partes_;
};

// Extrai o PKG para /dev_hdd0/game/<título>. PkgPeloMenu: só o instalador do PS3 pode.
// |proprio|: é a atualização do Martini, e só aceita pacote dele.
// O instalador do PS3 não diz se deu certo: quem diz é o disco. |titulo| recebe o código do pacote.
enum Conferencia { PacoteEntrou, PacoteNaoEntrou, PacoteSemComoSaber, PacoteInvalido };
Conferencia ConferirPacote(const std::string &pkg, std::string &titulo, std::string &erro, bool soLer = false);  // |soLer|: só se o pacote presta
enum ResultadoPkg { PkgInstalado, PkgFalhou, PkgInvalido, PkgPeloMenu };
ResultadoPkg InstalarPkg(const std::string &pkg, std::function<bool(u64, u64)> progresso, std::string &titulo, std::string &erro, bool proprio = false);
bool TrocandoArquivos();  // instante final de uma instalação: não encerre o programa agora

}
