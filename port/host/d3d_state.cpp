/* port/host/d3d_state.cpp -- Direct3D 8 (Xbox) for the native port, second part: the device state the
   game sets and reads back (transforms, lights, material, viewport-independent state) and the shaders
   it creates, kept as the Xbox's library keeps them, for the renderer that will draw with them.
   Vertex shader handles are the shader's address with bit 0 set (as the Xbox's: a handle with bit 0
   clear is a fixed-function vertex format); pixel shader handles are the address of the shader. */
#include <xtl.h>
#include <string.h>
#include <stdlib.h>
#include "port_log.h"
#include "d3d_state.h"

PortD3DState g_d3d;

extern "C" {

void WINAPI D3DDevice_SetTransform(DWORD state, const D3DMATRIX *m) {
	if (state < D3DTS_MAX) g_d3d.transform[state] = *m;
}

void WINAPI D3DDevice_GetTransform(DWORD state, D3DMATRIX *m) {
	if (state < D3DTS_MAX) *m = g_d3d.transform[state];
	else memset(m, 0, sizeof *m);
}

HRESULT WINAPI D3DDevice_SetLight(DWORD index, const D3DLIGHT8 *light) {
	if (index >= PORT_MAX_LIGHTS) return D3DERR_INVALIDCALL;
	g_d3d.light[index] = *light;
	return S_OK;
}

HRESULT WINAPI D3DDevice_LightEnable(DWORD index, BOOL enable) {
	if (index >= PORT_MAX_LIGHTS) return D3DERR_INVALIDCALL;
	g_d3d.lightEnabled[index] = enable ? 1 : 0;
	return S_OK;
}

void WINAPI D3DDevice_SetMaterial(const D3DMATERIAL8 *m) { g_d3d.material = *m; }

// A vertex shader: its declaration (to the end token) and its program (the header word gives the
// instruction count: 4 words each)
HRESULT WINAPI D3DDevice_CreateVertexShader(const DWORD *decl, const DWORD *function, DWORD *handle, DWORD usage) {
	PortVertexShader *vs = (PortVertexShader *)calloc(1, sizeof(PortVertexShader));
	if (!vs) return E_OUTOFMEMORY;
	vs->usage = usage;
	if (decl) {
		DWORD n = 0;
		while (decl[n] != 0xFFFFFFFF && n < 1024) n++;
		vs->declaration = (DWORD *)malloc((n + 1) * sizeof(DWORD));
		if (vs->declaration) memcpy(vs->declaration, decl, (n + 1) * sizeof(DWORD));
		vs->declarationWords = n + 1;
	}
	if (function) {
		DWORD count = (function[0] >> 16) & 0xFFFF;   // the program's header: instruction count in the high word
		vs->functionWords = 1 + count * 4;
		vs->function = (DWORD *)malloc(vs->functionWords * sizeof(DWORD));
		if (vs->function) memcpy(vs->function, function, vs->functionWords * sizeof(DWORD));
	}
	*handle = (DWORD)(size_t)vs | 1;
	return S_OK;
}

void WINAPI D3DDevice_DeleteVertexShader(DWORD handle) {
	if (!(handle & 1)) return;
	PortVertexShader *vs = (PortVertexShader *)(size_t)(handle & ~1u);
	if (g_d3d.vertexShader == handle) g_d3d.vertexShader = 0;
	free(vs->declaration);
	free(vs->function);
	free(vs);
}

void WINAPI D3DDevice_SetVertexShader(DWORD handle) { g_d3d.vertexShader = handle; }

void WINAPI D3DDevice_SetVertexShaderConstant(INT reg, const void *data, DWORD count) {
	int r = reg + 96;   // the registers are -96..95 for a program; stored from 0
	if (r < 0 || r + (int)count > 192) return;
	memcpy(g_d3d.vsConstant[r], data, count * 16);
}

void WINAPI D3DDevice_SetShaderConstantMode(DWORD mode) { g_d3d.shaderConstantMode = mode; }

HRESULT WINAPI D3DDevice_CreatePixelShader(const D3DPIXELSHADERDEF *def, DWORD *handle) {
	D3DPIXELSHADERDEF *copy = (D3DPIXELSHADERDEF *)malloc(sizeof *copy);
	if (!copy) return E_OUTOFMEMORY;
	*copy = *def;
	*handle = (DWORD)(size_t)copy;
	return S_OK;
}

void WINAPI D3DDevice_DeletePixelShader(DWORD handle) {
	if (g_d3d.pixelShader == handle) g_d3d.pixelShader = 0;
	free((void *)(size_t)handle);
}

void WINAPI D3DDevice_SetPixelShader(DWORD handle) { g_d3d.pixelShader = handle; }

void WINAPI D3DDevice_SetPixelShaderConstant(DWORD reg, const void *data, DWORD count) {
	if (reg + count > 16) return;
	memcpy(g_d3d.psConstant[reg], data, count * 16);
}

void WINAPI D3DDevice_SetTexture(DWORD stage, D3DBaseTexture *t) {
	if (stage >= 4) return;
	if (t) D3DResource_AddRef(t);
	if (g_d3d.texture[stage]) D3DResource_Release(g_d3d.texture[stage]);
	g_d3d.texture[stage] = t;
}

void WINAPI D3DDevice_GetTexture2(DWORD stage, D3DBaseTexture **pp) {
	*pp = stage < 4 ? g_d3d.texture[stage] : NULL;
	if (*pp) D3DResource_AddRef(*pp);
}

void WINAPI D3DDevice_SetStreamSource(UINT stream, D3DResource *vb, UINT stride) {
	if (stream >= 16) return;
	g_d3d.stream[stream] = vb;
	g_d3d.streamStride[stream] = stride;
}

void WINAPI D3DDevice_SetIndices(D3DIndexBuffer *ib, UINT base) {
	g_d3d.indices = ib;
	g_d3d.baseVertexIndex = base;
}

}
