# MekaPS5 — Instalação no PS5 (título de home)

Pacote gerado: **`out_ps5/MekaPS5-PPSA99923.zip`** (15,7 MB) e a pasta
`out_ps5/PPSA99923/`.

- **titleId:** `PPSA99923`  ·  **Nome:** MekaPS5  ·  categoria: jogo
- Formato: título nativo PS5 (FSELF assinado) via pipeline **BlackBearRevived**
  (`eboot.bin` + `sce_module/libc.prx` + `sce_sys/`), instalado por
  **ShadowMountPlus** — aparece na home com ícone, fundo de seleção e tela de
  loading.

## Conteúdo do pacote (`PPSA99923/`)

```
eboot.bin                  programa (FSELF assinado) — integrity: valid
sce_module/libc.prx        runtime clean-room (validado em FW 6.02 e 12.70)
sce_sys/param.json         metadados do título
sce_sys/icon0.png          ícone 512x512
sce_sys/pic0.dds           fundo ao SELECIONAR na home (BC7 3840x2160)
sce_sys/pic1.dds           fundo da tela de LOADING (BC7 3840x2160)
assets/roms/*.sms          Alex Kidd, Phantasy Star, Sonic
assets/meka/               dados do Meka (meka.msg, meka.nam, Data/, BIOS)
```

## Pré-requisitos no console

- PS5 com jailbreak e **etaHEN** rodando.
- **ShadowMountPlus** (use v1.6beta16; **não** use v1.7alpha13fix1 — falha ao ler
  o param.json). kstuff enviado pelo ELF loader após o boot completo.
- Testado pelo projeto base em FW 6.02 e 12.70 (outros não garantidos).

## Passos

1. Extraia o ZIP. Ele contém a pasta `PPSA99923/` na raiz.
2. Por FTP, copie a pasta inteira para:
   ```
   /data/homebrew/PPSA99923/
   ```
   (ou `homebrew/PPSA99923/` num USB). Mantenha a pasta no lugar — o
   ShadowMountPlus usa-a como origem (nullfs).
3. Se `/data/shadowmount/config.ini` tiver qualquer linha `scanpath=`, adicione:
   ```
   scanpath=/data/homebrew
   ```
4. Inicie o ShadowMountPlus. O log deve mostrar `[REG] Installed NEW!` e o
   **MekaPS5** aparece na home (seção Jogos) com o ícone.
5. Abra o MekaPS5 → aparece o **seletor de ROM** (D-pad para navegar, **Cross**
   para jogar).

## Onde ficam saves/config

`/app0` é somente-leitura. O Meka grava config, saves de bateria e estados em:
```
/data/MekaPS5/
```
(criado automaticamente no primeiro boot).

## Reconstruir

```
docker run --rm -v "X:/MEKA PS5":/work -w /work/_vendor/bbr/ps5-native-app-boilerplate-main meka-ps5-fself:latest bash -c 'USE_CCACHE=0 make app'
```
Saída em `_vendor/bbr/ps5-native-app-boilerplate-main/dist/PPSA99923/`.

## Pendente: teste em runtime

O `eboot.bin` linka e passa na verificação de integridade, mas **ainda não foi
testado num PS5 real** (não há console nesta máquina). Pontos a observar no
primeiro boot:

- Stubs de GUI que retornam ponteiro (ex.: `Skins_GetCurrentSkin()` → NULL)
  podem ser desreferenciados pelo núcleo retido — pode dar crash.
- Caminho dos dados (`/app0/assets/meka`) e gravável (`/data/MekaPS5`).
- O seletor de ROM desenha via `PAL_VideoPresent`; conferir vídeo/entrada.

Se houver crash, o klog (TCP 3232 / klogsrv) do etaHEN mostra o ponto da falha.
