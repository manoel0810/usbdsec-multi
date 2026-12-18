# UsbdMultiPatchXeBuild.s - variante XeBuild do usbdsec-multi
# Fork de UsbdSecPatch (InvoxiPlayGames, MIT). Ver LICENSE.txt.
#
# Mantem os dois patches do original e acrescenta o patch 3 (identidade fisica
# unica em WgcBindToUser) para o kernel retail 17559.

.set KERNEL_VIRT_BASE, 0x80000000

# enderecos por versao
.ifdef retail_1888
	.set UsbdIsDeviceAuthenticated, 0x800A0A08
	.set WgcAddDevice_bne, 0x800B862C
	.set WgcAddDevice_BranchLocation, 0x4
.endif

.ifdef retail_6717
	.set UsbdIsDeviceAuthenticated, 0x800C5950
	.set WgcAddDevice_bne, 0x800E48A4
	.set WgcAddDevice_BranchLocation, 0x4
.endif

.ifdef retail_7258
	.set UsbdIsDeviceAuthenticated, 0x800C7128
	.set WgcAddDevice_bne, 0x800E618C
	.set WgcAddDevice_BranchLocation, 0x4
.endif

.ifdef retail_9199
	.set UsbdIsDeviceAuthenticated, 0x800CF280
	.set WgcAddDevice_bne, 0x800ED7DC
	.set WgcAddDevice_BranchLocation, 0x4
.endif

.ifdef retail_13604
	.set UsbdIsDeviceAuthenticated, 0x800D8A78
	.set WgcAddDevice_bne, 0x800F75D0
	.set WgcAddDevice_BranchLocation, 0x10
.endif

.ifdef retail_15574
	.set UsbdIsDeviceAuthenticated, 0x800D90D8
	.set WgcAddDevice_bne, 0x800F9BD0
	.set WgcAddDevice_BranchLocation, 0x10
.endif

.ifdef devkit_17489
	.set UsbdIsDeviceAuthenticated, 0x801051B8
	.set WgcAddDevice_bne, 0x801341F4
	.set WgcAddDevice_BranchLocation, 0x10
	.set WgcBindToUserNop, 0x801331F0
.endif

.ifdef retail_17559
	.set UsbdIsDeviceAuthenticated, 0x800D8748
	.set WgcAddDevice_bne, 0x800F98E0
	.set WgcAddDevice_BranchLocation, 0x10
	.set WgcBindToUser_bne, 0x800F9278
.endif

# PATCH 1 - UsbdIsDeviceAuthenticated reporta todos como autenticados
.long UsbdIsDeviceAuthenticated - KERNEL_VIRT_BASE
.long (UsbdAuthPatchEnd - UsbdAuthPatchStart) / 4
UsbdAuthPatchStart:
li r3, 1
blr
UsbdAuthPatchEnd:

# PATCH 2 - WgcAddDevice, pula o teste da interface
.long WgcAddDevice_bne - KERNEL_VIRT_BASE
.long (WgcIntPatchEnd - WgcIntPatchStart) / 4
WgcIntPatchStart:
b WgcAddDevice_BranchLocation
WgcIntPatchEnd:

.ifdef devkit_17489
.long WgcBindToUserNop - KERNEL_VIRT_BASE
.long (WgcBindToUserNopEnd - WgcBindToUserNopStart) / 4
WgcBindToUserNopStart:
nop
WgcBindToUserNopEnd:
.endif

# PATCH 3 (fork) - WgcBindToUser (retail 17559): forca fallback r27 = r29
# (ponteiro fisico unico do dispositivo USB retornado por 0x800D8560) em vez
# de aceitar o ID 0x1E1E1E1E devolvido pelos clones na req 0xC0 0x01.
.ifdef retail_17559
.long WgcBindToUser_bne - KERNEL_VIRT_BASE
.long (WgcBindIdPatchEnd - WgcBindIdPatchStart) / 4
WgcBindIdPatchStart:
nop
WgcBindIdPatchEnd:
.endif
