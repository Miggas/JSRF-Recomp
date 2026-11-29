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

/* v315c: the game's own sun, as the renderer saw it last (JSRF: a 4-corner
 * additive 256x256 sprite at a fixed far depth): its middle in the game's
 * 640 x 480 units (squeezed in widescreen), its width, its texture */
extern volatile float g_xbox_sunspot[3];
extern volatile unsigned g_xbox_sunspot_tick, g_xbox_sunspot_tex;
/* v316: how much of our sun's disc is seen (0..1, occlusion queries a few
 * frames late), for the lens flare */
extern volatile float g_xbox_sun_vis;
extern volatile unsigned g_xbox_sun_vis_tick;

/* kernel_file.c: told of each file the title opens (host path, UTF-8) */
extern void (*g_xbox_on_open)(const char *host_path);

#endif
