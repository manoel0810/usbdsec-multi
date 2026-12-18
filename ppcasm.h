/*
    ppcasm.h by InvoxiPlayGames, 2021
    WTFPL License

    Reutilizado sem alterações no fork usbdsec-multi.
*/

#include <stdint.h>

// Poke values
#define POKE_8(addr, val)   do { *(uint8_t*)(addr) = (uint8_t)(val); } while (0)
#define POKE_16(addr, val)  do { *(uint16_t*)(addr) = (uint16_t)(val); } while (0)
#define POKE_32(addr, val)  do { *(uint32_t*)(addr) = (uint32_t)(val); } while (0)

// PowerPC instructions!
#define ADDI(dest, src, val)  (0x38000000 + ((uint8_t)dest << 21) + ((uint8_t)src << 16) + ((uint16_t)val))
#define ADDIS(dest, src, val) (0x3C000000 + ((uint8_t)dest << 21) + ((uint8_t)src << 16) + ((uint16_t)val))
#define ORI(dest, src, val)   (0x60000000 + ((uint8_t)dest << 21) + ((uint8_t)src << 16) + ((uint16_t)val))
#define ORIS(dest, src, val)  (0x64000000 + ((uint8_t)dest << 21) + ((uint8_t)src << 16) + ((uint16_t)val))
#define B(dest, src)          (0x48000000 + (((uint32_t)(dest) - (uint32_t)(src)) & 0x3ffffff))

// PowerPC shorthand instructions!
#define LI(dest, val)  ADDI(dest, 0, val)
#define LIS(dest, val) ADDIS(dest, 0, val)
#define BL(dest, src)  B(dest, src) + 1
#define NOP            ORI(0, 0, 0)

// PowerPC instructions 2: This time it's hardcoded
#define BLR   0x4e800020
#define BCTR  0x4e800420
#define BLRL  BLR+1
#define BCTRL BCTR+1

// Poke branches
#define POKE_B(addr, dest)  POKE_32(addr, B(dest, addr))
#define POKE_BL(addr, dest) POKE_32(addr, BL(dest, addr))
#define POKE_NOP(addr) POKE_32(addr, NOP)

/* Extras do fork -------------------------------------------------------- */

/* mtctr rX / bctr — necessários para um salto longo (fora do alcance de B,
   que é +-32 MB). O plugin carrega em 0x91DF0000, longe do kernel, então um
   hook que chama de volta o plugin precisa de lis+ori+mtctr+bctr. */
#define MTCTR(src)  (0x7C0903A6 + ((uint8_t)(src) << 21))
#define MFLR(dest)  (0x7C0802A6 + ((uint8_t)(dest) << 21))
#define MTLR(src)   (0x7C0803A6 + ((uint8_t)(src) << 21))

/* Encoders extras usados pelo PATCH 3 (hook de chegada). */
#define LWZ(dest, off, base)  (0x80000000u + ((uint8_t)(dest) << 21) + ((uint8_t)(base) << 16) + ((uint16_t)(off)))
#define STW(src, off, base)   (0x90000000u + ((uint8_t)(src)  << 21) + ((uint8_t)(base) << 16) + ((uint16_t)(off)))
#define STWU(src, off, base)  (0x94000000u + ((uint8_t)(src)  << 21) + ((uint8_t)(base) << 16) + ((uint16_t)(off)))
/* mr rD, rS == or rD, rS, rS */
#define OR(dest, srcA, srcB)     (0x7C000378u + ((uint8_t)(srcA) << 21) + ((uint8_t)(dest) << 16) + ((uint8_t)(srcB) << 11))
#define OR_DOT(dest, srcA, srcB) (OR(dest, srcA, srcB) + 1)
#define MR(dest, src)            OR(dest, src, src)
/* bne cr0, <deslocamento em bytes a partir desta instrucao> (BO=4, BI=2) */
#define BNE_CR0(disp)         (0x40820000u + ((uint32_t)(disp) & 0xFFFCu))
#define BCTR_                 0x4E800420u
#define BCTRL_                0x4E800421u

/* metades alta/baixa para lis+ori de um endereco absoluto (ori e OR, nao soma,
   entao nao precisa do ajuste de sinal do +0x8000). */
#define HI16(x)  (((uint32_t)(x) >> 16) & 0xFFFF)
#define LO16(x)  ((uint32_t)(x) & 0xFFFF)
