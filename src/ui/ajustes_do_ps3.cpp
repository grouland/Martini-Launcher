// Ajustes, a parte do console: as configurações do PS3 nas telas do Martini. Quem lê e grava é o módulo do menu.
#include "ajustes.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include "../core/texto.hpp"
#include "../ps3/console.hpp"

namespace martini {
namespace {

EstadoDoPs3 g_e;
u64 g_releu = 0;
bool g_esperaRedes = false;    // abrir a lista quando a procura terminar
bool g_reiniciar = false;      // algo gravado só vale com o console reiniciado
std::string g_senha;           // do controle dos pais, enquanto a pessoa está na seção

std::string V(const char *chave) { return ValorDe(g_e.valores, chave); }
std::string L(const char *chave, const std::string &v) { return std::string(chave) + "\t" + v; }
typedef std::vector<std::string> Linhas;

// Ações que só existem na tela do próprio PS3.
Linha NoPs3(const std::string &oQue) {
    return Linha{"Mais opções no PS3", oQue, "", []() {
        std::vector<Opcao> op;
        op.push_back(Opcao{"Fechar o Martini e abrir", []() { if(!PodeFechar()) return; if(PedirAoMenu("ajustes")) g.sair = true; else SemModulo(); }, false});
        op.push_back(Opcao{"Ficar aqui", std::function<void()>(), false});
        AbrirMenu("Mais opções no PS3", "O menu do PS3 abre na coluna Configurações. Para voltar, abra o Martini na coluna Jogo.", op);
    }, "Abrir"};
}

// Só o que passou pela senha muda o controle dos pais.
template<class F> void ComSenha(F f) {
    if(g_senha.empty()) {
        std::string s;
        if(!Teclado("Senha do PS3, de 4 números (de fábrica, 0000)", s)) return;
        if(s.size() != 4 || s.find_first_not_of("0123456789") != std::string::npos) { Recado("A senha tem 4 números", true); return; }
        g_senha = s;
    }
    f();
}

void Gravar(const Linhas &l, int pagina, const std::string &feito) {
    if(pagina == PagPais) { ComSenha([l, feito]() { GravarNoPs3(l, feito, false, g_senha); }); return; }
    if(pagina == PagVideo || pagina == PagSom) g_reiniciar = true;
    GravarNoPs3(l, feito);
}
void GravarOpcao(const OpcaoDoPs3 &o, int i) {
    if(o.chave == "system/language") g_reiniciar = true;
    Gravar(Linhas(1, o.chave + "\t" + o.nomes[i].valor), o.pagina, o.rotulo + ": " + o.nomes[i].nome);
}

// Duas escolhas trocam na hora; mais que isso, abre a lista.
Linha LinhaDaOpcao(const OpcaoDoPs3 &o) {
    const std::string v = NomeDoValor(o, g_e.valores);
    if(v.empty()) return Linha{o.rotulo, o.detalhe, OcupadoComPs3() ? "Lendo" : "Indisponível", std::function<void()>(), ""};
    int atual = -1;
    for(std::size_t i = 0; i < o.nomes.size(); ++i) if(o.nomes[i].nome == v) atual = int(i);
    const OpcaoDoPs3 *p = &o;
    return Linha{o.rotulo, o.detalhe, v, [p, atual]() {
        if(p->nomes.size() == 2) { GravarOpcao(*p, atual == 0 ? 1 : 0); return; }
        std::vector<std::string> n;
        for(const Escolha &e : p->nomes) n.push_back(e.nome);
        Escolher(p->rotulo, p->detalhe, n, atual, [p](int i) { GravarOpcao(*p, i); });
    }, ""};
}
void JuntarOpcoes(int pagina, std::vector<Linha> &r) { for(const OpcaoDoPs3 &o : OpcoesDoPs3()) if(o.pagina == pagina && !o.rotulo.empty()) r.push_back(LinhaDaOpcao(o)); }

// --- Rede ---
void Conectar(const std::string &nome, int seguranca) {
    std::string senha;
    if(seguranca != SemSenha) {
        if(!Teclado("Senha da rede " + nome, senha)) return;
        if(!SenhaServe(seguranca, senha)) { Avisar("Essa senha não serve", seguranca == SenhaWep ? "Uma senha WEP tem 5 ou 13 letras, ou 10 ou 26 números e letras de A a F." : "A senha de uma rede WPA tem de 8 a 63 letras e números, sem acento."); return; }
    }
    Linhas l = {L("net/ssid", nome), L("net/authProto", Numeral(seguranca)), L("net/device", "1"), L("net/enable", "1")};
    if(seguranca == SenhaWep) l.push_back(L("net/wepKey", senha));
    else if(seguranca != SemSenha) l.push_back(L("net/wpaKey", senha));
    GravarNoPs3(l, "Conectado a " + nome, true);
}
void DigitarRede() {
    std::string n;
    if(!Teclado("Nome da rede sem fio", n) || n.empty()) return;
    if(n.size() > 32) { Recado("O nome de uma rede tem até 32 letras", true); return; }
    std::vector<Opcao> op;
    op.push_back(Opcao{"WPA ou WPA2", [n]() { Conectar(n, SenhaWpaOuWpa2); }, false});
    op.push_back(Opcao{"WEP", [n]() { Conectar(n, SenhaWep); }, false});
    op.push_back(Opcao{"Sem senha", [n]() { Conectar(n, SemSenha); }, false});
    AbrirMenu(n, "Como esta rede é protegida? A maioria usa WPA ou WPA2.", op);
}
void ProcurarRedes() { PedirRedes(); g_esperaRedes = true; Recado("Procurando redes. A conexão cai por alguns segundos"); }
void MostrarRedes() {
    std::vector<Opcao> op;
    for(const RedeSemFio &r : g_e.redes) {
        const bool serve = NomeDaSeguranca(r.seguranca) != NomeDaSeguranca(-1);
        op.push_back(Opcao{r.nome + "  (" + NomeDaSeguranca(r.seguranca) + ")", [r, serve]() {
            if(serve) Conectar(r.nome, r.seguranca);
            else Avisar("O PS3 não conecta nesta rede", "Ela usa um tipo de senha mais novo que o console. No roteador, escolha WPA2 com AES.");
        }, false});
    }
    op.push_back(Opcao{"Digitar o nome da rede", DigitarRede, false});
    op.push_back(Opcao{"Procurar de novo", ProcurarRedes, false});
    AbrirMenu("Redes sem fio", g_e.redes.empty() ? "Nenhuma rede encontrada. O PS3 só enxerga redes de 2,4 GHz." : "O PS3 só enxerga redes de 2,4 GHz.", op);
}
bool PedirIp(const std::string &titulo, std::string &s, bool mascara = false) {
    while(Teclado(titulo, s, false)) {
        s = Aparar(s);
        if(mascara ? MascaraDeRede(s) : EnderecoIp(s)) return true;
        Recado(mascara ? "Escreva como 255.255.255.0" : "Escreva como 192.168.0.10", true);
    }
    return false;
}
void IpManual() {
    const std::string r = V("!rede");
    std::string ip = V("net/ipAddress"), m = V("net/netmask"), gw = V("net/defaultRoute");
    if(ip.empty() && r.find('\t') != std::string::npos) ip = r.substr(r.find('\t') + 1);
    if(m.empty()) m = "255.255.255.0";
    if(!PedirIp("Endereço IP do console", ip)) return;
    if(gw.empty()) gw = ip.substr(0, ip.rfind('.') + 1) + "1";
    if(!PedirIp("Máscara de sub-rede", m, true) || !PedirIp("Endereço do roteador", gw)) return;
    Linhas l = {L("net/ipAddress", ip), L("net/netmask", m), L("net/defaultRoute", gw), L("net/howToSetupIp", "1")};
    if(V("net/dnsFlag") != "1") { l.push_back(L("net/dnsFlag", "1")); l.push_back(L("net/primaryDns", gw)); }  // com IP manual o roteador não informa o DNS
    GravarNoPs3(l, "Endereço fixo em " + ip, true);
}
void DnsManual() {
    std::string a = V("net/primaryDns"), b = V("net/secondaryDns");
    if(!PedirIp("DNS primário", a)) return;
    if(b.empty()) b = a;
    if(!PedirIp("DNS secundário", b)) return;
    GravarNoPs3({L("net/primaryDns", a), L("net/secondaryDns", b), L("net/dnsFlag", "1")}, "DNS em " + a, true);
}
void Proxy() {
    std::vector<Opcao> op;
    op.push_back(Opcao{"Não usar", []() { GravarNoPs3({L("net/httpProxyFlag", "0")}, "Sem proxy", true); }, false});
    op.push_back(Opcao{"Digitar o endereço", []() {
        std::string s = V("net/httpProxyServer"), servidor;
        int porta = 0;
        if(!s.empty()) s += ":" + V("net/httpProxyPort");
        if(!Teclado("Proxy, como servidor:porta", s)) return;
        if(!LerProxy(Aparar(s), servidor, porta)) { Recado("Escreva como 192.168.0.5:8080", true); return; }
        GravarNoPs3({L("net/httpProxyServer", servidor), L("net/httpProxyPort", Numeral(porta)), L("net/httpProxyFlag", "1")}, "Usando o proxy " + servidor, true);
    }, false});
    AbrirMenu("Servidor proxy", "Só para redes que exigem um.", op, V("net/httpProxyFlag") == "1");
}
void JuntarRede(std::vector<Linha> &r) {
    const std::function<void()> nada;
    const std::string e = V("!rede"), ip = e.find('\t') == std::string::npos ? "" : e.substr(e.find('\t') + 1);
    const bool liga = V("net/enable") == "1", semFio = V("net/device") == "1", conectado = !e.empty() && e[0] == '3';
    r.push_back(Linha{"Conexão", conectado ? "Endereço do console na sua rede: " + ip : liga ? "O console ainda não tem um endereço." : "A internet está desligada.",
                      conectado ? "Conectado" : liga && OcupadoComPs3() ? "Conectando" : "Sem conexão", TestarInternet, "Testar"});
    r.push_back(Linha{"Internet", "Desligue para jogar sem nenhuma conexão.", liga ? "Ligada" : "Desligada", [liga]() {
        GravarNoPs3({L("net/enable", liga ? "0" : "1")}, liga ? "Internet desligada" : "Conectado", true);
    }, ""});
    r.push_back(Linha{"Tipo de conexão", "", semFio ? "Sem fio" : "Cabo", [semFio]() {
        if(semFio) GravarNoPs3({L("net/device", "0"), L("net/authProto", "0"), L("net/enable", "1")}, "Conectado pelo cabo", true);
        else ProcurarRedes();
    }, semFio ? "Usar cabo" : "Usar sem fio"});
    if(semFio) r.push_back(Linha{"Rede sem fio", "", V("net/ssid"), ProcurarRedes, "Trocar"});
    const int como = std::atoi(V("net/howToSetupIp").c_str());
    r.push_back(Linha{"Endereço IP", como == 1 ? "Fixo, escolhido por você." : como == 2 ? "PPPoE, configurado no menu do PS3." : "O roteador escolhe.", como == 1 ? V("net/ipAddress") : como == 2 ? "PPPoE" : "Automático", [como]() {
        std::vector<Opcao> op;
        op.push_back(Opcao{"Automático", []() { GravarNoPs3({L("net/howToSetupIp", "0"), L("net/dnsFlag", "0")}, "Endereço automático", true); }, false});
        op.push_back(Opcao{"Fixo", IpManual, false});
        AbrirMenu("Endereço IP", "Automático serve para quase todas as casas. O fixo ajuda quem abre portas no roteador.", op, como == 1);
    }, ""});
    const bool dns = V("net/dnsFlag") == "1";
    r.push_back(Linha{"DNS", "", dns ? V("net/primaryDns") : "Automático", [dns]() {
        std::vector<Opcao> op;
        op.push_back(Opcao{"Automático", []() {
            if(V("net/howToSetupIp") == "1") { Recado("Com endereço fixo, o DNS também precisa ser digitado", true); return; }
            GravarNoPs3({L("net/dnsFlag", "0")}, "DNS automático", true);
        }, false});
        op.push_back(Opcao{"Digitar", DnsManual, false});
        AbrirMenu("DNS", "O servidor que encontra os endereços da internet.", op, dns);
    }, ""});
    r.push_back(Linha{"Servidor proxy", "", V("net/httpProxyFlag") == "1" ? V("net/httpProxyServer") : "Não usar", Proxy, ""});
    JuntarOpcoes(PagRede, r);
    r.push_back(NoPs3("PPPoE, velocidade do cabo, e registro de PSP e PS Vita."));
}

// --- Vídeo e som ---
void JuntarVideo(std::vector<Linha> &r) {
    static const std::vector<std::string> n = {"Automática", "Até 1080p", "Até 1080i", "Até 720p", "480p ou 576p"};
    const int a = ResolucaoDe(g_e.valores);
    if(a == VideoOutro) r.push_back(Linha{"Resolução do console", "O cabo atual não é HDMI. Escolha a saída no menu do PS3.", "", std::function<void()>(), ""});
    else r.push_back(Linha{"Resolução do console", "Do menu do PS3 e dos jogos.", n[a], [a]() {
        Escolher("Resolução do console", "Automática usa tudo o que a TV informa. Se a tela ficar preta ao reiniciar, desligue o console e ligue-o segurando o botão até ouvir o segundo bipe.", n, a,
                 [](int i) { Gravar(LinhasDaResolucao(i), PagVideo, "Resolução: " + n[i]); });
    }, ""});
    JuntarOpcoes(PagVideo, r);
    r.push_back(NoPs3("Cabo AV ou componente, tamanho da tela e 3D."));
}
void JuntarSom(std::vector<Linha> &r) {
    static const std::vector<std::string> n = {"HDMI, automático", "HDMI, só estéreo", "Cabo óptico, estéreo", "Cabo AV"};
    const int a = SaidaDeSom(g_e.valores);
    r.push_back(Linha{"Saída de som", "Automático usa os formatos que a TV ou o receptor informam.", a == SomOutro ? "Outra" : n[a], [a]() {
        Escolher("Saída de som", "Por onde sai o som do menu e dos jogos.", n, a, [](int i) { Gravar(LinhasDoSom(i), PagSom, "Som: " + n[i]); });
    }, ""});
    JuntarOpcoes(PagSom, r);
    r.push_back(NoPs3("Dolby e DTS pelo cabo óptico, escolhidos um a um."));
}

// --- Filmes, música, sistema e data ---
void JuntarIdiomas(std::vector<Linha> &r) {
    static const char *t[] = {"Idioma dos menus de disco", "Idioma do áudio", "Idioma das legendas"};
    for(int q = 0; q < 3; ++q) {
        const int a = IdiomaDe(g_e.valores, q);
        r.push_back(Linha{t[q], q ? "Em BD, DVD e nos vídeos do console." : "Em BD e DVD.", a < 0 ? "Vários" : Idiomas()[a], [q, a]() {
            Escolher(t[q], "Quando o filme tiver esse idioma.", Idiomas(), a, [q](int i) { GravarNoPs3(LinhasDoIdioma(q, i), std::string(t[q]) + ": " + Idiomas()[i]); });
        }, ""});
    }
}
Linha LinhaDaImportacao() {
    const int a = ImportacaoDe(g_e.valores);
    return Linha{"Copiar CDs para o console", "Formato e qualidade das músicas copiadas.", a < 0 ? "ATRAC" : Importacoes()[a], [a]() {
        Escolher("Copiar CDs para o console", "Quanto maior o número, melhor o som e maior o arquivo.", Importacoes(), a, [](int i) { GravarNoPs3(LinhasDaImportacao(i), "Copiar em " + Importacoes()[i]); });
    }, ""};
}
Linha LinhaDoNome() {
    return Linha{"Nome do console", "Como ele aparece na rede.", V("system/nickname"), []() {
        std::string n = V("system/nickname");
        if(!Teclado("Nome do console", n)) return;
        n = Aparar(n);
        if(n.empty() || n.size() > 60) { Recado("Use de 1 a 60 letras", true); return; }
        GravarNoPs3({L("system/nickname", n)}, "O console agora se chama " + n);
    }, ""};
}
Linha LinhaDoFuso() {
    const std::string v = V("dateTime/timeZone");
    const int a = v.empty() ? -1 : std::atoi(v.c_str());
    return Linha{"Fuso horário", "", a >= 0 && a < int(Fusos().size()) ? Fusos()[a] : "", [a]() {
        Escolher("Fuso horário", "L1 e R1 avançam mais rápido.", Fusos(), a, [](int i) { GravarNoPs3({L("dateTime/timeZone", Numeral(i))}, "Fuso de " + Fusos()[i]); });
    }, ""};
}

// --- Controle dos pais ---
void TrocarSenha() {
    ComSenha([]() {
        std::string s;
        if(!Teclado("Senha nova, de 4 números", s)) return;
        if(s.size() != 4 || s.find_first_not_of("0123456789") != std::string::npos) { Recado("A senha tem 4 números", true); return; }
        const std::string antiga = g_senha;
        g_senha.clear();
        GravarNoPs3({L("parental/passwordNumber", s)}, "A senha foi trocada", false, antiga);
    });
}
void JuntarPais(std::vector<Linha> &r) {
    JuntarOpcoes(PagPais, r);
    static const int idades[] = {0, 7, 10, 12, 14, 16, 18};
    const bool bd = V("parental/bdPc") == "1";
    r.push_back(Linha{"BD", "Filmes acima da idade pedem a senha.", bd ? "Até " + V("parental/bdPcAge") + " anos" : "Liberado", [bd]() {
        std::vector<std::string> n(1, "Liberado");
        int a = 0;
        for(int i : idades) { n.push_back("Até " + Numeral(i) + " anos"); if(bd && V("parental/bdPcAge") == Numeral(i)) a = int(n.size()) - 1; }
        Escolher("BD", "Quanto menor a idade, maior a restrição.", n, a, [n](int i) {
            Linhas l(1, L("parental/bdPc", i ? "1" : "0"));
            if(i) l.push_back(L("parental/bdPcAge", Numeral(idades[i - 1])));
            Gravar(l, PagPais, "BD: " + n[i]);
        });
    }, ""});
    const int p = PaisDe(g_e.valores);
    r.push_back(Linha{"País da classificação", "Usado pelos filmes em BD e DVD.", p < 0 ? "Outro" : Paises()[p].nome, [p]() {
        std::vector<std::string> n;
        for(const Pais &x : Paises()) n.push_back(x.nome);
        Escolher("País da classificação", "", n, p, [n](int i) { Gravar(Linhas(1, LinhaDoPais(i)), PagPais, "País: " + n[i]); });
    }, ""});
    r.push_back(Linha{"Trocar a senha", "A mesma do menu do PS3. De fábrica é 0000.", "", TrocarSenha, "Trocar"});
}

}

void EntrarNoPs3(int pagina) {
    g_senha.clear();
    g_esperaRedes = false;
    g_releu = Milis();
    LerDoPs3(pagina);
    static bool todas = false;  // na primeira vez, lê também as outras seções, para elas abrirem prontas
    if(todas || Modulo() != ModuloAtivo) return;
    todas = true;
    for(int p = 0; p < PagTotal; ++p) if(p != pagina) LerDoPs3(p);
}

void CuidarDoPs3(int pagina) {
    PegarDoPs3(g_e);
    std::string t;
    bool erro = false;
    if(AvisoDoPs3(t, erro)) { Recado(t, erro); if(t == "Senha errada") g_senha.clear(); }
    if(g_esperaRedes && g_e.procurou && !ModalAberto()) { g_esperaRedes = false; if(pagina == PagRede) MostrarRedes(); }
    // O módulo pode ter ligado depois de a seção abrir, e a rede muda sozinha.
    const u64 cada = pagina == PagRede ? 5000 : g_e.valores.empty() || g_e.falhou ? 3000 : 0;
    if(cada && Milis() - g_releu > cada && !OcupadoComPs3() && !ModalAberto()) { g_releu = Milis(); LerDoPs3(pagina); }
}

void JuntarLinhasDoPs3(int pagina, std::vector<Linha> &r) {
    if(Modulo() != ModuloAtivo) { if(pagina != PagJogos) r.push_back(LinhaDoModulo("É ele que lê e grava as configurações do PS3.")); return; }
    const OpcaoDoPs3 *primeira = 0;
    for(const OpcaoDoPs3 &o : OpcoesDoPs3()) if(o.pagina == pagina && !primeira) primeira = &o;
    if(!g_e.valores.count(primeira->chave)) {
        if(pagina != PagJogos) r.push_back(Linha{g_e.falhou ? "O menu do PS3 não respondeu" : "Lendo as configurações", g_e.falhou ? "Tentando de novo. Se continuar assim, reinicie o console." : "", "", std::function<void()>(), ""});
        return;
    }
    if(g_reiniciar && (pagina == PagVideo || pagina == PagSom || pagina == PagSistema))
        r.push_back(Linha{kReiniciarParaAplicar, "O que você mudou vale depois de o console reiniciar.", "", ReiniciarComAviso, "Reiniciar"});
    switch(pagina) {
        case PagRede: JuntarRede(r); return;
        case PagVideo: JuntarVideo(r); return;
        case PagSom: JuntarSom(r); return;
        case PagFilmes: JuntarIdiomas(r); JuntarOpcoes(pagina, r); r.push_back(NoPs3("Legendas ocultas e registro do DivX.")); return;
        case PagMusica: r.push_back(LinhaDaImportacao()); JuntarOpcoes(pagina, r); r.push_back(NoPs3("Ativar ATRAC e WMA.")); return;
        case PagSistema: r.push_back(LinhaDoNome()); JuntarOpcoes(pagina, r);
            r.push_back(NoPs3("Usuários, tema, impressora, dicionário, cópia de segurança, formatar e restaurar.")); return;
        case PagData: r.push_back(LinhaDoFuso()); JuntarOpcoes(pagina, r); r.push_back(NoPs3("Acertar o relógio à mão.")); return;
        case PagControles: JuntarOpcoes(pagina, r); r.push_back(NoPs3("Bluetooth, controle remoto de BD, câmera, fone, teclado e mouse.")); return;
        case PagPais: JuntarPais(r); return;
        default: JuntarOpcoes(pagina, r);
    }
}

// --- Firmware ---
void EntrarNoFirmware() { PedirFirmware(); }
void JuntarLinhasDoFirmware(std::vector<Linha> &r) {
    const std::function<void()> nada;
    const std::string aqui = Console().firmware;
    const auto Dizer = [](const std::string &v, const char *sem) { return v.empty() ? std::string("Procurando") : v == "?" ? std::string(sem) : v; };
    r.push_back(Linha{"Instalado", "", aqui, nada, ""});
    r.push_back(Linha{"Mais novo da Sony", "", Dizer(g_e.oficial, "Sem internet"), nada, ""});
    r.push_back(Linha{"No pendrive", "Arquivo PS3UPDAT.PUP na pasta PS3/UPDATE.", Dizer(g_e.pendrive, "Nenhum"), nada, ""});
    r.push_back(Linha{"Procurar de novo", "", OcupadoComPs3() ? "Procurando" : "", EntrarNoFirmware, "Procurar"});
    r.push_back(Linha{"Atualizar o firmware", "Pela internet ou pelo pendrive, na tela do próprio PS3.", "", []() {
        if(Modulo() != ModuloAtivo) { SemModulo(); return; }
        std::vector<Opcao> op;
        op.push_back(Opcao{"Agora não", std::function<void()>(), false});
        op.push_back(Opcao{"Fechar o Martini e atualizar", []() { if(!PodeFechar()) return; if(PedirAoMenu("firmware")) g.sair = true; else SemModulo(); }, true});
        AbrirMenu("Atualizar o firmware?", "O desbloqueio é apagado: será preciso instalar o HEN de novo. Antes de continuar, confira se já existe HEN para a versão nova. Sem ele, o Martini não abre mais jogos.", op);
    }, "Atualizar"});
}

}
