# Roda dentro da imagem martini-ps3dev. Uso normal: scripts/compilar.ps1
# TESTE=1 inclui o roteiro automático e as capturas; essa versão não é distribuída.
ID       := MARTINI00
CONTEUDO := UP0001-$(ID)_00-0000000000000000
VERSAO   := 01.00
B        := /build/$(if $(TESTE),teste,final)
SAIDA    := $(if $(TESTE),$(B),dist)

FONTES := $(wildcard src/core/*.cpp src/ps3/*.cpp src/ui/*.cpp)
OBJ    := $(patsubst src/%.cpp,$(B)/%.o,$(FONTES))
PPU    := /ps3dev/ppu
MAQ    := -mhard-float -fmodulo-sched -ffunction-sections -fdata-sections -mcpu=cell
CXXF   := -std=gnu++14 -O2 -Wall -Wno-unused-function $(MAQ) -I$(PPU)/include -I/ps3dev/portlibs/ppu/include $(if $(TESTE),-DMARTINI_TESTE)
LIBS   := -ltiny3d -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -lz -lrsx -lgcm_sys -lio -laudio -lsysutil -lsysmodule -lnetctl -lnet -lsysfs -lrt -llv2 -lm

# Módulo do menu do PS3: feito na imagem martini-modulo ("make modulo"), entra no pacote como martini.sprx.
MODULO   := /build/modulo
VERSAOM  := $(shell sed -n 's/^\#define MARTINI_VERSAO "\([^"]*\)".*/\1/p' src/ps3/sistema.hpp)
CM       := ppu-gcc -mhard-float -mcpu=cell -O2 -Wall -I$(PPU)/include -I$(MODULO)

pacote: $(SAIDA)/MartiniLauncher.pkg
pasta: $(B)/pkg/USRDIR/EBOOT.BIN

$(B)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	@echo $<
	@ppu-g++ $(CXXF) -MMD -MP -c $< -o $@

$(B)/martini.elf: $(OBJ)
	@ppu-g++ $(MAQ) -Wl,--gc-sections $^ -L$(PPU)/lib -L/ps3dev/portlibs/ppu/lib $(LIBS) -o $@

$(B)/pkg/USRDIR/EBOOT.BIN: $(B)/martini.elf sfo.xml $(shell find pkg -type f) $(wildcard $(MODULO)/martini.sprx)
	@test -f $(MODULO)/martini.sprx || (echo 'Falta o módulo do menu: rode antes "make modulo" na imagem martini-modulo.'; exit 1)
	@rm -rf $(B)/pkg && mkdir -p $(B)/pkg && cp -r pkg/. $(B)/pkg/ && cp $(MODULO)/martini.sprx $(B)/pkg/USRDIR/
	@ppu-strip $< -o $(B)/martini.strip.elf
	@sprxlinker $(B)/martini.strip.elf
	@make_self_npdrm $(B)/martini.strip.elf $@ $(CONTEUDO) > $(B)/self.log
	@sfo.py --title "Martini Launcher" --appid $(ID) -f sfo.xml $(B)/pkg/PARAM.SFO

$(SAIDA)/MartiniLauncher.pkg: $(B)/pkg/USRDIR/EBOOT.BIN
	@mkdir -p $(SAIDA)
	@pkg.py --contentid $(CONTEUDO) $(B)/pkg/ $(B)/m.pkg > $(B)/pkg.log
	@package_finalize $(B)/m.pkg >> $(B)/pkg.log
	@cp $(B)/m.pkg $@
	@ls -la $@

.PHONY: modulo pacote pasta
modulo: $(MODULO)/martini.sprx
$(MODULO)/martini.sprx: src/residente/residente.c src/residente/xsetting.nids src/ps3/sistema.hpp src/core/opcoes.def
	@mkdir -p $(MODULO)
	@prxgen nids src/residente/xsetting.nids -o $(MODULO)/exports.h
	@printf '#define LIBRARY_NAME "xsetting"\n#define LIBRARY_SYMBOL __martini_xsetting_fnids\n#define LIBRARY_HEADER_1 0x2c000001\n#define LIBRARY_HEADER_2 0x0009\n' > $(MODULO)/config.h
	@$(CM) -mregnames -D__ASSEMBLY__ -Wa,-mcell -iquote $(MODULO) -c $(PPU)/share/prx-stub/exports.S -o $(MODULO)/xsetting.o
	@$(CM) -DVERSAO='"$(VERSAOM)"' -c $< -o $(MODULO)/residente.o
	@ppu-gcc -mhard-float -mcpu=cell $(MODULO)/residente.o $(MODULO)/xsetting.o $(PPU)/ppu/lib/lv2-prx-crt.o -nostartfiles -nostdlib -Wl,-q -Wl,--no-toc-optimize -Wl,--gc-sections -T $(PPU)/ppu/lib/lv2-prx.ld -L$(PPU)/lib -llv2 -lvsh -lio -lgcc -o $(MODULO)/martini.prx.elf
	@prxgen build $(MODULO)/martini.prx.elf -o $(MODULO)/martini.prx -q
	@prxgen check $(MODULO)/martini.prx > $(MODULO)/verificacao.txt || (cat $(MODULO)/verificacao.txt; exit 1)
	@make_sprx $(MODULO)/martini.prx $@ --pad
	@ls -la $@

-include $(OBJ:.o=.d)
