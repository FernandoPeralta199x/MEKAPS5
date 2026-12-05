# MekaPS5

Porte do emulador **[MEKA](http://www.smspower.org/meka)** para **PlayStation 5 com jailbreak** (etaHEN), empacotado como **título nativo de home PS5** (FSELF assinado) — com ícone, fundo de seleção e tela de carregamento próprios.

É um player enxuto ("só jogar"): seleção de ROM, vídeo, controle (DualSense) e som. As ferramentas de debug/GUI/editor de memória do Meka original ficam de fora.

**Máquinas suportadas pelo núcleo do Meka:** Sega Master System (SMS), Game Gear (GG), SG-1000 / SC-3000, ColecoVision, entre outras.

> ⚠️ Projeto para consoles com jailbreak, para uso com ROMs **que você mesmo possui**. Nenhuma ROM ou BIOS é distribuída neste repositório.

---

## Estado atual

| Área | Situação |
|------|----------|
| Boot do título (FSELF) | ✅ sem crashes |
| Entrada (DualSense via `scePad`) | ✅ funciona em runtime |
| Vídeo | ✅ apresentação **nativa via `sceVideoOut`** (o backend de framebuffer do SDL não funciona em título FSELF nativo) |
| Seletor de ROM | ✅ lê de `/data/MekaPS5/roms` (FTP) + bundle |
| Som | ⏳ em validação |
| Música de abertura (snd0.at9) | ⏳ pendente (arquivo ≤ 2 MiB com loop) |

---

## Requisitos

### Para jogar
- PS5 com jailbreak e **etaHEN**.
- **ShadowMountPlus** para registrar o título (ver [`INSTALL_PS5.md`](INSTALL_PS5.md)).
- Cliente **FTP** para copiar arquivos ao console.
- Suas **ROMs** (e, opcionalmente, BIOS).

### Para compilar
- **Docker**.
- Conexão com a internet no primeiro build (o pipeline baixa o SDK e as bibliotecas pacbrew).

---

## Compilar

O build usa duas imagens Docker: a do SDK (`ps5-payload-sdk` + clang/lld-18) e a do pipeline FSELF (ninja etc.).

**1. Construir as imagens** (uma vez):

```bash
docker build -t meka-ps5-sdk:latest   -f Dockerfile.ps5-sdk   .
docker build -t meka-ps5-fself:latest -f Dockerfile.ps5-fself .
```

**2. Compilar o título** (a partir da raiz do repositório):

```bash
# Windows (Git Bash) — ajuste o caminho do repositório:
MSYS_NO_PATHCONV=1 docker run --rm \
  -v "$(pwd)":/work \
  -w /work/_vendor/bbr/ps5-native-app-boilerplate-main \
  meka-ps5-fself:latest \
  bash -c 'make app'
```

No **primeiro** build, o boilerplate baixa automaticamente suas dependências para `_vendor/bbr/ps5-native-app-boilerplate-main/.deps/` (SDK + pacbrew, ~1,3 GB — **não** versionadas).

**Saída:**
- `_vendor/bbr/ps5-native-app-boilerplate-main/dist/PPSA99923/` — pasta do título (`eboot.bin`, `sce_module/`, `sce_sys/`, `assets/`).
- `_vendor/bbr/ps5-native-app-boilerplate-main/dist/PPSA99923.zip` — o mesmo, compactado para instalar.

> `titleId`: **PPSA99923** · nome: **MekaPS5**.

---

## Instalar e jogar

Passo a passo completo em [`INSTALL_PS5.md`](INSTALL_PS5.md). Resumo:

1. Por FTP, copie a pasta `PPSA99923/` para **`/data/homebrew/PPSA99923/`** no console.
2. Registre o título com o **ShadowMountPlus**.
3. Copie suas ROMs (ver abaixo) e abra o MekaPS5 pela home.

### ROMs e BIOS (não versionadas)

As ROMs e BIOS **não estão no repositório** (direito autoral). Forneça as suas:

- **ROMs:** copie por FTP para **`/data/MekaPS5/roms`** (a pasta é criada no primeiro boot). O seletor lê desta pasta — não é preciso reempacotar o título para trocar de jogo. Extensões: `.sms .gg .sg .sc .col .rom .zip .mv .bin`.
- **BIOS (opcional):** as imagens de BIOS do Meka (`rom_sms.rom`, `rom_smsj.rom`, `rom_coleco.rom`, `rom_sf7000.rom`) vão em `meka/Data/` antes de compilar, se você precisar delas.

### Controles (DualSense)

| Ação | Botão |
|------|-------|
| Mover / D-pad | D-pad ou analógico esquerdo |
| Botão 1 | Cross (ou Square) |
| Botão 2 | Circle (ou Triangle) |
| Start / Pause | Options |
| Reset | L1 + R1 |

---

## Estrutura do projeto

```
meka/srcs/                      Núcleo do Meka + camada PS5 (guardada por MEKA_SDL2)
  platform/sdl2/                PAL: vídeo (sceVideoOut), input (scePad),
                                seletor de ROM, áudio, logger, stubs
_vendor/bbr/ps5-native-app-boilerplate-main/
                                Boilerplate FSELF (BlackBearRevived), onde o build roda
  app/                          Cópia sincronizada das fontes do player
Dockerfile.ps5-sdk              Imagem do SDK (clang/lld-18 + ps5-payload-sdk)
Dockerfile.ps5-fself            Imagem do pipeline FSELF
PORTING_PS5.md                  Notas do porte (fatias, decisões técnicas)
INSTALL_PS5.md                  Instalação no console
```

---

## Diagnóstico

Sem acesso a klog/TCP, o player grava um log em **`/data/MekaPS5/mekaps5_log.txt`** (baixável por FTP), com os passos de vídeo (`[video/ps5]`), input (`[pad]`) e seletor (`[sel]`). Útil para investigar tela preta ou falha de carregamento.

---

## Créditos

**Porte PS5:** Fernando Peralta (com assistência de IA).

**Boilerplate FSELF:** [ps5-native-app-boilerplate](https://github.com/) da BlackBearReloaded/BlackBearRevived (GPL-3.0). Pesquisa de input validada em device: `ps5-native-gamepad-input-research`.

**MEKA (núcleo do emulador):**

```
Omar Cornut (Bock): Desenvolvimento principal, coordenação
Marat Fayzullin (RST38H): Núcleo de emulação do Z80
Mitsutaka Okazaki: Emulador Yamaha 2413 (EMU2413)
Maxim: Emulador de PSG
Ulrich Cordes / Marc Le Douarain: FDC765 (SF-7000)
DJRobX, Maxim Stephin (MaxSt), Dirk Stevens: blitters e filtros de vídeo
```

Meka original: <http://www.smspower.org/meka> · <https://github.com/ocornut/meka>

---

## Licença

O código do MEKA segue a licença do projeto original (ver `meka/`). O boilerplate FSELF é **GPL-3.0-or-later** (ver `_vendor/bbr/ps5-native-app-boilerplate-main/LICENSE`).
