/* port/host/host_paths.cpp -- the Xbox's drives on the PC, as the recomp lays them out:
     D:\ (and A:\)  the game folder (the disc's files)
     Z:\            the cache drive: <game>\cache; a read-only open of a file the game folder has
                    is served from the game folder, so the game finds its "cached" copies there
     U:\            saves: <game>\UDATA\<title id>      (partition 1's UDATA, as XAPI maps it)
     T:\            title data: <game>\TDATA\<title id>
   The game calls Win32's file functions by name; here they are given in place of kernel32's
   (both the direct name and the import slot), translate the path and call the wide versions.
   The game folder is the program's folder, or JSRF_GAME_DIR. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "port_log.h"
#include "host.h"

static char g_gameDir[MAX_PATH];
static char g_cacheDir[MAX_PATH];
static char g_udataDir[MAX_PATH];
static char g_tdataDir[MAX_PATH];
static DWORD g_titleId;

const char *host_game_dir(void) { return g_gameDir; }
unsigned long host_title_id(void) { return g_titleId; }

// The host's own paths go to the W functions: the A ones are the game's, with Xbox drive letters.
static void Wide(const char *s, WCHAR *w) { MultiByteToWideChar(CP_ACP, 0, s, -1, w, MAX_PATH * 2); }
static int Exists(const char *path) {
	WCHAR w[MAX_PATH * 2];
	Wide(path, w);
	return GetFileAttributesW(w) != INVALID_FILE_ATTRIBUTES;
}

static void MakeDirs(const char *dir) {
	WCHAR w[MAX_PATH * 2];
	Wide(dir, w);
	for (WCHAR *p = w + 3; *p; p++) {
		if (*p == L'\\') { *p = 0; CreateDirectoryW(w, NULL); *p = L'\\'; }
	}
	CreateDirectoryW(w, NULL);
}

// The title id from the XBE's certificate (header at 0x10000: certificate address at +0x118)
static DWORD ReadTitleId(const char *xbe) {
	FILE *f = fopen(xbe, "rb");
	DWORD id = 0;
	if (!f) return 0;
	unsigned char head[0x1000];
	size_t n = fread(head, 1, sizeof head, f);
	if (n >= 0x120 && memcmp(head, "XBEH", 4) == 0) {
		DWORD base = *(DWORD *)(head + 0x104), cert = *(DWORD *)(head + 0x118);
		DWORD off = cert - base;
		if (off + 12 <= n) id = *(DWORD *)(head + off + 8);
		else if (fseek(f, (long)off + 8, SEEK_SET) == 0 && fread(&id, 4, 1, f) != 1) id = 0;
	}
	fclose(f);
	return id;
}

void host_paths_init(void) {
	const char *env = getenv("JSRF_GAME_DIR");
	if (env && *env) {
		snprintf(g_gameDir, sizeof g_gameDir, "%s", env);
	} else {
		GetModuleFileNameA(NULL, g_gameDir, MAX_PATH);
		char *slash = strrchr(g_gameDir, '\\');
		if (slash) *slash = 0;
	}
	size_t len = strlen(g_gameDir);
	if (len && g_gameDir[len - 1] == '\\') g_gameDir[len - 1] = 0;
	char xbe[MAX_PATH];
	snprintf(xbe, sizeof xbe, "%s\\SegaJSRF.xbe", g_gameDir);
	if (!Exists(xbe)) snprintf(xbe, sizeof xbe, "%s\\default.xbe", g_gameDir);
	g_titleId = ReadTitleId(xbe);
	const char *cache = getenv("RECOMP_CACHE_DIR");
	if (cache && *cache) snprintf(g_cacheDir, sizeof g_cacheDir, "%s", cache);
	else snprintf(g_cacheDir, sizeof g_cacheDir, "%s\\cache", g_gameDir);
	snprintf(g_udataDir, sizeof g_udataDir, "%s\\UDATA\\%08lx", g_gameDir, (unsigned long)g_titleId);
	snprintf(g_tdataDir, sizeof g_tdataDir, "%s\\TDATA\\%08lx", g_gameDir, (unsigned long)g_titleId);
	MakeDirs(g_cacheDir);
	MakeDirs(g_udataDir);
	MakeDirs(g_tdataDir);
	port_log("game folder: %s (%s, title id %08lx)\n", g_gameDir, Exists(xbe) ? xbe : "no XBE found", (unsigned long)g_titleId);
	if (!Exists(xbe)) port_log("  the game's files are not here: put jsrf_port.exe in the game folder or set JSRF_GAME_DIR\n");
}

// An Xbox path to the PC's (UTF-16, for the W functions). readOnly: the open only reads, so a cache
// drive file may come from the game folder.
static int Translate(const char *xbox, int readOnly, WCHAR *out, int outLen) {
	char host[MAX_PATH * 2];
	const char *rest = NULL, *base = NULL;
	if (xbox[0] && xbox[1] == ':' && (xbox[2] == '\\' || xbox[2] == '/' || xbox[2] == 0)) {
		rest = xbox[2] ? xbox + 3 : xbox + 2;
		switch (xbox[0] & ~0x20) {
		case 'D': case 'A': base = g_gameDir; break;
		case 'Z': case 'X': case 'Y': {
			if (readOnly && *rest) {
				snprintf(host, sizeof host, "%s\\%s", g_gameDir, rest);
				if (Exists(host)) { base = g_gameDir; break; }
			}
			base = g_cacheDir;
			break;
		}
		case 'U': base = g_udataDir; break;
		case 'T': base = g_tdataDir; break;
		default: base = NULL;
		}
	}
	if (base) {
		if (*rest) snprintf(host, sizeof host, "%s\\%s", base, rest);
		else snprintf(host, sizeof host, "%s\\", base);
	} else {
		snprintf(host, sizeof host, "%s", xbox);   // not an Xbox drive: as it is
	}
	for (char *p = host; *p; p++) if (*p == '/') *p = '\\';
	return MultiByteToWideChar(CP_ACP, 0, host, -1, out, outLen) > 0;
}

/* ---- the file functions, in place of kernel32's ---- */
#define PORT_WIN32(ret, name, decorated, params) \
	extern "C" ret WINAPI port_##name params __asm__("_" #name "@" #decorated); \
	extern "C" void *port_imp_##name __asm__("__imp__" #name "@" #decorated) = (void *)port_##name; \
	extern "C" ret WINAPI port_##name params

PORT_WIN32(HANDLE, CreateFileA, 28, (LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disposition, DWORD flags, HANDLE tmpl)) {
	WCHAR w[MAX_PATH * 2];
	int readOnly = !(access & (GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA | FILE_APPEND_DATA | DELETE)) && disposition == OPEN_EXISTING;
	if (!Translate(name, readOnly, w, MAX_PATH * 2)) { SetLastError(ERROR_PATH_NOT_FOUND); return INVALID_HANDLE_VALUE; }
	// No unbuffered reads: the Xbox's sectors are 512 bytes, a PC disk's may be 4096, and the game
	// aligns its reads for the Xbox's
	flags &= ~(DWORD)FILE_FLAG_NO_BUFFERING;
	HANDLE h = CreateFileW(w, access, share | FILE_SHARE_READ, sa, disposition, flags, tmpl);
	if (h == INVALID_HANDLE_VALUE && getenv("JSRF_PORT_LOGFILES")) port_log("open failed: %s (%lu)\n", name, GetLastError());
	return h;
}

static void FindDataToA(const WIN32_FIND_DATAW *w, WIN32_FIND_DATAA *a) {
	a->dwFileAttributes = w->dwFileAttributes;
	a->ftCreationTime = w->ftCreationTime;
	a->ftLastAccessTime = w->ftLastAccessTime;
	a->ftLastWriteTime = w->ftLastWriteTime;
	a->nFileSizeHigh = w->nFileSizeHigh;
	a->nFileSizeLow = w->nFileSizeLow;
	a->dwReserved0 = w->dwReserved0;
	a->dwReserved1 = w->dwReserved1;
	WideCharToMultiByte(CP_ACP, 0, w->cFileName, -1, a->cFileName, MAX_PATH, NULL, NULL);
	WideCharToMultiByte(CP_ACP, 0, w->cAlternateFileName, -1, a->cAlternateFileName, 14, NULL, NULL);
}

PORT_WIN32(HANDLE, FindFirstFileA, 8, (LPCSTR name, LPWIN32_FIND_DATAA data)) {
	WCHAR w[MAX_PATH * 2];
	WIN32_FIND_DATAW wd;
	if (!Translate(name, 1, w, MAX_PATH * 2)) { SetLastError(ERROR_PATH_NOT_FOUND); return INVALID_HANDLE_VALUE; }
	HANDLE h = FindFirstFileW(w, &wd);
	if (h != INVALID_HANDLE_VALUE) FindDataToA(&wd, data);
	return h;
}

PORT_WIN32(BOOL, FindNextFileA, 8, (HANDLE h, LPWIN32_FIND_DATAA data)) {
	WIN32_FIND_DATAW wd;
	if (!FindNextFileW(h, &wd)) return FALSE;
	FindDataToA(&wd, data);
	return TRUE;
}

PORT_WIN32(BOOL, CreateDirectoryA, 8, (LPCSTR name, LPSECURITY_ATTRIBUTES sa)) {
	WCHAR w[MAX_PATH * 2];
	if (!Translate(name, 0, w, MAX_PATH * 2)) { SetLastError(ERROR_PATH_NOT_FOUND); return FALSE; }
	return CreateDirectoryW(w, sa);
}

PORT_WIN32(BOOL, RemoveDirectoryA, 4, (LPCSTR name)) {
	WCHAR w[MAX_PATH * 2];
	if (!Translate(name, 0, w, MAX_PATH * 2)) { SetLastError(ERROR_PATH_NOT_FOUND); return FALSE; }
	return RemoveDirectoryW(w);
}

PORT_WIN32(BOOL, DeleteFileA, 4, (LPCSTR name)) {
	WCHAR w[MAX_PATH * 2];
	if (!Translate(name, 0, w, MAX_PATH * 2)) { SetLastError(ERROR_PATH_NOT_FOUND); return FALSE; }
	return DeleteFileW(w);
}

PORT_WIN32(BOOL, CopyFileA, 12, (LPCSTR from, LPCSTR to, BOOL failIfExists)) {
	WCHAR a[MAX_PATH * 2], b[MAX_PATH * 2];
	if (!Translate(from, 1, a, MAX_PATH * 2) || !Translate(to, 0, b, MAX_PATH * 2)) { SetLastError(ERROR_PATH_NOT_FOUND); return FALSE; }
	return CopyFileW(a, b, failIfExists);
}

PORT_WIN32(BOOL, MoveFileA, 8, (LPCSTR from, LPCSTR to)) {
	WCHAR a[MAX_PATH * 2], b[MAX_PATH * 2];
	if (!Translate(from, 0, a, MAX_PATH * 2) || !Translate(to, 0, b, MAX_PATH * 2)) { SetLastError(ERROR_PATH_NOT_FOUND); return FALSE; }
	return MoveFileW(a, b);
}

PORT_WIN32(BOOL, SetFileAttributesA, 8, (LPCSTR name, DWORD attributes)) {
	WCHAR w[MAX_PATH * 2];
	if (!Translate(name, 0, w, MAX_PATH * 2)) { SetLastError(ERROR_PATH_NOT_FOUND); return FALSE; }
	return SetFileAttributesW(w, attributes);
}

PORT_WIN32(DWORD, GetFileAttributesA, 4, (LPCSTR name)) {
	WCHAR w[MAX_PATH * 2];
	if (!Translate(name, 1, w, MAX_PATH * 2)) { SetLastError(ERROR_PATH_NOT_FOUND); return INVALID_FILE_ATTRIBUTES; }
	return GetFileAttributesW(w);
}

// The Xbox reports its drives' free space; the PC's disk can be huge, so it is capped at what a
// console's partition could hold (the game does sums with it in 32 bits in places).
PORT_WIN32(BOOL, GetDiskFreeSpaceExA, 16, (LPCSTR name, PULARGE_INTEGER avail, PULARGE_INTEGER total, PULARGE_INTEGER freeAll)) {
	ULARGE_INTEGER a, t, f;
	WCHAR w[MAX_PATH * 2];
	if (!Translate(name, 1, w, MAX_PATH * 2) || !GetDiskFreeSpaceExW(w, &a, &t, &f)) {
		a.QuadPart = t.QuadPart = f.QuadPart = 0;
	}
	const ULONGLONG cap = 4000ull * 1024 * 1024;
	if (a.QuadPart > cap) a.QuadPart = cap;
	if (t.QuadPart > cap) t.QuadPart = cap;
	if (f.QuadPart > cap) f.QuadPart = cap;
	if (avail) *avail = a;
	if (total) *total = t;
	if (freeAll) *freeAll = f;
	return TRUE;
}
