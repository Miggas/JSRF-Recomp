/* port/host/xbox_xapi.cpp -- the Xbox runtime the game calls beside Win32: the console's settings,
   controllers (XInput on the PC, or the keyboard on port 1 when no controller is there), saves
   (XCreateSaveGame and XDeleteSaveGame with XAPI's folder names and SaveMeta.xbx, so saves are the
   recomp's) and save signatures (HMAC-SHA1 with the console keys the recomp uses: zeros). */
#include <xtl.h>
#include <stdio.h>
#include <string.h>
#include "port_log.h"
#include "host.h"

extern "C" {

/* ---- the console's settings: an NTSC console with a standard AV cable, no HDTV modes ---- */
DWORD WINAPI XGetVideoStandard(void) { return XC_VIDEO_STANDARD_NTSC_M; }
DWORD WINAPI XGetVideoFlags(void) { return 0; }
DWORD WINAPI XGetAudioFlags(void) { return XC_AUDIO_FLAGS_STEREO; }
DWORD WINAPI XGetAVPack(void) { return 6; }   // XC_AV_PACK_STANDARD (composite)
DWORD WINAPI XGetLanguage(void) { return 1; }   // English
DWORD WINAPI XGetGameRegion(void) { return 1; }   // North America
DWORD WINAPI XGetDiskSectorSize(LPCSTR root) { (void)root; return 512; }

/* ---- controllers ---- */
struct PcGamepad { WORD wButtons; BYTE bLeftTrigger, bRightTrigger; SHORT sThumbLX, sThumbLY, sThumbRX, sThumbRY; };
struct PcState { DWORD dwPacketNumber; PcGamepad Gamepad; };
struct PcVibration { WORD wLeftMotorSpeed, wRightMotorSpeed; };
typedef DWORD (WINAPI *PcGetState)(DWORD, PcState *);
typedef DWORD (WINAPI *PcSetState)(DWORD, PcVibration *);
static PcGetState s_pcGetState;
static PcSetState s_pcSetState;
static int s_inputLoaded;
static DWORD s_reported[2];   // devices reported to XGetDeviceChanges: gamepads, memory units
static int s_baselineSet[2];
static DWORD s_keyboardPacket;

static void LoadXInput() {
	if (s_inputLoaded) return;
	s_inputLoaded = 1;
	HMODULE m = LoadLibraryA("xinput1_4.dll");
	if (!m) m = LoadLibraryA("xinput1_3.dll");
	if (!m) m = LoadLibraryA("xinput9_1_0.dll");
	if (m) {
		s_pcGetState = (PcGetState)GetProcAddress(m, "XInputGetState");
		s_pcSetState = (PcSetState)GetProcAddress(m, "XInputSetState");
	}
	port_log("controllers: %s\n", s_pcGetState ? "XInput" : "no XInput (keyboard on port 1)");
}

// XInputGetState on an empty port is slow (and has been seen to block in the driver), so a port
// with nothing on it is asked again only once a second
static int PadConnected(DWORD port) {
	static DWORD s_nextTry[4];
	static int s_present[4];
	if (!s_pcGetState || port >= 4) return 0;
	DWORD now = GetTickCount();
	if (!s_present[port] && (int)(now - s_nextTry[port]) < 0) return 0;
	PcState st;
	s_present[port] = s_pcGetState(port, &st) == 0;
	if (!s_present[port]) s_nextTry[port] = now + 1000;
	return s_present[port];
}

static DWORD Gamepads() {
	LoadXInput();
	DWORD mask = 0;
	for (DWORD i = 0; i < 4; i++) if (PadConnected(i)) mask |= 1u << i;
	return mask | 1;   // port 1 is always there: a controller or the keyboard
}

// As on the Xbox, XGetDeviceChanges reports the changes since the last XGetDevices or
// XGetDeviceChanges: XGetDevices sets the baseline (the game's input start-up fails when it sees a
// change right after XGetDevices)
DWORD WINAPI XGetDevices(PXPP_DEVICE_TYPE type) {
	int k = type == &XDEVICE_TYPE_GAMEPAD_TABLE ? 0 : 1;
	DWORD now = k == 0 ? Gamepads() : 0;
	s_reported[k] = now;
	s_baselineSet[k] = 1;
	return now;
}

BOOL WINAPI XGetDeviceChanges(PXPP_DEVICE_TYPE type, PDWORD insertions, PDWORD removals) {
	int k = type == &XDEVICE_TYPE_GAMEPAD_TABLE ? 0 : 1;
	DWORD now = k == 0 ? Gamepads() : 0;
	// The devices there at start are known from the start (XInitDevices finds them on the Xbox):
	// only later changes are reported
	if (!s_baselineSet[k]) { s_baselineSet[k] = 1; s_reported[k] = now; }
	*insertions = now & ~s_reported[k];
	*removals = s_reported[k] & ~now;
	s_reported[k] = now;
	return (*insertions | *removals) != 0;
}

VOID WINAPI XInitDevices(DWORD count, PXDEVICE_PREALLOC_TYPE types) { (void)count; (void)types; LoadXInput(); }

HANDLE WINAPI XInputOpen(PXPP_DEVICE_TYPE type, DWORD port, DWORD slot, PXINPUT_POLLING_PARAMETERS params) {
	(void)slot; (void)params;
	if (type != &XDEVICE_TYPE_GAMEPAD_TABLE || port > 3) { SetLastError(ERROR_DEVICE_NOT_CONNECTED); return NULL; }
	if (!(Gamepads() & (1u << port))) { SetLastError(ERROR_DEVICE_NOT_CONNECTED); return NULL; }
	return (HANDLE)(size_t)(port + 1);
}

VOID WINAPI XInputClose(HANDLE h) { (void)h; }
DWORD WINAPI XInputPoll(HANDLE h) { (void)h; return 0; }

DWORD WINAPI XInputGetCapabilities(HANDLE h, PXINPUT_CAPABILITIES caps) {
	(void)h;
	memset(caps, 0, sizeof *caps);
	caps->SubType = 1;   // XINPUT_DEVSUBTYPE_GC_GAMEPAD
	caps->In.Gamepad.wButtons = 0xFF;
	memset(caps->In.Gamepad.bAnalogButtons, 0xFF, 8);
	caps->In.Gamepad.sThumbLX = caps->In.Gamepad.sThumbLY = caps->In.Gamepad.sThumbRX = caps->In.Gamepad.sThumbRY = (SHORT)0xFFC0;
	caps->Out.Rumble.wLeftMotorSpeed = caps->Out.Rumble.wRightMotorSpeed = 0xFFFF;
	return 0;
}

static int Key(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

// The keyboard as a controller: arrows or WASD the left stick, IJKL the right stick, Enter Start,
// Backspace Back, Space A, Shift B, X X, C Y, Q White, E Black, Z left trigger, V right trigger.
static void KeyboardState(XINPUT_GAMEPAD *g) {
	if (GetForegroundWindow() != GetActiveWindow()) return;
	SHORT lx = 0, ly = 0, rx = 0, ry = 0;
	if (Key(VK_LEFT) || Key('A')) lx -= 32767;
	if (Key(VK_RIGHT) || Key('D')) lx += 32767;
	if (Key(VK_UP) || Key('W')) ly += 32767;
	if (Key(VK_DOWN) || Key('S')) ly -= 32767;
	if (Key('J')) rx -= 32767;
	if (Key('L')) rx += 32767;
	if (Key('I')) ry += 32767;
	if (Key('K')) ry -= 32767;
	g->sThumbLX = lx; g->sThumbLY = ly; g->sThumbRX = rx; g->sThumbRY = ry;
	if (Key(VK_RETURN)) g->wButtons |= XINPUT_GAMEPAD_START;
	if (Key(VK_BACK) || Key(VK_ESCAPE)) g->wButtons |= XINPUT_GAMEPAD_BACK;
	g->bAnalogButtons[XINPUT_GAMEPAD_A] = Key(VK_SPACE) ? 0xFF : 0;
	g->bAnalogButtons[XINPUT_GAMEPAD_B] = Key(VK_SHIFT) ? 0xFF : 0;
	g->bAnalogButtons[XINPUT_GAMEPAD_X] = Key('X') ? 0xFF : 0;
	g->bAnalogButtons[XINPUT_GAMEPAD_Y] = Key('C') ? 0xFF : 0;
	g->bAnalogButtons[XINPUT_GAMEPAD_WHITE] = Key('Q') ? 0xFF : 0;
	g->bAnalogButtons[XINPUT_GAMEPAD_BLACK] = Key('E') ? 0xFF : 0;
	g->bAnalogButtons[XINPUT_GAMEPAD_LEFT_TRIGGER] = Key('Z') ? 0xFF : 0;
	g->bAnalogButtons[XINPUT_GAMEPAD_RIGHT_TRIGGER] = Key('V') ? 0xFF : 0;
}

DWORD WINAPI XInputGetState(HANDLE h, PXINPUT_STATE state) {
	DWORD port = (DWORD)(size_t)h - 1;
	PcState pc;
	memset(state, 0, sizeof *state);
	if (s_pcGetState && s_pcGetState(port, &pc) == 0) {
		XINPUT_GAMEPAD *g = &state->Gamepad;
		const WORD b = pc.Gamepad.wButtons;
		state->dwPacketNumber = pc.dwPacketNumber;
		g->wButtons = b & 0xFF;   // d-pad, Start, Back and the stick clicks: the same bits
		g->bAnalogButtons[XINPUT_GAMEPAD_A] = (b & 0x1000) ? 0xFF : 0;
		g->bAnalogButtons[XINPUT_GAMEPAD_B] = (b & 0x2000) ? 0xFF : 0;
		g->bAnalogButtons[XINPUT_GAMEPAD_X] = (b & 0x4000) ? 0xFF : 0;
		g->bAnalogButtons[XINPUT_GAMEPAD_Y] = (b & 0x8000) ? 0xFF : 0;
		g->bAnalogButtons[XINPUT_GAMEPAD_WHITE] = (b & 0x0100) ? 0xFF : 0;   // left bumper
		g->bAnalogButtons[XINPUT_GAMEPAD_BLACK] = (b & 0x0200) ? 0xFF : 0;   // right bumper
		g->bAnalogButtons[XINPUT_GAMEPAD_LEFT_TRIGGER] = pc.Gamepad.bLeftTrigger;
		g->bAnalogButtons[XINPUT_GAMEPAD_RIGHT_TRIGGER] = pc.Gamepad.bRightTrigger;
		g->sThumbLX = pc.Gamepad.sThumbLX; g->sThumbLY = pc.Gamepad.sThumbLY;
		g->sThumbRX = pc.Gamepad.sThumbRX; g->sThumbRY = pc.Gamepad.sThumbRY;
		return 0;
	}
	if (port == 0) {
		KeyboardState(&state->Gamepad);
		state->dwPacketNumber = ++s_keyboardPacket;
		return 0;
	}
	return ERROR_DEVICE_NOT_CONNECTED;
}

DWORD WINAPI XInputSetState(HANDLE h, PXINPUT_FEEDBACK feedback) {
	DWORD port = (DWORD)(size_t)h - 1;
	if (s_pcSetState) {
		PcVibration v = { feedback->Rumble.wLeftMotorSpeed, feedback->Rumble.wRightMotorSpeed };
		s_pcSetState(port, &v);
	}
	feedback->Header.dwStatus = 0;   // done at once
	return ERROR_IO_PENDING;
}

/* ---- memory units: none ---- */
DWORD WINAPI XMountMUA(DWORD port, DWORD slot, PCHAR drive) { (void)port; (void)slot; (void)drive; return ERROR_DEVICE_NOT_CONNECTED; }
DWORD WINAPI XUnmountMU(DWORD port, DWORD slot) { (void)port; (void)slot; return ERROR_DEVICE_NOT_CONNECTED; }

/* ---- saves: XAPI's layout (xsaveapi.c of the decompilation) ---- */
// The folder of a save: 12 hex digits of a hash of its name
static void SaveDirName(LPCWSTR name, char *out) {
	unsigned long long h = 0;
	for (int i = 0; name[i]; i++) h = ((h << 16) + (unsigned short)name[i]) % 0xFFFFFFFFFFC5ull;
	for (int i = 11; i >= 0; i--) {
		int d = (int)(h >> (4 * (11 - i))) & 0xF;
		out[i] = (char)(d <= 9 ? d + '0' : d - 10 + 'A');
	}
	out[12] = 0;
}

// Whether <dir>\SaveMeta.xbx names the save `name` (its "Name=" line)
static DWORD VerifyName(const char *dir, LPCWSTR name) {
	char path[MAX_PATH];
	snprintf(path, sizeof path, "%s\\SaveMeta.xbx", dir);
	HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
	if (f == INVALID_HANDLE_VALUE) return GetLastError();
	WCHAR buf[512];
	DWORD got = 0;
	ReadFile(f, buf, sizeof buf - sizeof(WCHAR), &got, NULL);
	CloseHandle(f);
	buf[got / sizeof(WCHAR)] = 0;
	const WCHAR *p = buf;
	if (*p == 0xFEFF) p++;
	for (; *p; p++) {
		if (p[0] == 'N' && p[1] == 'a' && p[2] == 'm' && p[3] == 'e' && p[4] == '=') {
			const WCHAR *v = p + 5;
			int i = 0;
			while (name[i] && v[i] == name[i]) i++;
			return (name[i] == 0 && (v[i] == '\r' || v[i] == '\n' || v[i] == 0)) ? ERROR_SUCCESS : ERROR_NO_MATCH;
		}
	}
	return ERROR_NO_MATCH;
}

DWORD WINAPI XCreateSaveGame(LPCSTR root, LPCWSTR name, DWORD disposition, DWORD flags, LPSTR pathOut, UINT size) {
	(void)flags;
	char dir[MAX_PATH];
	snprintf(dir, sizeof dir, "%s", root);
	size_t n = strlen(dir);
	SaveDirName(name, dir + n);
	if (disposition == OPEN_EXISTING) {
		DWORD r = VerifyName(dir, name);
		if (r != ERROR_SUCCESS) return r;
	} else if (!CreateDirectoryA(dir, NULL)) {
		DWORD err = GetLastError();
		if (err != ERROR_ALREADY_EXISTS) return err;
		if (VerifyName(dir, name) != ERROR_SUCCESS) return ERROR_CANNOT_MAKE;
		if (disposition == CREATE_NEW) return err;
	} else {
		char meta[MAX_PATH];
		snprintf(meta, sizeof meta, "%s\\SaveMeta.xbx", dir);
		HANDLE f = CreateFileA(meta, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_SYSTEM, NULL);
		if (f == INVALID_HANDLE_VALUE) { DWORD e = GetLastError(); RemoveDirectoryA(dir); return e; }
		WCHAR text[300];
		int k = 0;
		text[k++] = 0xFEFF;
		const WCHAR tag[] = { 'N', 'a', 'm', 'e', '=' };
		for (int i = 0; i < 5; i++) text[k++] = tag[i];
		for (int i = 0; name[i] && k < 296; i++) text[k++] = name[i];
		text[k++] = '\r'; text[k++] = '\n';
		DWORD wrote;
		WriteFile(f, text, k * sizeof(WCHAR), &wrote, NULL);
		CloseHandle(f);
	}
	if (pathOut) {
		snprintf(pathOut, size, "%s\\", dir);
	}
	return ERROR_SUCCESS;
}

DWORD WINAPI XDeleteSaveGame(LPCSTR root, LPCWSTR name) {
	char dir[MAX_PATH], pattern[MAX_PATH], file[MAX_PATH];
	snprintf(dir, sizeof dir, "%s", root);
	SaveDirName(name, dir + strlen(dir));
	DWORD r = VerifyName(dir, name);
	if (r != ERROR_SUCCESS) return r;
	snprintf(pattern, sizeof pattern, "%s\\*", dir);
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA(pattern, &fd);
	if (h != INVALID_HANDLE_VALUE) {
		do {
			if (fd.cFileName[0] == '.') continue;
			snprintf(file, sizeof file, "%s\\%s", dir, fd.cFileName);
			SetFileAttributesA(file, FILE_ATTRIBUTE_NORMAL);
			DeleteFileA(file);
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}
	return RemoveDirectoryA(dir) ? ERROR_SUCCESS : GetLastError();
}

/* ---- save signatures: HMAC-SHA1, keyed with the title's signature key (zeros, as the recomp's
   kernel gives), and for non-roamable signatures again with the console's hard disk key (zeros) ---- */
struct Sha1 { DWORD h[5]; DWORD lo, hi; BYTE buf[64]; DWORD n; };

static DWORD Rol(DWORD x, int s) { return (x << s) | (x >> (32 - s)); }

static void Sha1Block(Sha1 *c, const BYTE *p) {
	DWORD w[80];
	for (int i = 0; i < 16; i++) w[i] = (DWORD)p[4 * i] << 24 | (DWORD)p[4 * i + 1] << 16 | (DWORD)p[4 * i + 2] << 8 | p[4 * i + 3];
	for (int i = 16; i < 80; i++) w[i] = Rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
	DWORD a = c->h[0], b = c->h[1], cc = c->h[2], d = c->h[3], e = c->h[4];
	for (int i = 0; i < 80; i++) {
		DWORD f, k;
		if (i < 20) { f = (b & cc) | (~b & d); k = 0x5A827999; }
		else if (i < 40) { f = b ^ cc ^ d; k = 0x6ED9EBA1; }
		else if (i < 60) { f = (b & cc) | (b & d) | (cc & d); k = 0x8F1BBCDC; }
		else { f = b ^ cc ^ d; k = 0xCA62C1D6; }
		DWORD t = Rol(a, 5) + f + e + k + w[i];
		e = d; d = cc; cc = Rol(b, 30); b = a; a = t;
	}
	c->h[0] += a; c->h[1] += b; c->h[2] += cc; c->h[3] += d; c->h[4] += e;
}

static void Sha1Init(Sha1 *c) {
	c->h[0] = 0x67452301; c->h[1] = 0xEFCDAB89; c->h[2] = 0x98BADCFE; c->h[3] = 0x10325476; c->h[4] = 0xC3D2E1F0;
	c->lo = c->hi = 0; c->n = 0;
}

static void Sha1Update(Sha1 *c, const BYTE *p, DWORD len) {
	DWORD old = c->lo;
	c->lo += len << 3;
	if (c->lo < old) c->hi++;
	c->hi += len >> 29;
	while (len--) {
		c->buf[c->n++] = *p++;
		if (c->n == 64) { Sha1Block(c, c->buf); c->n = 0; }
	}
}

static void Sha1Final(Sha1 *c, BYTE out[20]) {
	BYTE len[8];
	for (int i = 0; i < 4; i++) { len[i] = (BYTE)(c->hi >> (24 - 8 * i)); len[4 + i] = (BYTE)(c->lo >> (24 - 8 * i)); }
	BYTE pad = 0x80;
	Sha1Update(c, &pad, 1);
	pad = 0;
	while (c->n != 56) Sha1Update(c, &pad, 1);
	Sha1Update(c, len, 8);
	for (int i = 0; i < 20; i++) out[i] = (BYTE)(c->h[i / 4] >> (24 - 8 * (i % 4)));
}

static const BYTE s_zeroKey[16] = { 0 };   // XboxSignatureKey and XboxHDKey, as the recomp has them

static void HmacStart(Sha1 *c, const BYTE *key) {
	BYTE pad[64];
	memset(pad, 0, 64);
	memcpy(pad, key, 16);
	for (int i = 0; i < 64; i++) pad[i] ^= 0x36;
	Sha1Init(c);
	Sha1Update(c, pad, 64);
}

static void HmacFinish(Sha1 *c, const BYTE *key, BYTE out[20]) {
	BYTE outer[64 + 20];
	memset(outer, 0, 64);
	memcpy(outer, key, 16);
	for (int i = 0; i < 64; i++) outer[i] ^= 0x5C;
	Sha1Final(c, outer + 64);
	Sha1Init(c);
	Sha1Update(c, outer, sizeof outer);
	Sha1Final(c, out);
}

struct CalcSig { DWORD flags; Sha1 sha; };

HANDLE WINAPI XCalculateSignatureBegin(DWORD flags) {
	CalcSig *s = (CalcSig *)malloc(sizeof(CalcSig));
	if (!s) return INVALID_HANDLE_VALUE;
	s->flags = flags;
	HmacStart(&s->sha, s_zeroKey);
	return (HANDLE)s;
}

DWORD WINAPI XCalculateSignatureUpdate(HANDLE h, const BYTE *data, ULONG len) {
	Sha1Update(&((CalcSig *)h)->sha, data, len);
	return 0;
}

DWORD WINAPI XCalculateSignatureEnd(HANDLE h, PXCALCSIG_SIGNATURE sig) {
	CalcSig *s = (CalcSig *)h;
	if (sig) {
		BYTE roam[20];
		HmacFinish(&s->sha, s_zeroKey, roam);
		if (s->flags & XCALCSIG_FLAG_NON_ROAMABLE) {
			HmacStart(&s->sha, s_zeroKey);
			Sha1Update(&s->sha, roam, 20);
			HmacFinish(&s->sha, s_zeroKey, sig->Signature);
		} else {
			memcpy(sig->Signature, roam, 20);
		}
	}
	free(s);
	return 0;
}

}
