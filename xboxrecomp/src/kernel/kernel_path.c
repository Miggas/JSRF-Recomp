/*
 * kernel_path.c - Xbox device-path translation
 *
 * Translates Xbox device-style paths to host filesystem paths:
 *   \Device\CdRom0\  -> <game_dir>/
 *   D:\               -> <game_dir>/
 *   T:\               -> <save_dir>/TitleData/
 *   U:\               -> <save_dir>/UserData/
 *   Z:\               -> <save_dir>/Cache/
 *
 * The Win32 build emits UTF-16 paths (for CreateFileW); the Linux build
 * emits UTF-8 paths with '/' separators (for open()).
 */

#include "kernel.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

/* A project may set this to watch every guest path the kernel translates (for
 * example to print who opened a file). NULL by default. */
void (*g_xbox_path_hook)(const char *xbox_path) = NULL;


/* ── v315: the cache drive and the partition devices, placed by the title ──
 * (Idea by Miggas.) xbox_path_layout(), called before xbox_path_init(), can
 *  - put the cache drive (Z:, partitions 3-5) in a folder of its own instead
 *    of <save_dir>/Cache;
 *  - put the partition devices' image files somewhere else than save_dir
 *    (a temporary folder: they hold nothing of the player's: a partition
 *    table written at every start and the format a title gives its cache
 *    drive);
 *  - serve the cache drive's files from the game folder: a title that keeps
 *    copies of its disc files on the cache drive (JSRF opens z:\Media\...,
 *    and on a miss reads d:\Media\..., writes a "~" copy and renames it) has
 *    its read-only opens of z:\X answered with <game_dir>\X when that file is
 *    there, so it finds them "cached" and never copies; what it opens to
 *    write still goes to the cache folder (its own files).
 * The opener says whether it only reads (xbox_path_intent), as the path
 * alone can't tell; anything else is taken for a write. */
static char s_layout_cache[MAX_PATH], s_layout_dev[MAX_PATH];
static int s_layout_media;
static XBOX_THREAD_LOCAL int s_intent_read;
static XBOX_THREAD_LOCAL int s_last_overlay;   /* the last translation was one */

int xbox_path_last_overlay(void)
{
    return s_last_overlay;
}

void xbox_path_layout(const char *cache_dir, const char *device_dir, int cache_from_game)
{
    snprintf(s_layout_cache, sizeof s_layout_cache, "%s", cache_dir ? cache_dir : "");
    snprintf(s_layout_dev, sizeof s_layout_dev, "%s", device_dir ? device_dir : "");
    s_layout_media = cache_from_game;
}

void xbox_path_intent(int read_only)
{
    s_intent_read = read_only;
}

/* the rule for the cache drive (its sub-folder is "Cache") */
static int rule_is_cache(int i);

/*
 * Helper: check if an ANSI string starts with a prefix (case-insensitive).
 * Returns the number of chars consumed from the prefix, or 0 if no match.
 * Platform-independent.
 */
static int match_prefix(const char* path, const char* prefix)
{
    int i = 0;
    while (prefix[i]) {
        if (tolower((unsigned char)path[i]) != tolower((unsigned char)prefix[i]))
            return 0;
        i++;
    }
    return i;
}

/* A device-path translation rule, shared by both backends. */
typedef struct {
    const char* prefix;     /* Xbox path prefix (backslash form)         */
    int         to_save;    /* 1 = under save_dir, 0 = under game_dir    */
    const char* sub_win;    /* sub-directory, Win32 backslash form       */
    const char* sub_posix;  /* sub-directory, POSIX slash form           */
} path_rule;

static const path_rule s_rules[] = {
    { "\\Device\\CdRom0\\",                   0, NULL,         NULL          },
    { "\\Device\\Harddisk0\\Partition1\\",    0, NULL,         NULL          },
    /* The rest of the disk. Partition 0 is the whole raw device, 2 holds
     * system data, and 3-5 are the per-title caches behind X:, Y: and Z:.
     * Without these the path layer reported "Unrecognized Xbox path" and
     * NtOpenFile returned STATUS_OBJECT_PATH_NOT_FOUND; DSTEAL_JP probes
     * partition0 at startup and treats the failure as fatal.
     *
     * No trailing separator: the probe opens the device itself, with nothing
     * after it. Listed after Partition1 so that keeps its own mapping. */
    /* Partition2 is C:, the system partition. On a console that is where the
     * dashboard and its own assets live, and the dashboard opens them by
     * device path as well as through Y:, so a path *under* partition2 is an
     * ordinary asset read and belongs in the game dir -- the same place Y:
     * already goes. Only the bare device keeps the system-data image, which
     * is why this rule carries the trailing separator and is listed first. */
    { "\\Device\\Harddisk0\\Partition2\\",    0, NULL,         NULL          },
    { "C:\\",                                 0, NULL,         NULL          },
    { "\\??\\C:\\",                           0, NULL,         NULL          },
    { "\\Device\\Harddisk0\\Partition2",     1, "\\SystemData", "/SystemData" },
    { "\\Device\\Harddisk0\\Partition3",     1, "\\Cache",   "/Cache"      },
    { "\\Device\\Harddisk0\\Partition4",     1, "\\Cache",   "/Cache"      },
    { "\\Device\\Harddisk0\\Partition5",     1, "\\Cache",   "/Cache"      },
    { "D:\\",                                 0, NULL,         NULL          },
    { "d:\\",                                 0, NULL,         NULL          },
    /* Y: is the Xbox dashboard partition; the dashboard opens its assets
     * (e.g. "Y:\default.xip") from there. Map it to the game dir. */
    { "Y:\\",                                 0, NULL,         NULL          },
    { "y:\\",                                 0, NULL,         NULL          },
    { "T:\\",                                 1, "\\TitleData","/TitleData"  },
    { "U:\\",                                 1, "\\UserData", "/UserData"   },
    { "Z:\\",                                 1, "\\Cache",    "/Cache"      },
    { "\\??\\D:\\",                           0, NULL,         NULL          },
    { "\\??\\Y:\\",                           0, NULL,         NULL          },
    { "\\??\\y:\\",                           0, NULL,         NULL          },
    { "\\??\\T:\\",                           1, "\\TitleData","/TitleData"  },
};
#define PATH_RULE_COUNT ((int)(sizeof(s_rules) / sizeof(s_rules[0])))

static int rule_is_cache(int i)
{
    return s_rules[i].sub_posix && !strcmp(s_rules[i].sub_posix, "/Cache");
}

/*
 * Rewrite a path through a drive letter the title mapped for itself.
 *
 * Titles do their own mounting. Wreckless calls IoCreateSymbolicLink at guest
 * 0x000E9B1D to link "\??\Z:" to "\Device\Harddisk0\Partition1\", then loads
 * every asset through z:\. kernel_io.c has recorded that link since it was
 * written, but nothing ever read the table back, so the static rule below --
 * Z: is the cache partition, which is true of the console in general and wrong
 * for this title -- sent every asset open to the save directory and it failed
 * with ERROR_FILE_NOT_FOUND.
 *
 * Accepts "Z:\rest" and "\??\Z:\rest"; the table is keyed on the "\??\Z:" form
 * the kernel actually registers.
 *
 * Deliberately conservative: the rewritten path is returned only when it
 * matches a static rule. A link whose target this layer has no rule for would
 * otherwise turn a path that translated adequately into one that does not
 * translate at all.
 *
 * Returns 1 and fills `out` on success, 0 to leave the path alone.
 */
static int resolve_symlink(const char* xbox_path, char* out, size_t out_size)
{
    char        link[8];
    const char* rest;
    const char* target;
    size_t      tlen, rlen;
    int         i;

    if (!xbox_path || !out || out_size == 0)
        return 0;

    if (match_prefix(xbox_path, "\\??\\") && xbox_path[4] && xbox_path[5] == ':')
        xbox_path += 4;
    if (!xbox_path[0] || xbox_path[1] != ':')
        return 0;
    rest = xbox_path + 2;

    link[0] = '\\';
    link[1] = '?';
    link[2] = '?';
    link[3] = '\\';
    link[4] = (char)toupper((unsigned char)xbox_path[0]);
    link[5] = ':';
    link[6] = '\0';

    target = xbox_LookupSymbolicLink(link);
    if (!target || !target[0])
        return 0;

    while (*rest == '\\' || *rest == '/')
        rest++;

    tlen = strlen(target);
    rlen = strlen(rest);
    if (tlen + rlen + 2 > out_size)
        return 0;

    memcpy(out, target, tlen);
    if (tlen && target[tlen - 1] != '\\' && target[tlen - 1] != '/')
        out[tlen++] = '\\';
    memcpy(out + tlen, rest, rlen);
    out[tlen + rlen] = '\0';

    for (i = 0; i < PATH_RULE_COUNT; i++) {
        if (match_prefix(out, s_rules[i].prefix))
            return 1;           /* the target is somewhere we can place */
    }
    return 0;
}

/* ======================================================================== */
/* Shared by both backends, for the same reason as xbox_LastFileError: the
 * bridge calls it unconditionally, and a _WIN32-only definition breaks every
 * POSIX link. The Win32 backend fills this during translation; the POSIX one
 * does not yet, so it reads empty there. */
static XBOX_THREAD_LOCAL wchar_t s_last_host_path_shared[MAX_PATH];

const wchar_t *xbox_LastHostPath(void)
{
    return s_last_host_path_shared;
}

#if defined(_WIN32)
/* ======================================================================== */

#include <shlobj.h>
#include <winioctl.h>

static WCHAR s_game_dir[MAX_PATH];
static WCHAR s_save_dir[MAX_PATH];
static WCHAR s_cache_dir[MAX_PATH];        /* v315: Z:, partitions 3-5 */
static WCHAR s_dev_dir[MAX_PATH];          /* v315: the partition images */
static BOOL  s_initialized = FALSE;

/*
 * The raw disk device, \Device\Harddisk0\Partition0.
 *
 * A title opens it to read the Xbox partition table at sector 4 (offset 0x800)
 * and find the cache partitions behind X:, Y: and Z: -- XAPI's utility-drive
 * mount does exactly that, and DSTEAL_JP calls HalReturnToFirmware when the
 * read fails. A directory cannot answer a 512-byte read at a file offset, so
 * the device is backed by an image file instead.
 *
 * The table is the standard retail geometry. This is emulating a device that
 * has to be there, not fabricating anything the title owns.
 */
#define XBOX_DISK_IMAGE_NAME   L"Partition0.img"
#define XBOX_PART_TABLE_OFFSET 0x800
#define XBOX_PART_IN_USE       0x80000000u

static void xbox_write_partition_table(const WCHAR *path)
{
    /* name[16], flags, lba_start, lba_size, reserved -- 32 bytes each */
    static const struct { const char *name; ULONG start, size; } parts[] = {
        { "XBOX_PART_X",  0x00000400, 0x00177000 },  /* X: cache      */
        { "XBOX_PART_Y",  0x00177400, 0x00177000 },  /* Y: cache      */
        { "XBOX_PART_Z",  0x002EE400, 0x00177000 },  /* Z: cache      */
        { "XBOX_PART_C",  0x00465400, 0x000FA000 },  /* C: system     */
        { "XBOX_PART_E",  0x0055F400, 0x00465400 },  /* E: game/save  */
    };
    unsigned char sector[512];
    HANDLE h;
    DWORD written;
    LARGE_INTEGER off;
    size_t i;

    h = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                    OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;

    memset(sector, 0, sizeof(sector));
    memcpy(sector, "****PARTINFO****", 16);
    for (i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) {
        unsigned char *e = sector + 48 + i * 32;   /* 16 magic + 32 reserved */
        size_t n = strlen(parts[i].name);
        memset(e, ' ', 16);
        memcpy(e, parts[i].name, n < 16 ? n : 16);
        *(ULONG *)(e + 16) = XBOX_PART_IN_USE;
        *(ULONG *)(e + 20) = parts[i].start;
        *(ULONG *)(e + 24) = parts[i].size;
        *(ULONG *)(e + 28) = 0;
    }

    off.QuadPart = XBOX_PART_TABLE_OFFSET;
    if (SetFilePointerEx(h, off, NULL, FILE_BEGIN))
        WriteFile(h, sector, sizeof(sector), &written, NULL);
    CloseHandle(h);
}

/*
 * Map a partition device onto an image file.
 *
 * Matches "\Device\Harddisk0\PartitionN" with nothing below it, which is how a
 * device is opened. Anything with a path under it -- Partition1\TDATA and the
 * like -- is an ordinary filesystem access and falls through to the rules
 * table, which puts it in a directory.
 *
 * Partition0 is the whole disk and carries the partition table written above.
 * The rest start empty, which is what an unformatted partition looks like, so
 * a title that wants a filesystem there formats one.
 */
static BOOL xbox_partition_device_path(const char *xbox_path, WCHAR *out, DWORD n)
{
    static const char *prefix = "\\Device\\Harddisk0\\Partition";
    int len = match_prefix(xbox_path, prefix);
    int digit;
    const char *rest;

    if (!len)
        return FALSE;
    digit = xbox_path[len];
    if (digit < '0' || digit > '9')
        return FALSE;

    rest = xbox_path + len + 1;
    /* Nothing below it, allowing for a single trailing separator. */
    if (*rest == '\\' || *rest == '/')
        rest++;
    if (*rest != '\0')
        return FALSE;

    swprintf_s(out, n, L"%s\\Partition%c.img", s_dev_dir, (WCHAR)digit);
    return TRUE;
}

void xbox_path_init(const char* game_dir, const char* save_dir)
{
    WCHAR save_base[MAX_PATH];

    /* The fallbacks used to name Burnout 3 specifically, so any other title
     * that passed NULL silently pointed its game dir and its saves at another
     * game's folders. Generic now -- a caller that wants a title-specific
     * location should pass one. */
    if (game_dir) {
        MultiByteToWideChar(CP_UTF8, 0, game_dir, -1, s_game_dir, MAX_PATH);
    } else {
        /* Neutral default: the CWD's "game" subdirectory, which is the
         * layout the game projects use (see templates/new-game). */
        GetCurrentDirectoryW(MAX_PATH, s_game_dir);
    }

    if (save_dir) {
        MultiByteToWideChar(CP_UTF8, 0, save_dir, -1, s_save_dir, MAX_PATH);
    } else {
        if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, save_base))) {
            swprintf_s(s_save_dir, MAX_PATH, L"%s\\xboxrecomp", save_base);
        } else {
            GetCurrentDirectoryW(MAX_PATH, s_save_dir);
            wcscat_s(s_save_dir, MAX_PATH, L"\\SaveData");
        }
    }

    size_t len = wcslen(s_game_dir);
    if (len > 0 && s_game_dir[len - 1] == L'\\')
        s_game_dir[len - 1] = L'\0';

    len = wcslen(s_save_dir);
    if (len > 0 && s_save_dir[len - 1] == L'\\')
        s_save_dir[len - 1] = L'\0';

    /* Absolute, because SHCreateDirectoryExW below only accepts a fully
     * qualified path: handed the relative "saves" a host passes, it fails with
     * ERROR_BAD_PATHNAME and creates nothing. The partition images then cannot
     * be created either, and a title that opens \Device\Harddisk0\Partition1\
     * at boot gets STATUS_OBJECT_PATH_NOT_FOUND and quits to the dashboard.
     * It only ever worked where someone had made the directory by hand. */
    {
        WCHAR full[MAX_PATH];
        if (GetFullPathNameW(s_save_dir, MAX_PATH, full, NULL))
            wcscpy_s(s_save_dir, MAX_PATH, full);
    }
    /* v315: the cache drive's and the devices' folders (xbox_path_layout) */
    {
        WCHAR full[MAX_PATH];
        if (s_layout_cache[0]) {
            MultiByteToWideChar(CP_UTF8, 0, s_layout_cache, -1, s_cache_dir, MAX_PATH);
            if (GetFullPathNameW(s_cache_dir, MAX_PATH, full, NULL))
                wcscpy_s(s_cache_dir, MAX_PATH, full);
        } else
            swprintf_s(s_cache_dir, MAX_PATH, L"%s\\Cache", s_save_dir);
        if (s_layout_dev[0]) {
            MultiByteToWideChar(CP_UTF8, 0, s_layout_dev, -1, s_dev_dir, MAX_PATH);
            if (GetFullPathNameW(s_dev_dir, MAX_PATH, full, NULL))
                wcscpy_s(s_dev_dir, MAX_PATH, full);
        } else
            wcscpy_s(s_dev_dir, MAX_PATH, s_save_dir);
    }

    /* Create the save-side directories. T:/U:/Z: map into subdirectories of
     * save_dir, and a title that opens a file there with a create disposition
     * fails if the parent does not exist -- which reads as "cannot create save
     * file" and sends the title down its init-failure path. Halo asserts
     * exactly that at saved games/game_state_xbox.c:97 and then unwinds,
     * clearing global_d3d_device on the way out, so a missing directory
     * surfaces as a graphics failure.
     *
     * Cheap and idempotent: SHCreateDirectoryExW builds intermediates and is
     * happy if they already exist. */
    {
        static const WCHAR *subs[] = { L"TitleData", L"UserData", L"Cache",
                                       L"SystemData" };
        WCHAR image[MAX_PATH];
        WCHAR dir[MAX_PATH];
        /* v315: with a layout set, the folders are made when first used
         * (the translation makes them), so none is left empty */
        if (!s_layout_cache[0] && !s_layout_dev[0]) {
            SHCreateDirectoryExW(NULL, s_save_dir, NULL);
            for (int i = 0; i < (int)(sizeof(subs) / sizeof(subs[0])); i++) {
                swprintf_s(dir, MAX_PATH, L"%s\\%s", s_save_dir, subs[i]);
                SHCreateDirectoryExW(NULL, dir, NULL);
            }
        }
        SHCreateDirectoryExW(NULL, s_dev_dir, NULL);
        swprintf_s(image, MAX_PATH, L"%s\\%s", s_dev_dir, XBOX_DISK_IMAGE_NAME);
        xbox_write_partition_table(image);
        /* The other partition devices, sized to the same geometry the table
         * above describes, so a title that asks the device how big it is gets
         * an answer consistent with the table it just read. Marked sparse
         * first: the cache partitions are 750 MB each and none of that is
         * touched until something writes to it. */
        {
            static const ULONGLONG part_sectors[6] = {
                0,             /* 0: whole disk, sized below      */
                0x00465400ull, /* 1: E: game and saves            */
                0x000FA000ull, /* 2: C: system                    */
                0x00177000ull, /* 3: X: cache                     */
                0x00177000ull, /* 4: Y: cache                     */
                0x00177000ull, /* 5: Z: cache                     */
            };
            for (int p = 1; p <= 5; p++) {
                HANDLE h;
                DWORD ret;
                LARGE_INTEGER end;

                swprintf_s(image, MAX_PATH, L"%s\\Partition%d.img",
                           s_dev_dir, p);
                h = CreateFileW(image, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                                OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
                if (h == INVALID_HANDLE_VALUE)
                    continue;
                DeviceIoControl(h, FSCTL_SET_SPARSE, NULL, 0, NULL, 0,
                                &ret, NULL);
                end.QuadPart = (LONGLONG)(part_sectors[p] * 512ull);
                if (SetFilePointerEx(h, end, NULL, FILE_BEGIN))
                    SetEndOfFile(h);
                CloseHandle(h);
            }
        }
    }

    s_initialized = TRUE;
    xbox_log(XBOX_LOG_INFO, XBOX_LOG_PATH, "Path init: game=%S, save=%S", s_game_dir, s_save_dir);
}


/* v315: tidy the folder the cache drive and the partition images used to be
 * in (save_dir) once a layout puts them elsewhere: the images go; each file
 * under its Cache folder goes when the game folder has the same file (a copy
 * the title made of a disc file: same size, or rounded up to 512 bytes as
 * the title writes them), else moves to the cache folder (the title's own
 * files); folders left empty go, the old folder itself too. Nothing the
 * player keeps elsewhere is touched. Returns the number of copies removed. */
static int tidy_dir_w(const WCHAR *dir, size_t base_len, int *moved)
{
    WCHAR pat[MAX_PATH], p[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE f;
    int n = 0;
    swprintf_s(pat, MAX_PATH, L"%s\\*", dir);
    f = FindFirstFileW(pat, &fd);
    if (f == INVALID_HANDLE_VALUE)
        return 0;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L".."))
            continue;
        swprintf_s(p, MAX_PATH, L"%s\\%s", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            n += tidy_dir_w(p, base_len, moved);
            RemoveDirectoryW(p);              /* only when empty */
        } else {
            WCHAR orig[MAX_PATH], to[MAX_PATH];
            WIN32_FILE_ATTRIBUTE_DATA a;
            ULONGLONG cs = ((ULONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
            const WCHAR *rel = p + base_len;
            while (*rel == L'\\') rel++;
            swprintf_s(orig, MAX_PATH, L"%s\\%s", s_game_dir, rel);
            if (GetFileAttributesExW(orig, GetFileExInfoStandard, &a)
                    && !(a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                ULONGLONG os = ((ULONGLONG)a.nFileSizeHigh << 32) | a.nFileSizeLow;
                if (cs == os || cs == ((os + 511) & ~511ull)) {
                    if (DeleteFileW(p)) n++;
                    continue;
                }
            }
            swprintf_s(to, MAX_PATH, L"%s\\%s", s_cache_dir, rel);
            {
                WCHAR d[MAX_PATH], *sl;
                wcscpy_s(d, MAX_PATH, to);
                sl = wcsrchr(d, L'\\');
                if (sl) { *sl = 0; SHCreateDirectoryExW(NULL, d, NULL); }
            }
            if (MoveFileExW(p, to, MOVEFILE_COPY_ALLOWED)) (*moved)++;
        }
    } while (FindNextFileW(f, &fd));
    FindClose(f);
    return n;
}

void xbox_path_tidy_old(void)
{
    WCHAR p[MAX_PATH];
    int i, n, moved = 0, imgs = 0;
    static const WCHAR *subs[] = { L"Cache", L"TitleData", L"UserData", L"SystemData" };
    if (!s_initialized || !_wcsicmp(s_dev_dir, s_save_dir)
            || GetFileAttributesW(s_save_dir) == INVALID_FILE_ATTRIBUTES)
        return;
    for (i = 0; i <= 5; i++) {
        swprintf_s(p, MAX_PATH, L"%s\\Partition%d.img", s_save_dir, i);
        if (DeleteFileW(p)) imgs++;
    }
    swprintf_s(p, MAX_PATH, L"%s\\Cache", s_save_dir);
    n = _wcsicmp(p, s_cache_dir) ? tidy_dir_w(p, wcslen(p), &moved) : 0;
    for (i = 0; i < 4; i++) {
        swprintf_s(p, MAX_PATH, L"%s\\%s", s_save_dir, subs[i]);
        RemoveDirectoryW(p);                  /* only when empty */
    }
    RemoveDirectoryW(s_save_dir);
    fprintf(stderr, "[PATH] old %S tidied: %d partition images and %d cache copies of game files removed, "
            "%d of the game's own files moved to %S%s\n", s_save_dir, imgs, n, moved, s_cache_dir,
            GetFileAttributesW(s_save_dir) == INVALID_FILE_ATTRIBUTES ? "; the folder is gone"
                                                                    : "; other files kept there");
}

/* The host path the last translation produced.
 *
 * A caller that wants to act on the file a title just opened -- playing an FMV
 * the host can decode itself, say -- has the guest path but not the host one,
 * and re-deriving it would duplicate every rule above. */
/* Thread-local: several threads open files at once, and a plain static let one
 * thread's translation overwrite another's between the translate and the read.
 * That showed up as the FMV trigger firing on roughly two runs in three. */

static void xbox_remember_host_path(const wchar_t *p)
{
    if (p) wcsncpy_s(s_last_host_path_shared, MAX_PATH, p, _TRUNCATE);
}



BOOL xbox_translate_path(const char* xbox_path, xbox_host_char* host_path_buf, DWORD buf_size)
{
    const char*  remainder = NULL;
    const WCHAR* base_dir  = NULL;
    const char*  sub_dir   = NULL;
    int          skip;

    if (!xbox_path || !host_path_buf || buf_size == 0)
        return FALSE;

    if (!s_initialized)
        xbox_path_init(NULL, NULL);
    s_last_overlay = 0;                         /* v315 */

    {
        char linked[512];
        if (resolve_symlink(xbox_path, linked, sizeof(linked)))
            return xbox_translate_path(linked, host_path_buf, buf_size);
    }

    if (xbox_partition_device_path(xbox_path, host_path_buf, buf_size)) {
        fprintf(stderr, "  [PATH] %s -> partition image\n", xbox_path);
        fflush(stderr);
        return TRUE;
    }

    for (int i = 0; i < PATH_RULE_COUNT; i++) {
        skip = match_prefix(xbox_path, s_rules[i].prefix);
        if (skip) {
            remainder = xbox_path + skip;
            base_dir  = s_rules[i].to_save ? s_save_dir : s_game_dir;
            sub_dir   = s_rules[i].sub_win;
            if (rule_is_cache(i)) {
                /* v315: the cache drive's own folder; a read of a file the
                 * game folder has is answered from there */
                const char *r = remainder;
                while (*r == '\\' || *r == '/')
                    r++;
                if (s_layout_media && s_intent_read && *r) {
                    WCHAR rw[MAX_PATH], cand[MAX_PATH];
                    DWORD a;
                    MultiByteToWideChar(CP_ACP, 0, r, -1, rw, MAX_PATH);
                    for (WCHAR *q = rw; *q; q++)
                        if (*q == L'/') *q = L'\\';
                    swprintf_s(cand, MAX_PATH, L"%s\\%s", s_game_dir, rw);
                    a = GetFileAttributesW(cand);
                    if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY)) {
                        fprintf(stderr, "  [PATH] %s (read from the game folder, not copied to the cache)\n", xbox_path);
                        fflush(stderr);
                        wcscpy_s(host_path_buf, buf_size, cand);
                        xbox_remember_host_path(host_path_buf);
                        s_last_overlay = 1;
                        return TRUE;
                    }
                }
                base_dir = s_cache_dir;
                sub_dir  = NULL;
                SHCreateDirectoryExW(NULL, s_cache_dir, NULL);
            }
            goto translate;
        }
    }

    xbox_log(XBOX_LOG_WARN, XBOX_LOG_PATH, "Unrecognized Xbox path: %s", xbox_path);
    MultiByteToWideChar(CP_ACP, 0, xbox_path, -1, host_path_buf, buf_size);
    return TRUE;

translate:
    if (g_xbox_path_hook)
        g_xbox_path_hook(xbox_path);
    fprintf(stderr, "  [PATH] %s\n", xbox_path);
    fflush(stderr);
    {
        WCHAR remainder_wide[MAX_PATH];
        MultiByteToWideChar(CP_ACP, 0, remainder, -1, remainder_wide, MAX_PATH);

        for (WCHAR* p = remainder_wide; *p; p++) {
            if (*p == L'/') *p = L'\\';
        }

        if (sub_dir) {
            WCHAR sub_wide[MAX_PATH];
            MultiByteToWideChar(CP_ACP, 0, sub_dir, -1, sub_wide, MAX_PATH);
            swprintf_s(host_path_buf, buf_size, L"%s%s\\%s", base_dir, sub_wide, remainder_wide);

            WCHAR dir_path[MAX_PATH];
            swprintf_s(dir_path, MAX_PATH, L"%s%s", base_dir, sub_wide);
            CreateDirectoryW(s_save_dir, NULL);
            CreateDirectoryW(dir_path, NULL);
        } else {
            swprintf_s(host_path_buf, buf_size, L"%s\\%s", base_dir, remainder_wide);
        }

        /* An empty remainder means the title opened the device itself, so
         * the join above leaves a trailing separator -- which CreateFileW
         * rejects even with FILE_FLAG_BACKUP_SEMANTICS, turning an existing
         * directory into STATUS_OBJECT_PATH_NOT_FOUND. */
        {
            size_t n = wcslen(host_path_buf);
            while (n > 1 && (host_path_buf[n - 1] == L'\\'
                             || host_path_buf[n - 1] == L'/'))
                host_path_buf[--n] = L'\0';
        }

        XBOX_TRACE(XBOX_LOG_PATH, "%s -> %S", xbox_path, host_path_buf);
        xbox_remember_host_path(host_path_buf);
        return TRUE;
    }
}

/* ======================================================================== */
#else /* !_WIN32  -- POSIX / Linux */
/* ======================================================================== */
/* v244: brought level with the Windows side above for the native Linux
 * build: the partition devices are image files (JSRF reads the partition
 * table from Partition0 at start-up and quits to the dashboard without it),
 * the save-side folders are made at init, every translation is logged as
 * [PATH], and -- Linux file names being case-sensitive and the game asking
 * for D:\Media\... whatever the case on disk -- a path that does not exist
 * as asked is looked up again ignoring case, one component at a time. */

#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>

static char s_game_dir[MAX_PATH];
static char s_save_dir[MAX_PATH];
static char s_cache_dir[MAX_PATH];         /* v315: Z:, partitions 3-5 */
static char s_dev_dir[MAX_PATH];           /* v315: the partition images */
static BOOL s_initialized = FALSE;

#define XBOX_PART_TABLE_OFFSET 0x800
#define XBOX_PART_IN_USE       0x80000000u

/* Strip a single trailing '/' (but never the root '/'). */
static void strip_trailing_slash(char* s)
{
    size_t len = strlen(s);
    if (len > 1 && s[len - 1] == '/')
        s[len - 1] = '\0';
}

/* Recursively create a directory and all missing parents. */
static void mkdir_p(const char* path)
{
    char tmp[MAX_PATH];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof(tmp))
        return;
    memcpy(tmp, path, len + 1);

    for (char* p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, 0755) != 0 && errno != EEXIST)
                xbox_log(XBOX_LOG_WARN, XBOX_LOG_PATH, "mkdir %s: %s", tmp, strerror(errno));
            *p = '/';
        }
    }
    if (mkdir(tmp, 0755) != 0 && errno != EEXIST)
        xbox_log(XBOX_LOG_WARN, XBOX_LOG_PATH, "mkdir %s: %s", tmp, strerror(errno));
}

static void xbox_write_partition_table(const char *path)
{
    static const struct { const char *name; ULONG start, size; } parts[] = {
        { "XBOX_PART_X",  0x00000400, 0x00177000 },
        { "XBOX_PART_Y",  0x00177400, 0x00177000 },
        { "XBOX_PART_Z",  0x002EE400, 0x00177000 },
        { "XBOX_PART_C",  0x00465400, 0x000FA000 },
        { "XBOX_PART_E",  0x0055F400, 0x00465400 },
    };
    unsigned char sector[512];
    size_t i;
    int fd = open(path, O_WRONLY | O_CREAT, 0644);
    if (fd < 0)
        return;
    memset(sector, 0, sizeof(sector));
    memcpy(sector, "****PARTINFO****", 16);
    for (i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) {
        unsigned char *e = sector + 48 + i * 32;
        size_t n = strlen(parts[i].name);
        uint32_t v;
        memset(e, ' ', 16);
        memcpy(e, parts[i].name, n < 16 ? n : 16);
        v = XBOX_PART_IN_USE; memcpy(e + 16, &v, 4);
        v = parts[i].start;   memcpy(e + 20, &v, 4);
        v = parts[i].size;    memcpy(e + 24, &v, 4);
        v = 0;                memcpy(e + 28, &v, 4);
    }
    if (pwrite(fd, sector, sizeof(sector), XBOX_PART_TABLE_OFFSET) != (ssize_t)sizeof(sector))
        xbox_log(XBOX_LOG_WARN, XBOX_LOG_PATH, "partition table write: %s", strerror(errno));
    close(fd);
}

static BOOL xbox_partition_device_path(const char *xbox_path, char *out, DWORD n)
{
    static const char *prefix = "\\Device\\Harddisk0\\Partition";
    int len = match_prefix(xbox_path, prefix);
    int digit;
    const char *rest;
    if (!len)
        return FALSE;
    digit = xbox_path[len];
    if (digit < '0' || digit > '9')
        return FALSE;
    rest = xbox_path + len + 1;
    if (*rest == '\\' || *rest == '/')
        rest++;
    if (*rest != '\0')
        return FALSE;
    snprintf(out, n, "%s/Partition%c.img", s_dev_dir, (char)digit);
    return TRUE;
}

void xbox_path_init(const char* game_dir, const char* save_dir)
{
    if (game_dir) {
        snprintf(s_game_dir, sizeof(s_game_dir), "%s", game_dir);
    } else {
        char cwd[MAX_PATH];
        if (!getcwd(cwd, sizeof(cwd)))
            snprintf(cwd, sizeof(cwd), ".");
        snprintf(s_game_dir, sizeof(s_game_dir), "%s/game", cwd);
    }

    if (save_dir) {
        snprintf(s_save_dir, sizeof(s_save_dir), "%s", save_dir);
    } else {
        const char* xdg = getenv("XDG_DATA_HOME");
        if (xdg && xdg[0]) {
            snprintf(s_save_dir, sizeof(s_save_dir), "%s/xboxrecomp", xdg);
        } else {
            const char* home = getenv("HOME");
            snprintf(s_save_dir, sizeof(s_save_dir), "%s/.local/share/xboxrecomp",
                     (home && home[0]) ? home : ".");
        }
    }

    strip_trailing_slash(s_game_dir);
    strip_trailing_slash(s_save_dir);
    {
        char full[4096];                    /* realpath writes up to PATH_MAX */
        if (realpath(s_save_dir, full) || (mkdir_p(s_save_dir), realpath(s_save_dir, full)))
            snprintf(s_save_dir, sizeof(s_save_dir), "%s", full);
    }

    /* v315: the cache drive's and the devices' folders (xbox_path_layout) */
    if (s_layout_cache[0])
        snprintf(s_cache_dir, sizeof s_cache_dir, "%s", s_layout_cache);
    else
        snprintf(s_cache_dir, sizeof s_cache_dir, "%s/Cache", s_save_dir);
    snprintf(s_dev_dir, sizeof s_dev_dir, "%s", s_layout_dev[0] ? s_layout_dev : s_save_dir);
    strip_trailing_slash(s_cache_dir);
    strip_trailing_slash(s_dev_dir);

    /* the save-side folders and the partition images, as on Windows */
    {
        static const char *subs[] = { "TitleData", "UserData", "Cache", "SystemData" };
        static const unsigned long long part_sectors[6] = {
            0, 0x00465400ull, 0x000FA000ull, 0x00177000ull, 0x00177000ull, 0x00177000ull,
        };
        char p[MAX_PATH + 32];
        int i;
        if (!s_layout_cache[0] && !s_layout_dev[0]) {   /* v315: else made when used */
            mkdir_p(s_save_dir);
            for (i = 0; i < (int)(sizeof(subs) / sizeof(subs[0])); i++) {
                snprintf(p, sizeof p, "%s/%s", s_save_dir, subs[i]);
                mkdir_p(p);
            }
        }
        mkdir_p(s_dev_dir);
        snprintf(p, sizeof p, "%s/Partition0.img", s_dev_dir);
        xbox_write_partition_table(p);
        for (i = 1; i <= 5; i++) {
            int fd;
            struct stat st;
            snprintf(p, sizeof p, "%s/Partition%d.img", s_dev_dir, i);
            fd = open(p, O_WRONLY | O_CREAT, 0644);
            if (fd < 0)
                continue;
            /* sparse: nothing is stored until written */
            if (fstat(fd, &st) == 0 && (unsigned long long)st.st_size < part_sectors[i] * 512ull)
                if (ftruncate(fd, (off_t)(part_sectors[i] * 512ull)) != 0) { /* keep going */ }
            close(fd);
        }
    }

    s_initialized = TRUE;
    xbox_log(XBOX_LOG_INFO, XBOX_LOG_PATH, "Path init: game=%s, save=%s",
             s_game_dir, s_save_dir);
}


/* v315: as the Windows side's xbox_path_tidy_old */
static void ci_resolve(char *path, size_t base_len);
static int tidy_dir_p(const char *dir, size_t base_len, int *moved)
{
    DIR *d = opendir(dir);
    struct dirent *de;
    int n = 0;
    if (!d)
        return 0;
    while ((de = readdir(d)) != NULL) {
        char p[MAX_PATH];
        struct stat st;
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
            continue;
        snprintf(p, sizeof p, "%s/%s", dir, de->d_name);
        if (lstat(p, &st) != 0)
            continue;
        if (S_ISDIR(st.st_mode)) {
            n += tidy_dir_p(p, base_len, moved);
            rmdir(p);                          /* only when empty */
        } else if (S_ISREG(st.st_mode)) {
            char orig[MAX_PATH], to[MAX_PATH], dd[MAX_PATH], *sl;
            struct stat os;
            const char *rel = p + base_len;
            while (*rel == '/') rel++;
            snprintf(orig, sizeof orig, "%s/%s", s_game_dir, rel);
            ci_resolve(orig, strlen(s_game_dir));
            if (stat(orig, &os) == 0 && S_ISREG(os.st_mode)
                    && (st.st_size == os.st_size
                        || (unsigned long long)st.st_size == (((unsigned long long)os.st_size + 511) & ~511ull))) {
                if (unlink(p) == 0) n++;
                continue;
            }
            snprintf(to, sizeof to, "%s/%s", s_cache_dir, rel);
            snprintf(dd, sizeof dd, "%s", to);
            if ((sl = strrchr(dd, '/')) != NULL) { *sl = 0; mkdir_p(dd); }
            if (rename(p, to) == 0) (*moved)++;
        }
    }
    closedir(d);
    return n;
}

void xbox_path_tidy_old(void)
{
    char p[MAX_PATH + 32];
    int i, n, moved = 0, imgs = 0;
    static const char *subs[] = { "Cache", "TitleData", "UserData", "SystemData" };
    struct stat st;
    if (!s_initialized || !strcmp(s_dev_dir, s_save_dir) || stat(s_save_dir, &st) != 0)
        return;
    for (i = 0; i <= 5; i++) {
        snprintf(p, sizeof p, "%s/Partition%d.img", s_save_dir, i);
        if (unlink(p) == 0) imgs++;
    }
    snprintf(p, sizeof p, "%s/Cache", s_save_dir);
    n = strcmp(p, s_cache_dir) ? tidy_dir_p(p, strlen(p), &moved) : 0;
    for (i = 0; i < 4; i++) {
        snprintf(p, sizeof p, "%s/%s", s_save_dir, subs[i]);
        rmdir(p);
    }
    rmdir(s_save_dir);
    fprintf(stderr, "[PATH] old %s tidied: %d partition images and %d cache copies of game files removed, "
            "%d of the game's own files moved to %s%s\n", s_save_dir, imgs, n, moved, s_cache_dir,
            stat(s_save_dir, &st) != 0 ? "; the folder is gone" : "; other files kept there");
}

/* the path as asked, or failing that the same path matched ignoring case,
 * component by component (only below the base folder; the base is ours) */
static void ci_resolve(char *path, size_t base_len)
{
    struct stat st;
    char out[MAX_PATH];
    const char *p;
    size_t o;
    if (stat(path, &st) == 0 || base_len >= strlen(path))
        return;
    memcpy(out, path, base_len);
    o = base_len;
    out[o] = 0;
    p = path + base_len;
    while (*p) {
        const char *e;
        char comp[256];
        size_t cl;
        while (*p == '/') { if (o + 1 < sizeof out) out[o++] = '/'; p++; }
        if (!*p) break;
        e = strchr(p, '/');
        cl = e ? (size_t)(e - p) : strlen(p);
        if (cl >= sizeof comp) return;
        memcpy(comp, p, cl); comp[cl] = 0;
        out[o] = 0;
        {
            char test[MAX_PATH];
            snprintf(test, sizeof test, "%s%s", out, comp);
            if (stat(test, &st) != 0) {
                DIR *d = opendir(o ? out : ".");
                struct dirent *de;
                if (d) {
                    while ((de = readdir(d)) != NULL)
                        if (!strcasecmp(de->d_name, comp)) {
                            snprintf(comp, sizeof comp, "%s", de->d_name);
                            break;
                        }
                    closedir(d);
                }
            }
        }
        if (o + strlen(comp) + 1 >= sizeof out) return;
        memcpy(out + o, comp, strlen(comp));
        o += strlen(comp);
        out[o] = 0;
        p += cl;
    }
    out[o] = 0;
    snprintf(path, MAX_PATH, "%s", out);
}

BOOL xbox_translate_path(const char* xbox_path, xbox_host_char* host_path_buf, DWORD buf_size)
{
    const char* remainder = NULL;
    const char* base_dir  = NULL;
    const char* sub_dir   = NULL;
    int         skip;

    if (!xbox_path || !host_path_buf || buf_size == 0)
        return FALSE;

    if (!s_initialized)
        xbox_path_init(NULL, NULL);
    s_last_overlay = 0;                         /* v315 */

    {
        char linked[512];
        if (resolve_symlink(xbox_path, linked, sizeof(linked)))
            return xbox_translate_path(linked, host_path_buf, buf_size);
    }

    if (xbox_partition_device_path(xbox_path, host_path_buf, buf_size)) {
        fprintf(stderr, "  [PATH] %s -> partition image\n", xbox_path);
        return TRUE;
    }

    for (int i = 0; i < PATH_RULE_COUNT; i++) {
        skip = match_prefix(xbox_path, s_rules[i].prefix);
        if (skip) {
            remainder = xbox_path + skip;
            base_dir  = s_rules[i].to_save ? s_save_dir : s_game_dir;
            sub_dir   = s_rules[i].sub_posix;
            if (rule_is_cache(i)) {
                /* v315: the cache drive's own folder; a read of a file the
                 * game folder has is answered from there (Windows' note) */
                const char *r = remainder;
                while (*r == '\\' || *r == '/')
                    r++;
                if (s_layout_media && s_intent_read && *r) {
                    char cand[MAX_PATH];
                    struct stat st;
                    size_t gl = strlen(s_game_dir);
                    snprintf(cand, sizeof cand, "%s/%s", s_game_dir, r);
                    for (char *q = cand + gl; *q; q++)
                        if (*q == '\\') *q = '/';
                    ci_resolve(cand, gl);
                    if (stat(cand, &st) == 0 && S_ISREG(st.st_mode)) {
                        fprintf(stderr, "  [PATH] %s (read from the game folder, not copied to the cache)\n", xbox_path);
                        snprintf(host_path_buf, buf_size, "%s", cand);
                        s_last_overlay = 1;
                        return TRUE;
                    }
                }
                base_dir = s_cache_dir;
                sub_dir  = NULL;
                mkdir_p(s_cache_dir);
            }
            goto translate;
        }
    }

    /* Unrecognized path: pass through, just normalize separators. */
    xbox_log(XBOX_LOG_WARN, XBOX_LOG_PATH, "Unrecognized Xbox path: %s", xbox_path);
    snprintf(host_path_buf, buf_size, "%s", xbox_path);
    for (char* p = host_path_buf; *p; p++)
        if (*p == '\\') *p = '/';
    return TRUE;

translate:
    if (g_xbox_path_hook)
        g_xbox_path_hook(xbox_path);
    fprintf(stderr, "  [PATH] %s\n", xbox_path);
    {
        char remainder_posix[MAX_PATH];
        size_t base_len = strlen(base_dir);
        snprintf(remainder_posix, sizeof(remainder_posix), "%s", remainder);

        /* Xbox paths use backslashes -> POSIX slashes. */
        for (char* p = remainder_posix; *p; p++)
            if (*p == '\\') *p = '/';

        if (sub_dir) {
            snprintf(host_path_buf, buf_size, "%s%s/%s",
                     base_dir, sub_dir, remainder_posix);

            /* Ensure the save directory tree exists. */
            char dir_path[MAX_PATH];
            snprintf(dir_path, sizeof(dir_path), "%s%s", base_dir, sub_dir);
            mkdir_p(dir_path);
            base_len = strlen(dir_path);
        } else {
            snprintf(host_path_buf, buf_size, "%s/%s", base_dir, remainder_posix);
        }

        {
            size_t n = strlen(host_path_buf);
            while (n > 1 && host_path_buf[n - 1] == '/')
                host_path_buf[--n] = '\0';
        }
        if (buf_size >= MAX_PATH)
            ci_resolve(host_path_buf, base_len);

        XBOX_TRACE(XBOX_LOG_PATH, "%s -> %s", xbox_path, host_path_buf);
        return TRUE;
    }
}

#endif /* _WIN32 */
