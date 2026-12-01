/* port/host/settings.cpp -- jsrf_port.ini, next to the program: the player's settings, turned into
   the renderer's and the mixer's switches before either starts. Written with its defaults when it
   is missing. A switch already set in the environment wins over the file.
     [video] scale       1-8: the 3D drawn at 480 x that many lines and the window that size (made
                         to fit the desktop); auto: the most whole times 480 that fit the screen
             fullscreen  1: full screen from the start (F11 or Alt+Enter switch either way)
     [sound] volume      the mix's level, 0.0-4.0 (0.5 is the recomp's default)
     [game]  skip_intro  1: the logo cards and the warning screen at start go by at once
   A key missing from an older file is added with its default, so every option shows. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "port_log.h"
#include "host.h"

static const char g_default[] =
	"; JSRF native port settings. Delete this file to get the defaults back.\r\n"
	"\r\n"
	"[video]\r\n"
	"; 1-8: the 3D is drawn at 640x480 times this and the window opens at that size (shrunk to fit\r\n"
	"; the desktop). auto: the largest that fits the screen (3 on a 1440p screen, 2 on 1080p).\r\n"
	"scale=auto\r\n"
	"; 1: start in full screen. F11 or Alt+Enter switch at any time.\r\n"
	"fullscreen=0\r\n"
	"\r\n"
	"[sound]\r\n"
	"; 0.0-4.0\r\n"
	"volume=0.5\r\n"
	"\r\n"
	"[game]\r\n"
	"; 1: skip the logos and the warning screen at start (straight to the title)\r\n"
	"skip_intro=0\r\n";

// The game's A file functions take Xbox paths (host_paths.cpp): only W ones here
static void Get(const WCHAR *ini, const WCHAR *sec, const WCHAR *key, const WCHAR *def, char *out, int n) {
	WCHAR w[64];
	GetPrivateProfileStringW(sec, key, def, w, 64, ini);
	WideCharToMultiByte(CP_ACP, 0, w, -1, out, n, NULL, NULL);
	char *e = out + strlen(out);   // trailing blanks and comments
	char *c = strchr(out, ';');
	if (c) e = c;
	while (e > out && (e[-1] == ' ' || e[-1] == '\t')) e--;
	*e = 0;
}

// A key an older file doesn't have: added with its default, so the option shows
static void AddMissing(const WCHAR *ini, const WCHAR *sec, const WCHAR *key, const WCHAR *def) {
	WCHAR w[8];
	GetPrivateProfileStringW(sec, key, L"\x1", w, 8, ini);
	if (w[0] == 1 && w[1] == 0) WritePrivateProfileStringW(sec, key, def, ini);
}

static int g_skipIntro;
extern "C" int port_skip_intro(void) { return g_skipIntro; }
extern "C" int g_port_intro_skipping;
int g_port_intro_skipping;

static void Set(const char *name, const char *value) {
	if (getenv(name)) return;
	char s[128];
	_snprintf(s, sizeof s, "%s=%s", name, value);
	s[sizeof s - 1] = 0;
	_putenv(s);
}

void host_settings_init(void) {
	// window sizes in real pixels: with display scaling Windows would otherwise stretch the window
	// (blurred) and report a smaller screen
	SetProcessDPIAware();

	WCHAR ini[MAX_PATH];
	DWORD n = GetModuleFileNameW(NULL, ini, MAX_PATH);
	WCHAR *slash = n ? wcsrchr(ini, L'\\') : NULL;
	if (!slash) return;
	wcscpy(slash + 1, L"jsrf_port.ini");
	if (GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES) {
		HANDLE h = CreateFileW(ini, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
		if (h != INVALID_HANDLE_VALUE) {
			DWORD done;
			WriteFile(h, g_default, sizeof g_default - 1, &done, NULL);
			CloseHandle(h);
		}
	}

	char v[64];
	int scale;
	Get(ini, L"video", L"scale", L"auto", v, sizeof v);
	scale = atoi(v);
	if (scale < 1) {   // auto
		int sh = GetSystemMetrics(SM_CYSCREEN);
		scale = sh >= 480 ? sh / 480 : 1;
	}
	if (scale > 8) scale = 8;
	char s[16];
	_snprintf(s, sizeof s, "%d", scale);
	Set("RECOMP_GL_SCALE", s);

	Get(ini, L"video", L"fullscreen", L"0", v, sizeof v);
	if (v[0] == '1') Set("RECOMP_FULLSCREEN", "1");

	Get(ini, L"sound", L"volume", L"0.5", v, sizeof v);
	if (v[0]) Set("RECOMP_APU_GAIN", v);

	AddMissing(ini, L"game", L"skip_intro", L"0");
	Get(ini, L"game", L"skip_intro", L"0", v, sizeof v);
	{
		const char *e = getenv("RECOMP_SKIP_INTRO");   // as in the recomp
		g_skipIntro = e ? e[0] == '1' : v[0] == '1';
	}

	port_log("settings: scale %s (%dx%d), full screen %s, volume %s, skip intro %s (jsrf_port.ini)\n", getenv("RECOMP_GL_SCALE"),
	         640 * atoi(getenv("RECOMP_GL_SCALE")), 480 * atoi(getenv("RECOMP_GL_SCALE")),
	         getenv("RECOMP_FULLSCREEN") ? "on" : "off", getenv("RECOMP_APU_GAIN") ? getenv("RECOMP_APU_GAIN") : "0.5",
	         g_skipIntro ? "on" : "off");
}
