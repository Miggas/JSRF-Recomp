/* port/src/MUSASHI/MatrixStack.cpp -- MUSASHI's matrix stack (MatrixStack.asm and MatrixQuaternions.asm
   of the decompilation) in C++ for the native port.

   Each function does the same SSE operations, in the same order, as the assembly, through the
   compiler's intrinsics, so the results are the same to the bit. rcpss and rsqrtss (LookAt and
   InverseMatrix use the approximations, not a division) are the Pentium III's (port_p3.h): the host's
   own differ on AMD CPUs. The matrices
   are rows of four floats, 16-byte aligned; a vector v is transformed as v.x*row0 + v.y*row1 +
   v.z*row2 + row3. Build with SSE math and no contraction (-msse2 -mfpmath=sse -ffp-contract=off). */

#include "../../jet2/src/MUSASHI/MMatrix.hpp"
#include "../../jet2/src/MUSASHI/MMath.hpp"
#include <xmmintrin.h>
#include <port_p3.h>

extern float * * g_lplpCurrentMatrix;
extern float * g_lpMatrixStackBase;
extern float g_MMatrixScratchVectors[2][4];
extern const DWORD g_fNegZeros[];
extern const float g_fThrees[];
extern MGLSINCOS * s_lpSinCosTable;

static inline float * Current() { return *g_lplpCurrentMatrix; }
static inline __m128 Row(const float * m, int i) { return _mm_load_ps(m + 4 * i); }
static inline void SetRow(float * m, int i, __m128 v) { _mm_store_ps(m + 4 * i, v); }
static inline __m128 Splat(float f) { return _mm_set1_ps(f); }
static inline __m128 SplatLane0(__m128 v) { return _mm_shuffle_ps(v, v, 0x00); }
static inline float Lane(__m128 v, int i) { float f[4]; _mm_storeu_ps(f, v); return f[i]; }

// The table entry of a 16-bit angle: the byte offset (angle >> 1) & 0x7FF8 into the sine/cosine table
static inline const MGLSINCOS * SinCos(int angle) {
	return (const MGLSINCOS *)((const char *)s_lpSinCosTable + ((angle >> 1) & 0x7FF8));
}

// x*row0 + y*row1 + z*row2 (+ row3), summed in the assembly's order
static inline __m128 Combine3(const float * m, float x, float y, float z) {
	__m128 a = _mm_mul_ps(Splat(x), Row(m, 0));
	__m128 b = _mm_mul_ps(Splat(y), Row(m, 1));
	__m128 c = _mm_mul_ps(Splat(z), Row(m, 2));
	return _mm_add_ps(_mm_add_ps(a, b), c);
}
static inline __m128 Point(const float * m, float x, float y, float z) {
	__m128 a = _mm_mul_ps(Splat(x), Row(m, 0));
	__m128 b = _mm_mul_ps(Splat(y), Row(m, 1));
	__m128 c = _mm_mul_ps(Splat(z), Row(m, 2));
	return _mm_add_ps(_mm_add_ps(a, Row(m, 3)), _mm_add_ps(b, c));
}

static void SetIdentityRows(float * m, int rows) {
	for (int i = 0; i < rows; i++)
		for (int j = 0; j < 4; j++) m[4 * i + j] = (i == j) ? 1.0f : 0.0f;
}

void IdentityMatrix() { SetIdentityRows(Current(), 4); }

void __fastcall LoadMatrix(float * m) {
	float * c = Current();
	for (int i = 0; i < 4; i++) SetRow(c, i, _mm_loadu_ps(m + 4 * i));
}

void __fastcall StoreMatrix(float * out) {
	float * c = Current();
	for (int i = 0; i < 4; i++) _mm_storeu_ps(out + 4 * i, Row(c, i));
}

float * GetCurrentMatrixPointer() { return Current(); }

void __fastcall PushMatrix() {
	float * old = *g_lplpCurrentMatrix;
	float * top = old + 16;
	*g_lplpCurrentMatrix = top;
	for (int i = 0; i < 4; i++) SetRow(top, i, Row(old, i));
}

void PushIdentityMatrix() {
	*g_lplpCurrentMatrix += 16;
	SetIdentityRows(*g_lplpCurrentMatrix, 4);
}

void __fastcall PopMatrix() { *g_lplpCurrentMatrix -= 16; }

void SetTranslateTransformed(float x, float y, float z) {
	float * c = Current();
	SetRow(c, 3, Point(c, x, y, z));
}

void __fastcall SetTranslateTransformedCoord(float * v) {
	float * c = Current();
	SetRow(c, 3, Point(c, v[0], v[1], v[2]));
}

// row3 - (x*row0) - (y*row1 + z*row2)
void __fastcall TranslateTransformed(float * v) {
	float * c = Current();
	__m128 a = _mm_mul_ps(Splat(v[0]), Row(c, 0));
	__m128 b = _mm_mul_ps(Splat(v[1]), Row(c, 1));
	__m128 d = _mm_mul_ps(Splat(v[2]), Row(c, 2));
	__m128 t = _mm_sub_ps(Row(c, 3), a);
	SetRow(c, 3, _mm_sub_ps(t, _mm_add_ps(b, d)));
}

void __fastcall TransformVertex(float * out, float * v) {
	float * c = Current();
	if (v == NULL) {
		out[0] = c[12]; out[1] = c[13]; out[2] = c[14];
		return;
	}
	__m128 r = Point(c, v[0], v[1], v[2]);
	out[0] = Lane(r, 0); out[1] = Lane(r, 1); out[2] = Lane(r, 2);
}

// Writes four floats (w as well) to each 16-byte aligned destination; n of 0 is not checked, as in the original.
void __fastcall TransformVertices(MGLTRANSFORMVERTICES * srcDst, DWORD n) {
	char * dst = (char *)srcDst->m_lpfDst;
	const char * src = (const char *)srcDst->m_lpfSrc;
	int dstStride = (int)(size_t)srcDst->m_lpfDstStrideBytes;
	int srcStride = (int)(size_t)srcDst->m_lpfSrcStrideBytes;
	float * c = Current();
	do {
		const float * s = (const float *)src;
		_mm_store_ps((float *)dst, Point(c, s[0], s[1], s[2]));
		src += srcStride;
		dst += dstStride;
	} while (--n != 0);
}

void __fastcall TransformNormal(float * out, float * v) {
	float * c = Current();
	__m128 r = Combine3(c, v[0], v[1], v[2]);
	out[0] = Lane(r, 0); out[1] = Lane(r, 1); out[2] = Lane(r, 2);
}

void __fastcall RotateCoord(int * angles, int unused) {
	int x = angles[0], y = angles[1], z = angles[2];
	RotateZ(z);
	RotateY(y);
	RotateX(x);
}

// Rodrigues' formula: the rotation matrix is built in the first matrix of the stack (0x264C08 in the
// original) and multiplied into the current one's linear part.
void __fastcall Rotate(MGLROTATE * rotation) {
	const MGLSINCOS * sc = SinCos(rotation->angle);
	float cs = sc->cos, sn = sc->sin;
	float * s = g_lpMatrixStackBase;
	g_MMatrixScratchVectors[0][0] = cs;
	__m128 axis = _mm_loadu_ps((const float *)rotation);   // lane 3 is the angle's bits, as in the original
	__m128 t = _mm_mul_ps(_mm_sub_ps(_mm_loadu_ps((const float *)g_lpMMatrix1Vector), Splat(cs)), axis);
	SetRow(s, 3, _mm_mul_ps(Splat(sn), axis));
	SetRow(s, 0, _mm_mul_ps(SplatLane0(axis), t));
	SetRow(s, 1, _mm_mul_ps(_mm_shuffle_ps(axis, axis, 0x55), t));
	SetRow(s, 2, _mm_mul_ps(_mm_shuffle_ps(axis, axis, 0xAA), t));
	float * c = Current();
	float c0 = g_MMatrixScratchVectors[0][0];
	__m128 r0 = Combine3(c, s[0] + c0, s[1] + s[14], s[2] - s[13]);
	__m128 r1 = Combine3(c, s[4] - s[14], s[5] + c0, s[6] + s[12]);
	__m128 r2 = Combine3(c, s[8] + s[13], s[9] - s[12], s[10] + c0);
	SetRow(c, 0, r0);
	SetRow(c, 1, r1);
	SetRow(c, 2, r2);
}

// current = m * current. m is read row by row while the current matrix is written, as the original
// does, so m may be the current matrix itself.
void __fastcall MultiMatrix(float * m) {
	float * c = Current();
	__m128 r0 = Row(c, 0), r1 = Row(c, 1), r2 = Row(c, 2), r3 = Row(c, 3);
	for (int i = 0; i < 3; i++) {
		__m128 a = _mm_mul_ps(Splat(m[4 * i]), r0);
		__m128 b = _mm_mul_ps(Splat(m[4 * i + 1]), r1);
		__m128 d = _mm_mul_ps(Splat(m[4 * i + 2]), r2);
		SetRow(c, i, _mm_add_ps(_mm_add_ps(a, b), d));
	}
	__m128 a = _mm_mul_ps(Splat(m[12]), r0);
	__m128 b = _mm_mul_ps(Splat(m[13]), r1);
	__m128 d = _mm_mul_ps(Splat(m[14]), r2);
	__m128 e = _mm_mul_ps(Splat(m[15]), r3);
	SetRow(c, 3, _mm_add_ps(_mm_add_ps(a, b), _mm_add_ps(d, e)));
}

// current = current * m
void __fastcall MultiMatrixReverse(float * m) {
	float * c = Current();
	__m128 m0 = _mm_loadu_ps(m), m1 = _mm_loadu_ps(m + 4), m2 = _mm_loadu_ps(m + 8), m3 = _mm_loadu_ps(m + 12);
	for (int i = 0; i < 3; i++) {
		__m128 a = _mm_mul_ps(Splat(c[4 * i]), m0);
		__m128 b = _mm_mul_ps(Splat(c[4 * i + 1]), m1);
		__m128 d = _mm_mul_ps(Splat(c[4 * i + 2]), m2);
		SetRow(c, i, _mm_add_ps(_mm_add_ps(a, b), d));
	}
	__m128 a = _mm_mul_ps(Splat(c[12]), m0);
	__m128 b = _mm_mul_ps(Splat(c[13]), m1);
	__m128 d = _mm_mul_ps(Splat(c[14]), m2);
	__m128 e = _mm_mul_ps(Splat(c[15]), m3);
	SetRow(c, 3, _mm_add_ps(_mm_add_ps(a, b), _mm_add_ps(d, e)));
}

static inline float Rsqrt(float f) { return port_p3_rsqrt(f); }
static inline float Rcp(float f) { return port_p3_rcp(f); }
static inline float Neg(float f) { return -f; }   // the original xors the sign bit (g_fNegZeros)

// The lookAt matrix's upper 3x3 as rows [a 0 b] [0 1 0] [c 0 a] (about y) or [1 0 0] [0 a b] [0 c a] (about x)
static void LookAtY(float * l, float a, float b, float c) {
	l[0] = a; l[1] = 0.0f; l[2] = b;
	l[4] = 0.0f; l[5] = 1.0f; l[6] = 0.0f;
	l[8] = c; l[9] = 0.0f; l[10] = a;
}
static void LookAtX(float * l, float a, float b, float c) {
	l[0] = 1.0f; l[1] = 0.0f; l[2] = 0.0f;
	l[4] = 0.0f; l[5] = a; l[6] = b;
	l[8] = 0.0f; l[9] = c; l[10] = a;
}

// Moves the current matrix by -from, then turns it to look along to - from (with the hardware's
// reciprocal square roots), then rolls it by angle. The three turns go through the static matrix
// the static matrix at g_lpMMatrixLookAt, whose fourth row and column are left as they are.
void __fastcall LookAt(float * from, float * to, int angle) {
	float * c = Current();
	float (*sv)[4] = g_MMatrixScratchVectors;
	c[12] = c[12] - from[0];
	c[13] = c[13] - from[1];
	c[14] = c[14] - from[2];
	float dx = to[0] - from[0], dy = to[1] - from[1], dz = to[2] - from[2];
	sv[1][2] = dx; sv[0][1] = dy; sv[1][0] = dz;
	float dx2 = dx * dx, dy2 = dy * dy, dz2 = dz * dz;
	sv[1][3] = dx2; sv[0][2] = dy2; sv[1][1] = dz2;
	// g_lpMMatrixLookAt is declared float ** but holds the matrix's own address (g_identityFloats):
	// the original loads it and writes the floats there
	float * l = (float *)g_lpMMatrixLookAt;
	float r = Rsqrt(dx2 + dz2);
	if (!_mm_comigt_ss(_mm_set_ss(r), _mm_set_ss(g_fThrees[0]))) {
		sv[0][3] = Rcp(r);
		float a = r * sv[1][0], b = r * sv[1][2];
		LookAtY(l, a, b, Neg(b));
		MultiMatrixReverse(l);
		float q = Rsqrt(sv[1][3] + sv[0][2] + sv[1][1]);
		float e = q * sv[0][1], f = q * sv[0][3];
		LookAtX(l, f, e, Neg(e));
		MultiMatrixReverse(l);
	} else {
		r = Rsqrt(dy2 + dz2);
		sv[0][3] = Rcp(r);
		float a = r * sv[1][0], b = r * sv[0][1];
		LookAtX(l, a, b, Neg(b));
		MultiMatrixReverse(l);
		float q = Rsqrt(sv[1][3] + sv[0][2] + sv[1][1]);
		float e = q * sv[1][2], f = q * sv[0][3];
		LookAtY(l, f, e, Neg(e));
		MultiMatrixReverse(l);
	}
	if (angle == 0) return;
	const MGLSINCOS * sc = SinCos(angle);
	l[2] = 0.0f; l[6] = 0.0f; l[8] = 0.0f; l[9] = 0.0f; l[10] = 1.0f;
	l[0] = sc->cos; l[5] = sc->cos;
	l[4] = sc->sin; l[1] = -sc->sin;
	MultiMatrixReverse(l);
}

void Scale(float x, float y, float z) {
	float * c = Current();
	SetRow(c, 0, _mm_mul_ps(Splat(x), Row(c, 0)));
	SetRow(c, 1, _mm_mul_ps(Splat(y), Row(c, 1)));
	SetRow(c, 2, _mm_mul_ps(Splat(z), Row(c, 2)));
}

void __fastcall ScaleCoord(float * v) { Scale(v[0], v[1], v[2]); }
void ProportionalScale(float a) { Scale(a, a, a); }

void __fastcall RotateX(int angle) {
	if (angle == 0) return;
	const MGLSINCOS * sc = SinCos(angle);
	float * m = Current();
	__m128 cs = Splat(sc->cos), sn = Splat(sc->sin);
	__m128 r1 = _mm_add_ps(_mm_mul_ps(cs, Row(m, 1)), _mm_mul_ps(sn, Row(m, 2)));
	__m128 r2 = _mm_sub_ps(_mm_mul_ps(cs, Row(m, 2)), _mm_mul_ps(sn, Row(m, 1)));
	SetRow(m, 1, r1);
	SetRow(m, 2, r2);
}

void __fastcall RotateY(int angle) {
	if (angle == 0) return;
	const MGLSINCOS * sc = SinCos(angle);
	float * m = Current();
	__m128 cs = Splat(sc->cos), sn = Splat(sc->sin);
	__m128 r0 = _mm_sub_ps(_mm_mul_ps(cs, Row(m, 0)), _mm_mul_ps(sn, Row(m, 2)));
	__m128 r2 = _mm_add_ps(_mm_mul_ps(cs, Row(m, 2)), _mm_mul_ps(sn, Row(m, 0)));
	SetRow(m, 0, r0);
	SetRow(m, 2, r2);
}

void __fastcall RotateZ(int angle) {
	if (angle == 0) return;
	const MGLSINCOS * sc = SinCos(angle);
	float * m = Current();
	__m128 cs = Splat(sc->cos), sn = Splat(sc->sin);
	__m128 r0 = _mm_add_ps(_mm_mul_ps(cs, Row(m, 0)), _mm_mul_ps(sn, Row(m, 1)));
	__m128 r1 = _mm_sub_ps(_mm_mul_ps(cs, Row(m, 1)), _mm_mul_ps(sn, Row(m, 0)));
	SetRow(m, 0, r0);
	SetRow(m, 1, r1);
}

void IdentityRotate() { SetIdentityRows(Current(), 3); }

void __fastcall GetTranslate(float * out) {
	float * c = Current();
	out[0] = c[12]; out[1] = c[13]; out[2] = c[14];
}

void __fastcall SetTranslate(float * v) {
	float * c = Current();
	if (v == NULL) { c[12] = 0.0f; c[13] = 0.0f; c[14] = 0.0f; return; }
	c[12] = v[0]; c[13] = v[1]; c[14] = v[2];
}

// Gauss-Jordan on the pivot of each of the first three rows in turn (lanes 0, 1, 2), with the
// hardware's reciprocal; the shuffles bring the pivot's lane to lane 0 and back.
// Lane 0 swapped with lane p (shufps 0xE1 for lane 1, 0xC6 for lane 2): its own inverse
static inline __m128 SwapLane(__m128 v, int p) {
	if (p == 1) return _mm_shuffle_ps(v, v, 0xE1);
	if (p == 2) return _mm_shuffle_ps(v, v, 0xC6);
	return v;
}

static void InvertStep(float * m, int p) {
	__m128 zero = _mm_setzero_ps();
	__m128 x0 = SwapLane(Row(m, p), p);
	__m128 inv = Splat(Rcp(_mm_cvtss_f32(x0)));
	x0 = _mm_move_ss(_mm_mul_ps(x0, inv), inv);
	if (p == 0) SetRow(m, 0, x0);
	for (int k = 0; k < 4; k++) {
		if (k == p) continue;
		__m128 x1 = SwapLane(Row(m, k), p);
		__m128 x2 = SplatLane0(x1);
		x1 = _mm_move_ss(x1, zero);
		x1 = _mm_sub_ps(x1, _mm_mul_ps(x2, x0));
		SetRow(m, k, SwapLane(x1, p));
	}
	if (p) SetRow(m, p, SwapLane(x0, p));
}

void InverseMatrix() {
	float * m = Current();
	InvertStep(m, 0);
	InvertStep(m, 1);
	InvertStep(m, 2);
}

void TransposeMatrix() {
	float * m = Current();
	for (int i = 0; i < 4; i++)
		for (int j = i + 1; j < 4; j++) { float t = m[4 * i + j]; m[4 * i + j] = m[4 * j + i]; m[4 * j + i] = t; }
}

static inline void TranslateAlong(int row, float a) {
	float * c = Current();
	SetRow(c, 3, _mm_add_ps(_mm_mul_ps(Splat(a), Row(c, row)), Row(c, 3)));
}
void TranslateX(float a) { TranslateAlong(0, a); }
void TranslateY(float a) { TranslateAlong(1, a); }
void TranslateZ(float a) { TranslateAlong(2, a); }

// MatrixQuaternions.asm: the rotation of a unit quaternion (w, x, y, z), built in the first matrix of
// the stack and multiplied into the current one's linear part.
void __fastcall Quaternion(MGLQUATERNION * q) {
	float * c = Current();
	float * s = g_lpMatrixStackBase;
	float x2 = q->x * q->x, y2 = q->y * q->y, z2 = q->z * q->z;
	x2 = x2 + x2; y2 = y2 + y2; z2 = z2 + z2;
	s[0] = (1.0f - y2) - z2;
	s[5] = (1.0f - z2) - x2;
	s[10] = (1.0f - x2) - y2;
	float a, b;
	a = q->x * q->y; a = a + a; b = q->z * q->w; b = b + b;
	s[1] = a - b; s[4] = a + b;
	a = q->z * q->x; a = a + a; b = q->y * q->w; b = b + b;
	s[8] = a - b; s[2] = a + b;
	a = q->y * q->z; a = a + a; b = q->x * q->w; b = b + b;
	s[6] = a - b; s[9] = a + b;
	__m128 r0 = Combine3(c, s[0], s[1], s[2]);
	__m128 r1 = Combine3(c, s[4], s[5], s[6]);
	__m128 r2 = Combine3(c, s[8], s[9], s[10]);
	SetRow(c, 0, r0);
	SetRow(c, 1, r1);
	SetRow(c, 2, r2);
}

void ScaleX(float a) { float * c = Current(); SetRow(c, 0, _mm_mul_ps(Splat(a), Row(c, 0))); }
void ScaleY(float a) { float * c = Current(); SetRow(c, 1, _mm_mul_ps(Splat(a), Row(c, 1))); }
void ScaleZ(float a) { float * c = Current(); SetRow(c, 2, _mm_mul_ps(Splat(a), Row(c, 2))); }
