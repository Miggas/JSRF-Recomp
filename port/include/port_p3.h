/* port/include/port_p3.h -- the reciprocal estimates rcpss and rsqrtss as the Xbox's Pentium III gives
   them (port/src/P3Estimates.cpp). The instructions are approximations whose low bits differ between
   CPU makers: run as they are, an AMD CPU gives values the console never did. The game's own code
   (Jet2's inline asm, the matrix stack) goes through these instead. */
#ifndef PORT_P3_H
#define PORT_P3_H
#ifdef __cplusplus
extern "C" {
#endif
float port_p3_rcp(float x);
float port_p3_rsqrt(float x);
/* For inline asm: the float at [esp+4] is replaced by its estimate, and every register is kept */
void port_p3_rcpss(void);
void port_p3_rsqrtss(void);
#ifdef __cplusplus
}
#endif

/* In inline asm, in place of "rcpss r, r" and "rsqrtss r, r": the low lane replaced, the other three
   kept, as the instructions do */
#define P3_RCPSS(r) __asm sub esp, 16 __asm movups [esp], r __asm call port_p3_rcpss \
	__asm movups r, [esp] __asm add esp, 16
#define P3_RSQRTSS(r) __asm sub esp, 16 __asm movups [esp], r __asm call port_p3_rsqrtss \
	__asm movups r, [esp] __asm add esp, 16
#endif
