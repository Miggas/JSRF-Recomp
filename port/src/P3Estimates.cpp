/* port/src/P3Estimates.cpp -- rcpss and rsqrtss with the Pentium III's results (port/include/port_p3.h).
   The tables and the special cases are the recomp's (jsrf_recomp/src/sse_p3.h), checked there against
   Intel's instructions over every input. */

#include "../include/port_p3.h"
#include "../../jsrf_recomp/src/sse_p3.h"
#include <string.h>

static inline float FromBits(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
static inline uint32_t ToBits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

extern "C" float port_p3_rcp(float x) { return FromBits(p3_rcp_bits(ToBits(x))); }
extern "C" float port_p3_rsqrt(float x) { return FromBits(p3_rsq_bits(ToBits(x))); }

/* The asm forms: p3_rcp_bits and p3_rsq_bits in general registers only, so that the caller's
   registers (the SSE ones above all) are kept without saving them. eax: x, edx: the result. */
extern "C" __declspec(naked) void port_p3_rcpss(void) {
__asm {
	push eax
	push ecx
	push edx
	mov eax, dword ptr [esp + 16]
	mov edx, eax
	and edx, 0x80000000             // s
	mov ecx, eax
	shr ecx, 23
	and ecx, 0xFF                   // e
	cmp ecx, 0xFF
	je rcp_inf_nan
	test ecx, ecx
	je rcp_zero
	neg ecx
	add ecx, 253                    // the result's exponent, 253 - e
	jle rcp_done                    // a denormal result: +-0
	shl ecx, 23
	or edx, ecx
	and eax, 0x7FFFFF
	shr eax, 12
	movzx eax, word ptr s_p3_rcp[eax * 2]
	shl eax, 11
	or edx, eax
	jmp rcp_done
rcp_inf_nan:
	test eax, 0x7FFFFF
	je rcp_done                     // +-inf: +-0
	mov edx, eax
	or edx, 0x400000                // NaN: quieted
	jmp rcp_done
rcp_zero:
	or edx, 0x7F800000              // +-0 and denormals: +-inf
rcp_done:
	mov dword ptr [esp + 16], edx
	pop edx
	pop ecx
	pop eax
	ret
}
}

extern "C" __declspec(naked) void port_p3_rsqrtss(void) {
__asm {
	push eax
	push ecx
	push edx
	mov eax, dword ptr [esp + 16]
	mov ecx, eax
	shr ecx, 23
	and ecx, 0xFF                   // e
	cmp ecx, 0xFF
	je rsq_inf_nan
	test ecx, ecx
	je rsq_zero
	test eax, eax
	js rsq_nan                      // negative: the default NaN
	sub ecx, 127                    // u
	mov edx, ecx
	and edx, 1                      // odd
	sub ecx, edx
	sar ecx, 1                      // k
	neg ecx
	add ecx, 126
	shl ecx, 23                     // the result's exponent, 126 - k
	shl edx, 10
	and eax, 0x7FFFFF
	shr eax, 13
	add eax, edx
	movzx eax, word ptr s_p3_rsq[eax * 2]
	shl eax, 11
	or ecx, eax
	mov edx, ecx
	jmp rsq_done
rsq_inf_nan:
	test eax, 0x7FFFFF
	je rsq_inf
	mov edx, eax
	or edx, 0x400000                // NaN: quieted
	jmp rsq_done
rsq_inf:
	test eax, eax
	js rsq_nan                      // -inf: the default NaN
	xor edx, edx                    // +inf: 0
	jmp rsq_done
rsq_zero:
	mov edx, eax
	and edx, 0x80000000
	or edx, 0x7F800000              // +-0 and denormals: +-inf
	jmp rsq_done
rsq_nan:
	mov edx, 0xFFC00000
rsq_done:
	mov dword ptr [esp + 16], edx
	pop edx
	pop ecx
	pop eax
	ret
}
}
