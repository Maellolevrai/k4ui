/* Drawing surface for the Kindle 4 interface: 600 x 800, 8-bit grayscale.
 * Same code runs in the PC simulator and, later, on the Kindle framebuffer. */
#ifndef GFX_H
#define GFX_H

#include <stdint.h>

#define SCREEN_W 600
#define SCREEN_H 800

typedef struct Gfx Gfx;

typedef enum {
    F_REG = 0,   /* Noto Sans Regular: body text */
    F_BOLD = 1,  /* Noto Sans Bold: titles, labels */
    F_SERIF = 2, /* Noto Serif Bold: page headings */
    F_SERIF_R = 3, /* serif regular: book body text */
} FontStyle;

Gfx *gfx_create(const char *font_dir);
void gfx_destroy(Gfx *g);

uint8_t *gfx_pixels(Gfx *g);
int gfx_ascent(Gfx *g, FontStyle style, int px);
/* Global text size factor in percent (85, 100, 115...). Applies to all text calls. */
void gfx_set_text_scale(Gfx *g, int percent);
/* 0 = Noto Serif headings + Noto Sans body, 1 = Noto Sans everywhere,
 * 2 = Noto Serif everywhere, 3 = italic variant. */
void gfx_set_font_family(Gfx *g, int family);

void gfx_pixel(Gfx *g, int x, int y, uint8_t v);
void gfx_clear(Gfx *g, uint8_t v);
void gfx_fill(Gfx *g, int x, int y, int w, int h, uint8_t v);
void gfx_frame(Gfx *g, int x, int y, int w, int h, int thickness, uint8_t v);
void gfx_arc(Gfx *g, int cx, int cy, int r, float a0, float a1, int thickness, uint8_t v);
/* Copies a grayscale image (src_w x src_h) to x,y,w,h; nearest-neighbor scaling. */
void gfx_blit(Gfx *g, int x, int y, int w, int h, const uint8_t *src, int src_w, int src_h);
/* Same, blended with an alpha plane over what is already drawn (0 = screen stays, 255 = opaque). */
void gfx_blit_alpha(Gfx *g, int x, int y, int w, int h, const uint8_t *src, const uint8_t *alpha, int src_w,
                    int src_h);

/* Baseline y is the text baseline. Returns the advance width in pixels. */
int gfx_text(Gfx *g, FontStyle style, int px, int x, int baseline, uint8_t color, const char *text);
int gfx_text_w(Gfx *g, FontStyle style, int px, const char *text);
/* Draws text cut to maxw; an ellipsis is added when it does not fit. */
int gfx_text_ellipsis(Gfx *g, FontStyle style, int px, int x, int baseline, int maxw, uint8_t color, const char *text);

#endif
