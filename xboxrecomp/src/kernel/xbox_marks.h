/* xbox_marks.h -- v315b: marks drawn over the picture by the window's overlay
 * (a title's diagnostics: JSRF's sun). Places are in the game's 640 x 480
 * units of the picture's 4:3 middle (below 0 or past 640 in widescreen). */
#ifndef XBOX_MARKS_H
#define XBOX_MARKS_H

typedef struct {
    float x, y;
    int on;
    unsigned rgba;          /* 0xRRGGBBAA */
    char label[32];
} XboxMark;

extern XboxMark g_xbox_marks[4];
extern volatile int g_xbox_nmarks;
extern volatile unsigned g_xbox_marks_tick;   /* GetTickCount() when last set: shown for 300 ms */
extern char g_xbox_marks_title[96];           /* a line at the top right */

/* kernel_file.c: told of each file the title opens (host path, UTF-8) */
extern void (*g_xbox_on_open)(const char *host_path);

#endif
