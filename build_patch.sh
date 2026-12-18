#!/bin/bash
# usbdsec-multi - variante XeBuild. Defina PPC_TOOLCHAIN com o prefixo do seu
# toolchain GCC PowerPC - ex.: /opt/gcc_ppc/bin/powerpc-eabi

mkdir -p build

for i in retail_17559 devkit_17489 retail_15574 retail_13604 retail_9199 retail_7258 retail_6717 retail_1888; do
   $PPC_TOOLCHAIN-as -mregnames --defsym $i=1 UsbdMultiPatchXeBuild.s -o build/UsbdMultiPatchXeBuild_$i.bin
   $PPC_TOOLCHAIN-objcopy build/UsbdMultiPatchXeBuild_$i.bin -S -O binary
done
