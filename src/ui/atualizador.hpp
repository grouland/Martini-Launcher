// Atualização do próprio Martini pelas releases do GitHub.
#pragma once
#include <string>
#include "../core/versao.hpp"
#include "../ps3/sistema.hpp"

namespace martini {

enum Fase { FaseParada, FaseProcurando, FaseEmDia, FaseDisponivel, FaseBaixando, FasePronta, FaseTrocando, FaseFeita, FaseFalhou };
struct Atualizacao {
    Atualizacao() : fase(FaseParada), feito(0) {}
    Fase fase;
    Release nova;
    u64 feito;
};
Atualizacao AtualizacaoAtual();
bool HaVersaoNova();

void ProcurarAtualizacao();
void AtualizarAgora();            // baixa, se ainda não baixou, troca os arquivos e pede para reabrir
void CancelarAtualizacao();
void MudarVersoesBeta();          // liga ou desliga, descarta o que foi achado e procura de novo
void MudarAtualizacaoAutomatica();

// Novidade para mostrar, uma vez. |titulo| preenchido pede uma janela; vazio, um recado.
bool AvisoDaAtualizacao(std::string &titulo, std::string &texto, bool &erro);
bool PrecisaReabrir();            // os arquivos já são os da versão nova
void Reabrir();

// Na abertura, antes do vídeo: troca pelo pacote que a atualização automática deixou pronto.
bool AplicarPendente();
std::string UrlDaAtualizacao();   // download em curso, ou ""
void IniciarAtualizador();

}
