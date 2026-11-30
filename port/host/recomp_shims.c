/* port/host/recomp_shims.c -- what the recomp's renderer (xboxrecomp/src/kernel: nv2a_pb_exec.c,
   nv2a_render.c, nv2a_rb_gl.c; video/fb_present.c) takes from the rest of the recomp, for the native
   port: guest memory is the port's own (offset 0: the Xbox's addresses are the program's), and the
   recomp's own menus, marks, photo mode and write-watch are not here (yet). */
#include <stdint.h>
#include <stddef.h>
#include <windows.h>
#include "../../xboxrecomp/src/kernel/xbox_marks.h"

/* guest memory */
ptrdiff_t xbox_GetMemoryOffset(void) { return 0; }
uint32_t g_xbox_image_lo = 0, g_xbox_image_hi = 0;   /* no title image the GPU could write over */

/* write-watch: off, so texture changes are found by hashing */
typedef struct { uint32_t count, sum; int ok; } XboxGwMark;
int  xbox_gw_enabled(void) { return 0; }
void xbox_gw_mark(uint32_t va, uint32_t bytes, XboxGwMark *m) { (void)va; (void)bytes; if (m) m->ok = 0; }
int  xbox_gw_clean(uint32_t va, uint32_t bytes, XboxGwMark *m) { (void)va; (void)bytes; (void)m; return 0; }
void xbox_gw_host_write(const void *host, size_t len, int begin) { (void)host; (void)len; (void)begin; }
void xbox_gw_stats(uint64_t *f, uint64_t *p, uint64_t *m) { if (f) *f = 0; if (p) *p = 0; if (m) *m = 0; }

/* the recomp's frame counter and clock hold */
void xbox_Nv2aFrameCounterFlip(void) {}
void xbox_HoldClock(int on) { (void)on; }
volatile LONG g_xbox_game_held;
void (*g_thread_watch_hook)(const char *name);

/* the recomp's menus, quit window and photo mode: none */
int xbox_DialogOpen(void) { return 0; }
int xbox_QuitDialogOpen(void) { return 0; }
void xbox_QuitDialogPoll(void) {}
int xbox_QuitDialogSel(void) { return 2; }
int xbox_QuitTitleOK(void) { return 0; }
int xbox_ListMenuOpen(void) { return 0; }
int xbox_ListMenuCount(void) { return 0; }
int xbox_ListMenuSel(void) { return 0; }
int xbox_ListMenuPickable(int i) { (void)i; return 0; }
const char *xbox_ListMenuTitle(void) { return ""; }
const char *xbox_ListMenuItem(int i) { (void)i; return ""; }
int xbox_PhotoShotTake(void) { return 0; }

/* what the overlays show */
XboxMark g_xbox_marks[4];
volatile int g_xbox_nmarks;
volatile unsigned g_xbox_marks_tick;
char g_xbox_marks_title[96];
char g_xbox_legend[10][40];
char g_xbox_note[96];
char g_xbox_side_title[32], g_xbox_side_rows[5][48];
char g_xbox_timer[24];
int g_xbox_timer_big;
volatile float g_xbox_sun_vis;
volatile unsigned g_xbox_sun_vis_tick;
volatile float g_xbox_sunspot[3];
volatile unsigned g_xbox_sunspot_tick, g_xbox_sunspot_tex;

/* SDL2's MinGW build probes large stack frames with libgcc's ___chkstk_ms (zig provides only
   _chkstk): touch each 4 KB page below esp down to esp - eax, keeping every register */
__asm__(".globl ___chkstk_ms\n"
	"___chkstk_ms:\n"
	"	pushl %ecx\n"
	"	pushl %eax\n"
	"	cmpl $0x1000, %eax\n"
	"	leal 12(%esp), %ecx\n"
	"	jb 2f\n"
	"1:	subl $0x1000, %ecx\n"
	"	orl $0, (%ecx)\n"
	"	subl $0x1000, %eax\n"
	"	cmpl $0x1000, %eax\n"
	"	ja 1b\n"
	"2:	subl %eax, %ecx\n"
	"	orl $0, (%ecx)\n"
	"	popl %eax\n"
	"	popl %ecx\n"
	"	ret\n");
