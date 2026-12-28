# Ambiente de compilação do Martini Launcher.
#
# Segue a receita do CI do Apollo Save Tool, que roda em console real: SDK
# PSL1GHT com bibliotecas (pacote de 2020) mais mbedTLS, cURL e tiny3d novos.
# O pacote oficial do ps3dev traz só os compiladores, sem SDK nem bibliotecas.

FROM ubuntu:22.04 AS base
ENV PS3DEV=/ps3dev PSL1GHT=/ps3dev
ENV PATH=/ps3dev/bin:/ps3dev/ppu/bin:/ps3dev/spu/bin:$PATH
RUN apt-get update && apt-get install -y --no-install-recommends \
      ca-certificates curl wget make patch bzip2 xz-utils git \
      python2.7 python3 libelf1 g++ zip \
    && rm -rf /var/lib/apt/lists/*
RUN curl -fsSL https://github.com/bucanero/ps3toolchain/releases/download/ubuntu-latest-fad3b5fb/ps3dev-ubuntu-latest-2020-08-31.tar.gz | tar xz -C / \
 && curl -fsSL https://github.com/ps3dev/PSL1GHT/raw/master/ppu/include/sysutil/sysutil.h -o /ps3dev/ppu/include/sysutil/sysutil.h

# As ferramentas que assinam o executável foram feitas para o OpenSSL 1.1, que o 22.04 não tem.
FROM ubuntu:20.04 AS openssl11
RUN apt-get update && apt-get install -y --no-install-recommends libssl1.1

FROM base AS tiny3d
RUN git clone --depth 1 https://github.com/wargio/tiny3D /tmp/tiny3d \
 && mkdir /saida && touch /tmp/marca \
 && make -C /tmp/tiny3d/lib install \
 && cd /ps3dev && find . -newer /tmp/marca -type f | tar cf /saida/tiny3d.tar -T -

# SDK aberto de 2026, só para o módulo residente (src/residente): o de 2020 não gera .sprx para o
# menu do PS3. Fica em um estágio à parte porque o compilador dele exige um sistema mais novo.
# Uso: docker build --target modulo -t martini-modulo docker
FROM ubuntu:24.04 AS modulo
ENV PS3DEV=/ps3dev PSL1GHT=/ps3dev
ENV PATH=/ps3dev/bin:/ps3dev/ppu/bin:$PATH
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates curl make libssl3t64 && rm -rf /var/lib/apt/lists/*
RUN curl -fsSL https://github.com/ps3dev/ps3dev/releases/download/nightly-2026-12-18/ps3dev-linux-X64.tar.gz -o /tmp/sdk.tgz \
 && echo "3bba4b949e1c01f6bda368faab309045af54799ee971e955f81dc5d0a3faa929  /tmp/sdk.tgz" | sha256sum -c \
 && tar xzf /tmp/sdk.tgz -C / --exclude=ps3dev/portlibs --exclude='ps3dev/spu/*' && rm /tmp/sdk.tgz
WORKDIR /projeto

FROM base
WORKDIR /tmp
RUN curl -fsSL https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-2.28.10/mbedtls-2.28.10.tar.bz2 | tar xj \
 && curl -fsSL https://github.com/bucanero/ps3libraries/raw/refs/heads/master/patches/mbedtls-2.28.10.patch -o mbedtls.patch \
 && cd mbedtls-2.28.10 && patch -p1 < ../mbedtls.patch \
 && cd library && chmod +x ps3-build.sh && ./ps3-build.sh \
 && cp lib*.a /ps3dev/portlibs/ppu/lib/ && cp -R ../include/mbedtls /ps3dev/portlibs/ppu/include/
RUN curl -fsSL https://gist.github.com/bucanero/c0b3e143657df54f28e2027abca13c71/raw/e0f879ba4ac6a29f03f024b58084a5fa95ed1a57/curl-ps3-build.sh -o curl.sh \
 && chmod +x curl.sh && MAKEFLAGS=-j6 ./curl.sh > /tmp/curl.log 2>&1 || (tail -60 /tmp/curl.log; exit 1)
COPY --from=tiny3d /saida/tiny3d.tar /tmp/
RUN tar xf /tmp/tiny3d.tar -C /ps3dev && rm -rf /tmp/*
COPY --from=openssl11 /usr/lib/x86_64-linux-gnu/libcrypto.so.1.1 /usr/lib/x86_64-linux-gnu/
WORKDIR /projeto
