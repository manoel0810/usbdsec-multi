# usbdsec-multi

Fork do [UsbdSecPatch](https://github.com/InvoxiPlayGames/UsbdSecPatch) (InvoxiPlayGames, MIT)
que permite usar **múltiplos controles USB de terceiros (clones/adaptadores) ao mesmo tempo**
no Xbox 360 RGH, eliminando o bug de *takeover* em que o segundo controle derruba o primeiro.

> **Estado:** **Testado e confirmado em hardware (18/12/2026)** no kernel retail **2.0.17559.0**
> (Corona RGH). Um controle sem fio genuíno no **Jogador 1 (anel 1)** + dois dongles GameSir
> (`3537:1040` e `3537:1098`) operando simultaneamente nos **Jogadores 2 e 3 (anéis 2 e 3)**.

---

## O problema resolvido

O `UsbdSecPatch` original libera o uso de controles USB não autenticados, mas na prática muitos
controles e adaptadores de terceiros só funcionam **um por vez**: ao conectar o segundo, o
primeiro para de responder e o segundo assume o mesmo jogador (*takeover*).

### Causa raiz (confirmada por engenharia reversa + memória ao vivo via XBDM)

1. **`WgcAddDevice` (`0x800F9828`, kernel 17559):**  
   Cada controle USB recebe um slot próprio no array `0x801A9500` (4 × `0x148` bytes). Dois
   dongles ocupam slots distintos (0 e 1) — não há colisão aqui.
2. **Requisição de serial/ID (`0x800F9DCC`–`0x800F9E14`):**  
   Ao final de `WgcAddDevice`, o kernel envia uma transferência de controle USB *vendor*
   (`bmRequestType = 0xC0`, `bRequest = 0x01`, `wValue = 0`, `wIndex = 0`, `wLength = 4`) e grava
   os 4 bytes retornados em `slot->0xB4` (`&0x801ED680[slot]`).
   - Em controles genuínos, esse valor é um ID único de unidade.
   - Em clones/adaptadores (ex.: GameSir `3537:1040` e `3537:1098`), ambos respondem com a
     **mesma constante não-nula `0x1E1E1E1E`** (observado em `0x801ED680` e `0x801ED684`).
3. **`WgcBindToUser` (`0x800F91C8`, kernel 17559):**  
   O kernel lê `r27 = *slot->0xB4` e calcula `r29 = 0x800D8560(usb_dev)` (ponteiro físico único
   do dispositivo/porta USB). Em `0x800F9274`–`0x800F927C`:
   ```ppc
   cmplwi cr6, r27, 0
   bne    cr6, 0x800F9280   ; se *slot->0xB4 != 0, ignora o fallback r29
   mr     r27, r29
   ```
   Como `0x1E1E1E1E != 0`, o kernel pula o *fallback* `r29` e entrega `r3 = 0x1E1E1E1E` para
   `DrvUserBindingCallback` (`0x8012BBD0` → `xam.xex` `0x816D9060` → `0x816D8CD8`).
4. **Deduplicação no `xam.xex` (`0x816D8CD8`):**  
   O XAM armazena esse ID de 32 bits em `piVar8[0]` de cada entrada da tabela de 4 usuários
   (`0x81AA3D90`, 4 × `0x40` bytes). Quando o segundo clone chega com o mesmo `0x1E1E1E1E`, o
   XAM interpreta como reconexão do primeiro e **sobrescreve o handle do mesmo jogador**.

---

## A correção (Patch 3)

No kernel retail **17559**, o Patch 3 substitui **uma única instrução (4 bytes)** em `WgcBindToUser`:

- **Endereço:** `0x800F9278` (`409A0008` `bne cr6, 0x800F9280` → `60000000` `nop`)
- **Efeito:** força a execução de `0x800F927C` (`mr r27, r29`) antes do `bl 0x8012BBD0`
  (`0x800F9298`), garantindo que o kernel sempre envie a identidade física única retornada por
  `0x800D8560(usb_dev)` — consistente também para headset (`0x80106460`) e chatpad (`0x800F7A18`)
  do mesmo dispositivo.

### Validação em hardware (18/12/2026)

Leitura ao vivo via XBDM após boot com `UsbdMultiPatch.xex` (`ENABLE_MULTICONTROLLER_PATCH 1`):

- `0x800D8748` (`UsbdIsDeviceAuthenticated`): `38600001 4E800020` (`li r3, 1; blr`)
- `0x800F98E0` (`WgcAddDevice`): `48000010` (`b +0x10`)
- `0x800F9278` (`WgcBindToUser`): `60000000` (`nop`)
- `0x801ED680`: `1E1E1E1E 1E1E1E1E` (ambos os dongles ainda retornam `0x1E1E1E1E` no USB)
- Tabela do XAM (`0x81AA3D90`):
  - **Jogador 1 (anel 1):** ID `0x90FE5150`, handle `0x10000000` (sem fio genuíno)
  - **Jogador 2 (anel 2):** ID `0xE1EBFA50`, handle `0x20000000` (1º dongle USB)
  - **Jogador 3 (anel 3):** ID `0xE1EBF3F0`, handle `0x20000001` (2º dongle USB)

---

## Compatibilidade de kernels

| Patch | Alvo | Kernels suportados |
|---|---|---|
| Patch 1 | `UsbdIsDeviceAuthenticated` → retorna `1` | `1888`, `6717`, `7258`, `9199`, `13604+` (incl. `17559` / `17489 devkit`) |
| Patch 2 | `WgcAddDevice` → pula checagem de interface | `1888`, `6717`, `7258`, `9199`, `13604`, `15574`, `17489 devkit`, `17559` |
| Patch 3 | `WgcBindToUser` → `nop` em `0x800F9278` (multi-controle) | **Retail `17559`** (em outros kernels, apenas Patches 1 e 2 são aplicados) |

Para compilar equivalente ao `UsbdSecPatch` original (sem Patch 3), defina
`#define ENABLE_MULTICONTROLLER_PATCH 0` em `UsbdMultiPatchPlugin.cpp`.

---

## Instalação e uso

1. Baixe `UsbdMultiPatch.xex` na página de *Releases* (ou compile conforme abaixo).
2. Copie `UsbdMultiPatch.xex` para a pasta `Plugins\` no HDD/USB do console.
3. Aponte o plugin no `launch.ini` do Dashlaunch (substituindo o `UsbdSecPatch.xex` se estiver em uso):
   ```ini
   [Plugins]
   plugin1 = Hdd:\Plugins\UsbdMultiPatch.xex
   ```
4. Reinicie o console e **conecte/reconecte os controles USB depois que o console ligar** (assim como no `UsbdSecPatch` original).

> Use por sua conta e risco — patches de kernel podem causar travamento em versões incompatíveis.

---

## Build

### Plugin Dashlaunch (`UsbdMultiPatch.xex`) — Windows + XDK

Requer o **Xbox 360 XDK** oficial (`XEDK` apontando para a raiz do SDK):

```bat
build_plugin.bat
```

Gera `UsbdMultiPatch.xex` na raiz da pasta.

### Variante XeBuild — toolchain GCC PowerPC

Defina `PPC_TOOLCHAIN` com o prefixo do toolchain (ex.: `powerpc-eabi`):

```bat
build_patch.bat
```
ou em Linux/MSYS2:
```bash
./build_patch.sh
```

---

## Arquivos

| Arquivo | Descrição |
|---|---|
| `UsbdMultiPatchPlugin.cpp` | Plugin Dashlaunch (`DllMain` + Patches 1, 2 e 3) |
| `UsbdMultiPatchXeBuild.s` | Variante XeBuild (Patches 1, 2 e Patch 3 para `retail_17559`) |
| `ppcasm.h` | Macros PowerPC / `POKE_*` (InvoxiPlayGames, WTFPL) |
| `build_plugin.bat` / `xex.xml` | Build do XEXDLL via XDK |
| `build_patch.bat` / `build_patch.sh` | Build dos patches XeBuild |
| `LICENSE.txt` | Licença MIT (mantendo o aviso original) |

---

## Créditos

- **InvoxiPlayGames / [UsbdSecPatch](https://github.com/InvoxiPlayGames/UsbdSecPatch):** Patches 1 e 2, estrutura do plugin, `ppcasm.h` e base do projeto (MIT).
- **Manoel Victor / projeto `btpad`:** engenharia reversa do *takeover* (`WgcAddDevice` / `WgcBindToUser` / `XAM`), verificação via XBDM em hardware e implementação do Patch 3.
