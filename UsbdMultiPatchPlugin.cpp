/*
    usbdsec-multi - UsbdMultiPatchPlugin.cpp

    Fork de UsbdSecPatch (InvoxiPlayGames, MIT). Ver LICENSE.txt.

    O UsbdSecPatch original faz dois patches que permitem usar controles USB de
    terceiros (clones) no Xbox 360:
      1) UsbdIsDeviceAuthenticated -> sempre retorna verdadeiro;
      2) WgcAddDevice -> pula o teste da interface de seguranca que falta nos
         firmwares de clone.

    Esse fork MANTEM os dois patches e ACRESCENTA um terceiro, cujo objetivo e
    permitir MAIS DE UM controle de terceiro ao mesmo tempo.

    Por que o original so aceita um de cada vez
    -------------------------------------------
    (Investigado por engenharia reversa no kernel retail 17559, xam_unpacked
    17559 e memoria ao vivo via XBDM; detalhes em ../btpad/PLANO.md.)

    - WgcAddDevice (0x800F9828) poe cada dongle num SLOT separado do kernel
      (array em 0x801A9500, 4 slots x 0x148 bytes). Isso NAO colide.
    - No fim de WgcAddDevice (0x800F9DCC..0x800F9E14), o kernel envia o request
      USB vendor 0xC0 0x01 (4 bytes) e grava a resposta em slot->0xB4
      (&0x801ED680[slot]). Em controles genuinos isso retorna o serial unico
      de 32 bits; nos dongles GameSir (3537:1040 e 3537:1098), AMBOS respondem
      com a mesma constante 0x1E1E1E1E (medido ao vivo em 0x801ED680/84).
    - Em WgcBindToUser (0x800F91C8), o kernel le r27 = *slot->0xB4 e chama
      r29 = 0x800D8560(usb_dev) (ponteiro fisico unico do dispositivo USB).
      Em 0x800F9274-0x800F927C:
          cmplwi cr6, r27, 0
          bne    cr6, 0x800F9280
          mr     r27, r29
      Como 0x1E1E1E1E != 0, o fallback para r29 e pulado e o kernel passa
      r3 = 0x1E1E1E1E para DrvUserBindingCallback (0x8012BBD0 -> xam 0x816D9060
      -> 0x816D8CD8).
    - No XAM (0x816D8CD8), cada usuario em 0x81AA3D90 guarda esse ID em
      piVar8[0]. Quando o 2o clone chega com o mesmo ID (0x1E1E1E1E), o XAM
      acha que e o 1o controle reconectando e sobrescreve o handle do mesmo
      jogador (takeover).

    A correcao deste fork
    ---------------------
    Patch 3 (4 bytes no kernel, sem code cave no XAM):
    Em WgcBindToUser (0x800F9278 no kernel retail 17559), trocar o desvio
    `bne cr6, 0x800F9280` (0x409A0008) por `nop` (0x60000000). Assim o kernel
    SEMPRE executa `mr r27, r29` (0x800F927C), usando a identidade fisica unica
    retornada por 0x800D8560(usb_dev) — consistente entre gamepad, headset e
    chatpad do mesmo dispositivo, e distinta entre quaisquer dois dongles.
*/

#include <xtl.h>
#include "ppcasm.h"

/* ====================================================================== */
/* Enderecos por versao de kernel (iguais ao UsbdSecPatch; confirmados por */
/* RE no 17559).                                                          */
/* ====================================================================== */

// bne (ou beq em 6717-9199) apos UsbdGetEndpointDescriptor(device, 0, 3, 1)
#define WGCADDDEVICE_INST_17559      0x800F98E0
#define WGCADDDEVICE_INST_17489_DEV  0x801341F4
#define WGCADDDEVICE_INST_15574      0x800F9BD0
#define WGCADDDEVICE_INST_13604      0x800F75D0
#define WGCADDDEVICE_INST_9199       0x800ED7DC
#define WGCADDDEVICE_INST_7258       0x800E618C
#define WGCADDDEVICE_INST_6717       0x800E48A4
#define WGCADDDEVICE_INST_1888       0x800B862C

// UsbdIsDeviceAuthenticated (9199 e anteriores nao tem ordinal 745)
#define USBDISDEVICEAUTHENTICATED_9199 0x800CF280
#define USBDISDEVICEAUTHENTICATED_7258 0x800C7128
#define USBDISDEVICEAUTHENTICATED_6717 0x800C5950
#define USBDISDEVICEAUTHENTICATED_1888 0x800A0A08

// assercao em WgcBindToUser no kernel devkit 17489
#define WGCBINDTOUSER_INST_17489_DEV 0x801331F0

/* ====================================================================== */
/* PATCH 3 (fork): identidade fisica unica em WgcBindToUser.              */
/* ====================================================================== */
//
// PONTO DE INJECAO CONFIRMADO (kernel retail 17559 + XAM + XBDM ao vivo):
//
// Em WgcBindToUser (0x800F91C8):
//   0x800F9234: bl 0x800D8560        ; r29 = ponteiro fisico unico do USB
//   0x800F9268: lwz r11, 0x94(r31)   ; URB 0xC0 0x01 ainda pendente?
//   0x800F926C: cmplwi cr6, r11, 0
//   0x800F9270: bne cr6, 0x800F927C  ; se pendente -> usa r29
//   0x800F9274: cmplwi cr6, r27, 0   ; r27 = *0x801ED680[slot] (0x1E1E1E1E nos clones)
//   0x800F9278: bne cr6, 0x800F9280  ; <--- PATCH: NOP -> cai sempre em mr r27, r29
//   0x800F927C: mr r27, r29
//   0x800F9298: bl 0x8012BBD0        ; DrvUserBindingCallback(r27, 0x20000000|slot, ...)
//
// Nota sobre a tentativa anterior (0x816F11B0 / cave 0x81A0C0E0):
//   O dump dumps/xam_17559.bin tinha deslocamento de -0x68000 bytes; o codigo
//   em 0x816F11B0 correspondia a 0x817591B0 (funcao de rede/XNet, nao input) e
//   0x81A0C0E0 era codigo ativo no XAM. Alem disso, a build estava com flag 0.
#define ENABLE_MULTICONTROLLER_PATCH 1

// bne cr6, 0x800F9280 (0x409A0008) em WgcBindToUser no kernel retail 17559.
#define WGCBINDTOUSER_ID_INST_17559 0x800F9278

/* ====================================================================== */
/* Structs do kernel (do UsbdSecPatch original).                          */
/* ====================================================================== */

typedef struct _XBOX_KRNL_VERSION {
	WORD Major;
	WORD Minor;
	WORD Build;
	WORD Qfe;
} XBOX_KRNL_VERSION, *PXBOX_KRNL_VERSION;

typedef struct _UNICODE_STRING {
	USHORT Length;
	USHORT MaximumLength;
	PWSTR  Buffer;
} UNICODE_STRING, *PUNICODE_STRING;

typedef struct _STRING {
	USHORT Length;
	USHORT MaximumLength;
	PCHAR Buffer;
} STRING, *PSTRING;

typedef struct _LDR_DATA_TABLE_ENTRY {
	LIST_ENTRY InLoadOrderLinks;
	LIST_ENTRY InClosureOrderLinks;
	LIST_ENTRY InInitializationOrderLinks;
	PVOID NtHeadersBase;
	PVOID ImageBase;
	DWORD SizeOfNtImage;
	UNICODE_STRING FullDllName;
	UNICODE_STRING BaseDllName;
	DWORD Flags;
	DWORD SizeOfFullImage;
	PVOID EntryPoint;
	WORD LoadCount;
	WORD ModuleIndex;
	PVOID DllBaseOriginal;
	DWORD CheckSum;
	DWORD ModuleLoadFlags;
	DWORD TimeDateStamp;
	PVOID LoadedImports;
	PVOID XexHeaderBase;
	union {
		STRING LoadFileName;
		struct {
			PVOID ClosureRoot;
			PVOID TraversalParent;
		} asEntry;
	} inf;
} LDR_DATA_TABLE_ENTRY, *PLDR_DATA_TABLE_ENTRY;

// imports do kernel que normalmente nao sao expostos
EXTERN_C {
	VOID DbgPrint(const char* s, ...);
	DWORD XexGetModuleHandle(PCSTR moduleName, PHANDLE hand);
	DWORD XexGetProcedureAddress(HANDLE hand, DWORD dwOrdinal, PVOID Address);
	extern PXBOX_KRNL_VERSION XboxKrnlVersion;
}

/* ====================================================================== */
/* PATCH 3: instalacao em WgcBindToUser.                                  */
/* ====================================================================== */

// Coerencia de cache para codigo auto-modificado no Xenon: descarrega a dcache
// para a RAM (dcbst + sync) e sincroniza o pipeline (isync). Nao invalida a
// icache: o XDK nao expoe __icbi. Funciona porque WgcBindToUser ainda nao roda
// para controles USB no momento em que o plugin carrega.
static void FlushCacheRange(void *addr, int len)
{
	const void *base = (const void *)addr;
	int i;
	for (i = 0; i < len; i += 32) __dcbst(i, base);
	__sync();
	__emit(0x4C00012C); // isync
}

static bool InstallMultiControllerPatch(bool isDevkit)
{
#if ENABLE_MULTICONTROLLER_PATCH
	if (isDevkit || XboxKrnlVersion->Build != 17559) {
		DbgPrint("usbdsec-multi | patch 3 so mapeado p/ retail 17559 (kernel %i, devkit %i)\n",
		         XboxKrnlVersion->Build, isDevkit ? 1 : 0);
		return false;
	}

	POKE_NOP(WGCBINDTOUSER_ID_INST_17559);
	FlushCacheRange((void *)WGCBINDTOUSER_ID_INST_17559, 4);

	DbgPrint("usbdsec-multi | patch 3 instalado: NOP em 0x%08X (WgcBindToUser)\n",
	         WGCBINDTOUSER_ID_INST_17559);
	return true;
#else
	DbgPrint("usbdsec-multi | patch 3 (multi-controle) desativado nesta build\n");
	return false;
#endif
}

/* ====================================================================== */
/* Entry point.                                                           */
/* ====================================================================== */

BOOL APIENTRY DllMain(HANDLE hInstDLL, DWORD dwReason, LPVOID lpReserved) {
	HANDLE hKernel = NULL;
	PDWORD pdwUsbdAuthFunction = NULL;
	bool isDevkit = *(uint32_t*)(0x8010D334) == 0x00000000;

	if (dwReason == DLL_PROCESS_ATTACH) {

		/* ---- PATCH 1: UsbdIsDeviceAuthenticated -> retorna true ---- */
		if (XboxKrnlVersion->Build >= 13604) {
			XexGetModuleHandle("xboxkrnl.exe", &hKernel);
			XexGetProcedureAddress(hKernel, 745, &pdwUsbdAuthFunction);
		} else if (XboxKrnlVersion->Build == 9199) {
			pdwUsbdAuthFunction = (PDWORD)USBDISDEVICEAUTHENTICATED_9199;
		} else if (XboxKrnlVersion->Build == 7258) {
			pdwUsbdAuthFunction = (PDWORD)USBDISDEVICEAUTHENTICATED_7258;
		} else if (XboxKrnlVersion->Build == 6717) {
			pdwUsbdAuthFunction = (PDWORD)USBDISDEVICEAUTHENTICATED_6717;
		} else if (XboxKrnlVersion->Build == 1888) {
			pdwUsbdAuthFunction = (PDWORD)USBDISDEVICEAUTHENTICATED_1888;
		}

		DbgPrint("usbdsec-multi | UsbdIsDeviceAuthenticated em %p\n", pdwUsbdAuthFunction);
		if (pdwUsbdAuthFunction == NULL)
			goto end;
		pdwUsbdAuthFunction[0] = LI(3, 1);
		pdwUsbdAuthFunction[1] = BLR;

		/* ---- PATCH 2: WgcAddDevice -> pula o teste da interface ---- */
		if (isDevkit && XboxKrnlVersion->Build >= 17489) {
			POKE_B(WGCADDDEVICE_INST_17489_DEV, WGCADDDEVICE_INST_17489_DEV + 0x10);
			// evita assercao em WgcBindToUser (ex.: Mayflash Magic-NS)
			POKE_NOP(WGCBINDTOUSER_INST_17489_DEV);
		} else if (XboxKrnlVersion->Build == 1888) {
			POKE_B(WGCADDDEVICE_INST_1888, WGCADDDEVICE_INST_1888 + 0x4);
		} else if (XboxKrnlVersion->Build == 6717) {
			POKE_B(WGCADDDEVICE_INST_6717, WGCADDDEVICE_INST_6717 + 0x4);
		} else if (XboxKrnlVersion->Build == 7258) {
			POKE_B(WGCADDDEVICE_INST_7258, WGCADDDEVICE_INST_7258 + 0x4);
		} else if (XboxKrnlVersion->Build == 9199) {
			POKE_B(WGCADDDEVICE_INST_9199, WGCADDDEVICE_INST_9199 + 0x4);
		} else if (XboxKrnlVersion->Build == 13604) {
			POKE_B(WGCADDDEVICE_INST_13604, WGCADDDEVICE_INST_13604 + 0x10);
		} else if (XboxKrnlVersion->Build == 15574) {
			POKE_B(WGCADDDEVICE_INST_15574, WGCADDDEVICE_INST_15574 + 0x10);
		} else if (XboxKrnlVersion->Build == 17559) {
			POKE_B(WGCADDDEVICE_INST_17559, WGCADDDEVICE_INST_17559 + 0x10);
		} else {
			DbgPrint("usbdsec-multi | nao patcheando WgcAddDevice: kernel %i\n", XboxKrnlVersion->Build);
		}

		/* ---- PATCH 3 (fork): identidade unica por USB em WgcBindToUser ---- */
		InstallMultiControllerPatch(isDevkit);

end:
		((LDR_DATA_TABLE_ENTRY *)hInstDLL)->LoadCount = 1;
		return FALSE;
	}
	return TRUE;
}
