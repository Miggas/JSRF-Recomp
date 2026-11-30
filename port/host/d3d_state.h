/* port/host/d3d_state.h -- the Direct3D device state the host keeps (d3d_state.cpp). */
#ifndef PORT_D3D_STATE_H
#define PORT_D3D_STATE_H
#include <xtl.h>

#define PORT_MAX_LIGHTS 8

struct PortVertexShader {
	DWORD usage;
	DWORD *declaration;
	DWORD declarationWords;
	DWORD *function;
	DWORD functionWords;
};

struct PortD3DState {
	D3DMATRIX transform[D3DTS_MAX];
	D3DLIGHT8 light[PORT_MAX_LIGHTS];
	int lightEnabled[PORT_MAX_LIGHTS];
	D3DMATERIAL8 material;
	DWORD vertexShader, pixelShader, shaderConstantMode;
	float vsConstant[192][4];
	float psConstant[16][4];
	D3DBaseTexture *texture[4];
	D3DResource *stream[16];
	UINT streamStride[16];
	D3DIndexBuffer *indices;
	UINT baseVertexIndex;
};

extern PortD3DState g_d3d;
#endif
