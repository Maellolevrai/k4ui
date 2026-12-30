#include "gfx.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#define MAX_FACES 256
#define GLYPH_ADV_SIZE 16384 /* power of two: advance cache (face + code point) */

typedef struct {
    int style;
    int family;
    int px;
    FT_Face face;
} FaceSlot;

typedef struct {
    uint32_t cp;
    int32_t adv;
    FT_Face face;
    uint8_t used;
} GlyphAdv;

struct Gfx {
    uint8_t *px; /* SCREEN_W * SCREEN_H, row 0 at top */
    FT_Library ft;
    char dir[512];
    FaceSlot faces[MAX_FACES];
    int nfaces;
    int warned;
    int text_scale; /* percent applied to every text size (100 = normal) */
    int font_family; /* 0..3, see gfx_set_font_family */
    GlyphAdv *adv; /* text width cache, avoids reloading glyphs for each measure */
    int adv_n;
};

void gfx_set_font_family(Gfx *g, int family)
{
    if (!g)
        return;
    if (family < 0 || family > 3)
        family = 0;
    g->font_family = family;
}

void gfx_set_text_scale(Gfx *g, int percent)
{
    if (!g)
        return;
    if (percent < 50)
        percent = 50;
    if (percent > 200)
        percent = 200;
    g->text_scale = percent;
}

static int spx(Gfx *g, int px)
{
    int p = px * g->text_scale / 100;
    if (p < 1)
        p = 1;
    return p;
}

static const char *font_file(int family, FontStyle style)
{
    if (family == 1) { /* Noto Sans everywhere */
        return style == F_REG || style == F_SERIF_R ? "NotoSans-Regular.ttf" : "NotoSans-Bold.ttf";
    }
    if (family == 2) { /* Noto Serif everywhere */
        return style == F_REG || style == F_SERIF_R ? "NotoSerif-Regular.ttf" : "NotoSerif-Bold.ttf";
    }
    if (family == 3) { /* italic variant */
        switch (style) {
        case F_REG:
            return "NotoSans-Italic.ttf";
        case F_BOLD:
            return "NotoSans-BoldItalic.ttf";
        case F_SERIF_R:
            return "NotoSerif-Italic.ttf";
        default:
            return "NotoSerif-BoldItalic.ttf";
        }
    }
    switch (style) {
    case F_BOLD:
        return "NotoSans-Bold.ttf";
    case F_SERIF:
        return "NotoSerif-Bold.ttf";
    case F_SERIF_R:
        return "NotoSerif-Regular.ttf";
    default:
        return "NotoSans-Regular.ttf";
    }
}

Gfx *gfx_create(const char *font_dir)
{
    Gfx *g = calloc(1, sizeof(*g));
    if (!g)
        return NULL;
    g->px = calloc(SCREEN_W * SCREEN_H, 1);
    g->adv = calloc(GLYPH_ADV_SIZE, sizeof(GlyphAdv));
    if (!g->px || !g->adv) {
        free(g->px);
        free(g->adv);
        free(g);
        return NULL;
    }
    snprintf(g->dir, sizeof(g->dir), "%s", font_dir ? font_dir : ".");
    g->text_scale = 100;
    if (FT_Init_FreeType(&g->ft) != 0) {
        fprintf(stderr, "gfx: FreeType init failed\n");
        g->ft = NULL;
    }
    return g;
}

void gfx_destroy(Gfx *g)
{
    if (!g)
        return;
    for (int i = 0; i < g->nfaces; i++)
        FT_Done_Face(g->faces[i].face);
    if (g->ft)
        FT_Done_FreeType(g->ft);
    free(g->px);
    free(g->adv);
    free(g);
}

uint8_t *gfx_pixels(Gfx *g) { return g->px; }

static FT_Face face_for(Gfx *g, FontStyle style, int px)
{
    if (!g->ft)
        return NULL;
    for (int i = 0; i < g->nfaces; i++) {
        if (g->faces[i].style == (int)style && g->faces[i].family == g->font_family && g->faces[i].px == px)
            return g->faces[i].face;
    }
    if (g->nfaces >= MAX_FACES)
        return NULL;
    char path[640];
    snprintf(path, sizeof(path), "%s/%s", g->dir, font_file(g->font_family, style));
    FT_Face face = NULL;
    if (FT_New_Face(g->ft, path, 0, &face) != 0) {
        if (g->warned < 3) {
            fprintf(stderr, "gfx: cannot load font %s\n", path);
            g->warned++;
        }
        return NULL;
    }
    FT_Set_Pixel_Sizes(face, 0, (FT_UInt)px);
    g->faces[g->nfaces].style = (int)style;
    g->faces[g->nfaces].family = g->font_family;
    g->faces[g->nfaces].px = px;
    g->faces[g->nfaces].face = face;
    g->nfaces++;
    return face;
}

int gfx_ascent(Gfx *g, FontStyle style, int px)
{
    px = spx(g, px);
    FT_Face face = face_for(g, style, px);
    if (!face)
        return px * 3 / 4;
    return (int)(face->size->metrics.ascender >> 6);
}

void gfx_pixel(Gfx *g, int x, int y, uint8_t v)
{
    if (x < 0 || y < 0 || x >= SCREEN_W || y >= SCREEN_H)
        return;
    g->px[y * SCREEN_W + x] = v;
}

void gfx_clear(Gfx *g, uint8_t v)
{
    memset(g->px, v, (size_t)SCREEN_W * SCREEN_H);
}

void gfx_fill(Gfx *g, int x, int y, int w, int h, uint8_t v)
{
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (x + w > SCREEN_W)
        w = SCREEN_W - x;
    if (y + h > SCREEN_H)
        h = SCREEN_H - y;
    if (w <= 0 || h <= 0)
        return;
    for (int row = y; row < y + h; row++)
        memset(g->px + (size_t)row * SCREEN_W + x, v, (size_t)w);
}

void gfx_frame(Gfx *g, int x, int y, int w, int h, int thickness, uint8_t v)
{
    gfx_fill(g, x, y, w, thickness, v);
    gfx_fill(g, x, y + h - thickness, w, thickness, v);
    gfx_fill(g, x, y, thickness, h, v);
    gfx_fill(g, x + w - thickness, y, thickness, h, v);
}

void gfx_arc(Gfx *g, int cx, int cy, int r, float a0, float a1, int thickness, uint8_t v)
{
    int steps = (int)(fabsf(a1 - a0) * (float)r * 3.0f) + 8;
    for (int i = 0; i <= steps; i++) {
        float a = (a0 + (a1 - a0) * (float)i / (float)steps) * 3.14159265f / 180.0f;
        int px = cx + (int)lroundf(cosf(a) * (float)r);
        int py = cy + (int)lroundf(sinf(a) * (float)r);
        gfx_fill(g, px - thickness / 2, py - thickness / 2, thickness, thickness, v);
    }
}

void gfx_blit(Gfx *g, int x, int y, int w, int h, const uint8_t *src, int src_w, int src_h)
{
    if (!src || src_w <= 0 || src_h <= 0 || w <= 0 || h <= 0)
        return;
    for (int row = 0; row < h; row++) {
        int dy = y + row;
        if (dy < 0 || dy >= SCREEN_H)
            continue;
        const uint8_t *srow = src + (size_t)(row * src_h / h) * (size_t)src_w;
        uint8_t *drow = g->px + (size_t)dy * SCREEN_W;
        if (src_w == w && x >= 0 && x + w <= SCREEN_W) {
            memcpy(drow + x, srow, (size_t)w);
            continue;
        }
        for (int col = 0; col < w; col++) {
            int dx = x + col;
            if (dx < 0 || dx >= SCREEN_W)
                continue;
            drow[dx] = srow[col * src_w / w];
        }
    }
}

void gfx_blit_alpha(Gfx *g, int x, int y, int w, int h, const uint8_t *src, const uint8_t *alpha, int src_w,
                    int src_h)
{
    if (!src || !alpha || src_w <= 0 || src_h <= 0 || w <= 0 || h <= 0)
        return;
    for (int row = 0; row < h; row++) {
        int dy = y + row;
        if (dy < 0 || dy >= SCREEN_H)
            continue;
        int sy = row * src_h / h;
        const uint8_t *srow = src + (size_t)sy * (size_t)src_w;
        const uint8_t *arow = alpha + (size_t)sy * (size_t)src_w;
        uint8_t *drow = g->px + (size_t)dy * SCREEN_W;
        for (int col = 0; col < w; col++) {
            int dx = x + col;
            if (dx < 0 || dx >= SCREEN_W)
                continue;
            int sx = col * src_w / w;
            int a = arow[sx];
            if (a <= 0)
                continue;
            if (a >= 255) {
                drow[dx] = srow[sx];
                continue;
            }
            drow[dx] = (uint8_t)((drow[dx] * (255 - a) + srow[sx] * a + 127) / 255);
        }
    }
}

/* UTF-8 decoding (one code point, pointer advanced). */
static uint32_t next_cp(const char **p)
{
    const unsigned char *s = (const unsigned char *)*p;
    uint32_t cp;
    int n;
    if (s[0] < 0x80) {
        *p += 1;
        return s[0];
    } else if ((s[0] & 0xE0) == 0xC0) {
        cp = s[0] & 0x1F;
        n = 2;
    } else if ((s[0] & 0xF0) == 0xE0) {
        cp = s[0] & 0x0F;
        n = 3;
    } else if ((s[0] & 0xF8) == 0xF0) {
        cp = s[0] & 0x07;
        n = 4;
    } else {
        *p += 1;
        return 0xFFFD;
    }
    for (int i = 1; i < n; i++) {
        if ((s[i] & 0xC0) != 0x80) {
            *p += 1;
            return 0xFFFD;
        }
        cp = (cp << 6) | (s[i] & 0x3F);
    }
    *p += n;
    return cp;
}

static int glyph_advance_uncached(FT_Face face, uint32_t cp)
{
    FT_UInt gi = FT_Get_Char_Index(face, cp);
    if (gi == 0)
        gi = FT_Get_Char_Index(face, '?');
    if (FT_Load_Glyph(face, gi, FT_LOAD_DEFAULT) == 0)
        return (int)(face->glyph->advance.x >> 6);
    return 0;
}

static int glyph_advance(Gfx *g, FT_Face face, uint32_t cp)
{
    GlyphAdv *tab = g->adv;
    if (!tab)
        return glyph_advance_uncached(face, cp);
    uint32_t h = (cp * 2654435761u) ^ ((uint32_t)(uintptr_t)face * 40503u);
    for (int probe = 0; probe < 48; probe++) {
        GlyphAdv *e = &tab[(h + (uint32_t)probe) & (GLYPH_ADV_SIZE - 1)];
        if (!e->used) {
            int adv = glyph_advance_uncached(face, cp);
            if (g->adv_n >= GLYPH_ADV_SIZE - 256) {
                memset(tab, 0, sizeof(GlyphAdv) * GLYPH_ADV_SIZE);
                g->adv_n = 0;
            }
            e = &tab[(h + (uint32_t)probe) & (GLYPH_ADV_SIZE - 1)];
            e->cp = cp;
            e->adv = adv;
            e->face = face;
            e->used = 1;
            g->adv_n++;
            return adv;
        }
        if (e->face == face && e->cp == cp)
            return e->adv;
    }
    return glyph_advance_uncached(face, cp);
}

int gfx_text_w(Gfx *g, FontStyle style, int px, const char *text)
{
    px = spx(g, px);
    FT_Face face = face_for(g, style, px);
    if (!text)
        return 0;
    if (!face)
        return (int)strlen(text) * px * 55 / 100;
    int w = 0;
    const char *p = text;
    while (*p) {
        uint32_t cp = next_cp(&p);
        if (cp == '\n')
            continue;
        w += glyph_advance(g, face, cp);
    }
    return w;
}

int gfx_text(Gfx *g, FontStyle style, int px, int x, int baseline, uint8_t color, const char *text)
{
    int scale_px = px; /* gfx_text_w applies the text scale itself */
    px = spx(g, px);
    FT_Face face = face_for(g, style, px);
    if (!text)
        return 0;
    if (!face) {
        int w = gfx_text_w(g, style, scale_px, text);
        gfx_fill(g, x, baseline - px * 3 / 4, w, 2, color);
        return w;
    }
    int pen = x;
    const char *p = text;
    while (*p) {
        uint32_t cp = next_cp(&p);
        if (cp == '\n')
            continue;
        FT_UInt gi = FT_Get_Char_Index(face, cp);
        if (gi == 0 && cp != '?')
            gi = FT_Get_Char_Index(face, '?');
        if (FT_Load_Glyph(face, gi, FT_LOAD_DEFAULT | FT_LOAD_RENDER) != 0)
            continue;
        FT_GlyphSlot slot = face->glyph;
        const FT_Bitmap *bm = &slot->bitmap;
        int gx = pen + slot->bitmap_left;
        int gy = baseline - slot->bitmap_top;
        if (bm->pixel_mode == FT_PIXEL_MODE_GRAY) {
            for (int row = 0; row < (int)bm->rows; row++) {
                int y = gy + row;
                if (y < 0 || y >= SCREEN_H)
                    continue;
                const uint8_t *src = bm->buffer + row * (int)bm->pitch;
                for (int col = 0; col < (int)bm->width; col++) {
                    int xx = gx + col;
                    if (xx < 0 || xx >= SCREEN_W)
                        continue;
                    uint8_t a = src[col];
                    if (a == 0)
                        continue;
                    uint8_t *dst = &g->px[(size_t)y * SCREEN_W + xx];
                    if (a == 255)
                        *dst = color;
                    else
                        *dst = (uint8_t)((*dst * (255 - a) + color * a + 127) / 255);
                }
            }
        }
        pen += (int)(slot->advance.x >> 6);
    }
    return pen - x;
}

int gfx_text_ellipsis(Gfx *g, FontStyle style, int px, int x, int baseline, int maxw, uint8_t color, const char *text)
{
    if (!text)
        return 0;
    /* gfx_text_w, gfx_text and gfx_text_ellipsis all take the unscaled px:
     * they apply gfx_set_text_scale once. */
    if (gfx_text_w(g, style, px, text) <= maxw)
        return gfx_text(g, style, px, x, baseline, color, text);

    const char *ell = "\xE2\x80\xA6"; /* … */
    int ell_w = gfx_text_w(g, style, px, ell);
    if (maxw <= ell_w)
        return gfx_text(g, style, px, x, baseline, color, ell);

    /* Find the longest prefix that fits before the ellipsis. */
    size_t len = strlen(text);
    char buf[256];
    size_t cut = len > sizeof(buf) - 1 ? sizeof(buf) - 1 : len;
    memcpy(buf, text, cut);
    buf[cut] = '\0';
    while (cut > 0) {
        /* Step back to a UTF-8 boundary. */
        cut--;
        while (cut > 0 && ((unsigned char)buf[cut] & 0xC0) == 0x80)
            cut--;
        buf[cut] = '\0';
        if (gfx_text_w(g, style, px, buf) + ell_w <= maxw)
            break;
    }
    int w = gfx_text(g, style, px, x, baseline, color, buf);
    w += gfx_text(g, style, px, x + w, baseline, color, ell);
    return w;
}
