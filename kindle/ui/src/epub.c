/* Minimal EPUB / TXT / MOBI / AZW3 loader: reads the ZIP container with zlib,
 * follows the OPF spine and turns each XHTML chapter into readable UTF-8
 * paragraphs; reads MOBI/AZW3 text records and comic page images too. */
#include "epub.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <zlib.h>

#define EPUB_MAX_CHAPTERS 400
#define EPUB_MAX_ENTRIES 512
#define EPUB_MAX_EPUB 96 * 1024 * 1024

typedef struct {
    char name[256];
    unsigned int csize, usize, off;
    int method;
} ZipEnt;

static unsigned z16(const unsigned char *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8);
}

static unsigned z32(const unsigned char *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

static unsigned char *read_file(const char *path, size_t *len)
{
    *len = 0;
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    long sz = ftell(f);
    if (sz <= 0 || sz > EPUB_MAX_EPUB) {
        fclose(f);
        return NULL;
    }
    rewind(f);
    unsigned char *buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    size_t got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    if (got == 0) {
        free(buf);
        return NULL;
    }
    buf[got] = 0;
    *len = got;
    return buf;
}

/* Fills ents with the central directory entries of a ZIP archive. */
static int zip_dir(const unsigned char *d, size_t len, ZipEnt **out, int *count)
{
    *out = NULL;
    *count = 0;
    if (len < 22)
        return 0;
    size_t min = len > 65557 ? len - 65557 : 0;
    long eocd = -1;
    for (size_t i = len - 22;; i--) {
        if (z32(d + i) == 0x06054b50u) {
            eocd = (long)i;
            break;
        }
        if (i == min)
            break;
    }
    if (eocd < 0)
        return 0;
    int total = (int)z16(d + eocd + 10);
    unsigned cd_off = z32(d + eocd + 16);
    if (total <= 0 || total > EPUB_MAX_ENTRIES)
        total = EPUB_MAX_ENTRIES;
    ZipEnt *ents = calloc((size_t)total, sizeof(*ents));
    if (!ents)
        return 0;
    int n = 0;
    size_t p = cd_off;
    while (n < total && p + 46 <= len) {
        if (z32(d + p) != 0x02014b50u)
            break;
        ZipEnt *e = &ents[n];
        e->method = (int)z16(d + p + 10);
        e->csize = z32(d + p + 20);
        e->usize = z32(d + p + 24);
        int nl = (int)z16(d + p + 28);
        int xl = (int)z16(d + p + 30);
        int cl = (int)z16(d + p + 32);
        e->off = z32(d + p + 42);
        if (p + 46 + (size_t)nl > len)
            break;
        int copy = nl < 255 ? nl : 255;
        memcpy(e->name, d + p + 46, (size_t)copy);
        e->name[copy] = 0;
        p += 46 + (size_t)nl + (size_t)xl + (size_t)cl;
        n++;
    }
    *out = ents;
    *count = n;
    return n > 0;
}

/* Extracts one ZIP entry (stored or raw deflate); returns a NUL-terminated buffer. */
static unsigned char *zip_get(const unsigned char *d, size_t len, const ZipEnt *e, size_t *outlen)
{
    *outlen = 0;
    if ((size_t)e->off + 30 > len || z32(d + e->off) != 0x04034b50u)
        return NULL;
    size_t nl = z16(d + e->off + 26);
    size_t xl = z16(d + e->off + 28);
    size_t start = (size_t)e->off + 30 + nl + xl;
    if (start + e->csize > len || e->csize == 0 || e->csize > EPUB_MAX_EPUB)
        return NULL;
    if (e->method == 0) {
        unsigned char *b = malloc((size_t)e->csize + 1);
        if (!b)
            return NULL;
        memcpy(b, d + start, e->csize);
        b[e->csize] = 0;
        *outlen = e->csize;
        return b;
    }
    if (e->method != 8)
        return NULL;
    size_t cap = e->usize ? e->usize : (size_t)e->csize * 3 + 64;
    if (cap > 16 * 1024 * 1024)
        cap = 16 * 1024 * 1024;
    unsigned char *b = malloc(cap + 1);
    if (!b)
        return NULL;
    z_stream z;
    memset(&z, 0, sizeof(z));
    if (inflateInit2(&z, -MAX_WBITS) != Z_OK) {
        free(b);
        return NULL;
    }
    z.next_in = (Bytef *)(d + start);
    z.avail_in = e->csize;
    z.next_out = b;
    z.avail_out = (uInt)cap;
    int r = inflate(&z, Z_FINISH);
    size_t got = z.total_out;
    inflateEnd(&z);
    if ((r != Z_STREAM_END && r != Z_OK && r != Z_BUF_ERROR) || got == 0) {
        free(b);
        return NULL;
    }
    b[got] = 0;
    *outlen = got;
    return b;
}

static const ZipEnt *zip_find(const ZipEnt *ents, int n, const char *name)
{
    for (int i = 0; i < n; i++)
        if (!strcasecmp(ents[i].name, name))
            return &ents[i];
    return NULL;
}

/* ---- HTML entity decoding and XHTML to text ---- */

static void put_utf8(char *out, size_t cap, size_t *o, unsigned cp)
{
    if (cp < 0x80) {
        if (*o + 1 < cap)
            out[(*o)++] = (char)cp;
    } else if (cp < 0x800) {
        if (*o + 2 < cap) {
            out[(*o)++] = (char)(0xC0 | (cp >> 6));
            out[(*o)++] = (char)(0x80 | (cp & 0x3F));
        }
    } else if (cp < 0x10000) {
        if (*o + 3 < cap) {
            out[(*o)++] = (char)(0xE0 | (cp >> 12));
            out[(*o)++] = (char)(0x80 | ((cp >> 6) & 0x3F));
            out[(*o)++] = (char)(0x80 | (cp & 0x3F));
        }
    } else if (*o + 4 < cap) {
        out[(*o)++] = (char)(0xF0 | (cp >> 18));
        out[(*o)++] = (char)(0x80 | ((cp >> 12) & 0x3F));
        out[(*o)++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[(*o)++] = (char)(0x80 | (cp & 0x3F));
    }
}

/* Decodes &name; or &#123; at p; returns bytes consumed, 0 when not an entity. */
static int decode_entity(const char *p, char *out, size_t cap, size_t *o)
{
    if (p[0] != '&')
        return 0;
    if (p[1] == '#') {
        unsigned cp = 0;
        int hex = (p[2] == 'x' || p[2] == 'X');
        const char *q = p + (hex ? 3 : 2);
        int digits = 0;
        while (*q && *q != ';' && digits < 8) {
            int dv;
            if (*q >= '0' && *q <= '9')
                dv = *q - '0';
            else if (hex && *q >= 'a' && *q <= 'f')
                dv = *q - 'a' + 10;
            else if (hex && *q >= 'A' && *q <= 'F')
                dv = *q - 'A' + 10;
            else
                break;
            cp = cp * (hex ? 16 : 10) + (unsigned)dv;
            q++;
            digits++;
        }
        if (digits > 0 && *q == ';' && cp > 0 && cp <= 0x10FFFF) {
            put_utf8(out, cap, o, cp);
            return (int)(q - p + 1);
        }
        return 0;
    }
    static const char *const NAMED[][2] = {
        {"amp", "&"}, {"lt", "<"}, {"gt", ">"}, {"quot", "\""}, {"apos", "'"}, {"nbsp", " "},
        {"eacute", "\xC3\xA9"}, {"egrave", "\xC3\xA8"}, {"ecirc", "\xC3\xAA"}, {"agrave", "\xC3\xA0"},
        {"acirc", "\xC3\xA2"}, {"ccedil", "\xC3\xA7"}, {"ugrave", "\xC3\xB9"}, {"ucirc", "\xC3\xBB"},
        {"icirc", "\xC3\xAE"}, {"ocirc", "\xC3\xB4"}, {"uuml", "\xC3\xBC"}, {"ouml", "\xC3\xB6"},
        {"auml", "\xC3\xA4"}, {"euml", "\xC3\xAB"}, {"iuml", "\xC3\xAF"}, {"ntilde", "\xC3\xB1"},
        {"rsquo", "\xE2\x80\x99"}, {"lsquo", "\xE2\x80\x98"}, {"ldquo", "\xE2\x80\x9C"},
        {"rdquo", "\xE2\x80\x9D"}, {"mdash", "\xE2\x80\x94"}, {"ndash", "\xE2\x80\x93"},
        {"hellip", "\xE2\x80\xA6"}, {"oeelig", "\xC5\x93"}, {"OElig", "\xC5\x92"}, {"szlig", "\xC3\x9F"},
        {"laquo", "\xC2\xAB"}, {"raquo", "\xC2\xBB"}, {"deg", "\xC2\xB0"}, {"middot", "\xC2\xB7"},
        {"copy", "\xC2\xA9"}, {"reg", "\xC2\xAE"}, {"trade", "\xE2\x84\xA2"}, {"euro", "\xE2\x82\xAC"},
    };
    char en[16];
    int el = 0;
    const char *q = p + 1;
    while (*q && *q != ';' && el < 15 && isalnum((unsigned char)*q))
        en[el++] = *q++;
    if (el == 0 || *q != ';')
        return 0;
    en[el] = 0;
    for (size_t i = 0; i < sizeof(NAMED) / sizeof(NAMED[0]); i++) {
        if (!strcmp(en, NAMED[i][0])) {
            const char *v = NAMED[i][1];
            while (*v) {
                if (*o + 1 < cap)
                    out[(*o)++] = *v;
                v++;
            }
            return (int)(q - p + 1);
        }
    }
    return 0;
}

static int tag_name_is(const char *t, const char *name)
{
    size_t l = strlen(name);
    if (strncasecmp(t, name, l) != 0)
        return 0;
    return t[l] == 0 || t[l] == '>' || t[l] == '/' || isspace((unsigned char)t[l]);
}

/* Finds the byte after the matching </name...> tag, or len when missing. */
static size_t skip_element(const char *html, size_t len, size_t from, const char *name)
{
    char close[24];
    snprintf(close, sizeof(close), "</%s", name);
    size_t cl = strlen(close);
    for (size_t i = from; i + cl <= len; i++) {
        if (html[i] == '<' && strncasecmp(html + i, close, cl) == 0) {
            size_t j = i + cl;
            while (j < len && html[j] != '>')
                j++;
            return j < len ? j + 1 : len;
        }
    }
    return len;
}

/* Appends one character, flushing pending paragraph / line breaks and spaces first. */
static void put_text_char(char *out, size_t cap, size_t *o, int *pnl, int *psp, int *skip_ws, char c)
{
    if (*pnl == 2) {
        while (*o > 0 && (out[*o - 1] == ' ' || out[*o - 1] == '\n'))
            (*o)--;
        if (*o > 0) {
            size_t nl = 0;
            for (size_t k = *o; k > 0 && out[k - 1] == '\n'; k--)
                nl++;
            while (nl < 2 && *o + 1 < cap) {
                out[(*o)++] = '\n';
                nl++;
            }
        }
        *pnl = 0;
        *psp = 0;
        *skip_ws = 1;
    } else if (*pnl == 1) {
        while (*o > 0 && out[*o - 1] == ' ')
            (*o)--;
        if (*o > 0 && out[*o - 1] != '\n' && *o + 1 < cap)
            out[(*o)++] = '\n';
        *pnl = 0;
        *psp = 0;
        *skip_ws = 1;
    }
    if (*psp && !*skip_ws && *o > 0 && out[*o - 1] != ' ' && out[*o - 1] != '\n' && *o + 1 < cap)
        out[(*o)++] = ' ';
    *psp = 0;
    if (*o + 2 < cap) {
        out[(*o)++] = c;
        *skip_ws = 0;
    }
}

/* Converts XHTML/HTML into plain UTF-8 text with blank lines between paragraphs. */
static char *html_to_text(const char *html, size_t len)
{
    size_t cap = len * 2 + 256;
    char *out = malloc(cap);
    if (!out)
        return NULL;
    size_t o = 0;
    int pnl = 0; /* pending break: 0 none, 1 line, 2 paragraph */
    int psp = 0; /* pending space */
    int skip_ws = 1;
    size_t i = 0;
    while (i < len) {
        char c = html[i];
        if (c == '<') {
            if (i + 3 < len && !strncmp(html + i, "<!--", 4)) {
                const char *e = strstr(html + i + 4, "-->");
                i = e ? (size_t)(e - html) + 3 : len;
                continue;
            }
            if (i + 1 < len && (html[i + 1] == '!' || html[i + 1] == '?')) {
                while (i < len && html[i] != '>')
                    i++;
                i++;
                continue;
            }
            int closing = html[i + 1] == '/';
            size_t t0 = i + (closing ? 2 : 1);
            size_t te = t0;
            while (te < len && (isalnum((unsigned char)html[te]) || html[te] == ':'))
                te++;
            const char *tn = html + t0;
            size_t gt = te;
            while (gt < len && html[gt] != '>')
                gt++;
            if (gt >= len)
                break;
            int selfclose = gt > te && html[gt - 1] == '/';
            if (!closing && (tag_name_is(tn, "head") || tag_name_is(tn, "script") || tag_name_is(tn, "style") ||
                             tag_name_is(tn, "svg") || tag_name_is(tn, "title"))) {
                char name[16];
                size_t nl = 0;
                while (nl < sizeof(name) - 1 && isalnum((unsigned char)tn[nl]))
                    name[nl++] = (char)tolower((unsigned char)tn[nl]);
                name[nl] = 0;
                i = skip_element(html, len, gt + 1, name);
                continue;
            }
            if (closing || tag_name_is(tn, "br") || tag_name_is(tn, "hr") || tag_name_is(tn, "p") ||
                tag_name_is(tn, "div") || tag_name_is(tn, "li") || tag_name_is(tn, "tr") ||
                tag_name_is(tn, "h1") || tag_name_is(tn, "h2") || tag_name_is(tn, "h3") ||
                tag_name_is(tn, "h4") || tag_name_is(tn, "h5") || tag_name_is(tn, "h6") ||
                tag_name_is(tn, "blockquote") || tag_name_is(tn, "pre") || tag_name_is(tn, "section") ||
                tag_name_is(tn, "article") || tag_name_is(tn, "header") || tag_name_is(tn, "footer") ||
                tag_name_is(tn, "table") || tag_name_is(tn, "ul") || tag_name_is(tn, "ol")) {
                int lvl = 2;
                if (tag_name_is(tn, "br"))
                    lvl = 1;
                if (lvl > pnl)
                    pnl = lvl;
                psp = 0;
            } else if (tag_name_is(tn, "td") || tag_name_is(tn, "th")) {
                psp = 1;
            }
            (void)selfclose;
            i = gt + 1;
            continue;
        }
        if (c == '&') {
            char eb[8];
            size_t eo = 0;
            int used = decode_entity(html + i, eb, sizeof(eb), &eo);
            if (used > 0) {
                if (eo == 1 && eb[0] == ' ') {
                    if (o > 0)
                        psp = 1;
                } else {
                    for (size_t k = 0; k < eo; k++)
                        put_text_char(out, cap, &o, &pnl, &psp, &skip_ws, eb[k]);
                }
                i += (size_t)used;
                continue;
            }
        }
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v') {
            if (o > 0)
                psp = 1;
            i++;
            continue;
        }
        put_text_char(out, cap, &o, &pnl, &psp, &skip_ws, c);
        i++;
    }
    while (o > 0 && (out[o - 1] == ' ' || out[o - 1] == '\n' || out[o - 1] == '\r'))
        o--;
    out[o] = 0;
    return out;
}

/* ---- chapter accumulation ---- */

/* Adds a chapter text; returns 1 when appended as a new chapter, 2 when merged
 * into the last chapter (chapter cap reached) and 0 on failure. */
static int add_chapter_full(char ***arr, int *n, int *cap, char ***titles, int *nt, int *tcap, char *text,
                            const char *title)
{
    if (!text || !text[0]) {
        free(text);
        return 0;
    }
    if (*n >= EPUB_MAX_CHAPTERS) {
        /* Too many small chapters: append to the last one to keep the whole book. */
        size_t a = strlen((*arr)[*n - 1]), b = strlen(text);
        char *joined = realloc((*arr)[*n - 1], a + b + 3);
        if (!joined) {
            free(text);
            return 0;
        }
        joined[a] = '\n';
        joined[a + 1] = '\n';
        memcpy(joined + a + 2, text, b + 1);
        (*arr)[*n - 1] = joined;
        free(text);
        return 2;
    }
    if (*n >= *cap) {
        int ncap = *cap ? *cap * 2 : 8;
        char **na = realloc(*arr, (size_t)ncap * sizeof(char *));
        if (!na) {
            free(text);
            return 0;
        }
        *arr = na;
        *cap = ncap;
    }
    (*arr)[*n] = text;
    if (titles) {
        if (*nt >= *tcap) {
            int ncap = *tcap ? *tcap * 2 : 8;
            char **na = realloc(*titles, (size_t)ncap * sizeof(char *));
            if (!na) {
                free(text);
                return 0;
            }
            *titles = na;
            *tcap = ncap;
        }
        const char *src = title ? title : "";
        size_t tl = strlen(src);
        char *copy = malloc(tl + 1);
        if (copy)
            memcpy(copy, src, tl + 1);
        (*titles)[*nt] = copy;
        (*nt)++;
    }
    (*n)++;
    return 1;
}

static int add_chapter(char ***arr, int *n, int *cap, char *text)
{
    return add_chapter_full(arr, n, cap, NULL, NULL, NULL, text, NULL) == 1;
}

static const char *find_tag(const char *s, const char *end, const char *name, size_t *len);

/* First heading (<h1>..<h3>) of an XHTML document as plain text, or "". */
static void html_heading(const char *html, size_t len, char *out, size_t n)
{
    out[0] = 0;
    static const char *const TAGS[3] = {"h1", "h2", "h3"};
    for (int hi = 0; hi < 3 && !out[0]; hi++) {
        const char *end = html + len;
        size_t tl = 0;
        const char *t = find_tag(html, end, TAGS[hi], &tl);
        while (t && !out[0]) {
            const char *body = t + tl;
            char close[8];
            snprintf(close, sizeof(close), "</%s", TAGS[hi]);
            const char *ce = NULL;
            for (const char *q = body; q < end; q++) {
                if (*q == '<' && strncasecmp(q, close, strlen(close)) == 0) {
                    ce = q;
                    break;
                }
            }
            if (!ce)
                break;
            char *txt = html_to_text(body, (size_t)(ce - body));
            if (txt) {
                char *s = txt;
                while (*s == ' ' || *s == '\n' || *s == '\r' || *s == '\t')
                    s++;
                size_t l = strlen(s);
                while (l > 0 && (s[l - 1] == '\n' || s[l - 1] == ' ' || s[l - 1] == '\r' || s[l - 1] == '\t'))
                    s[--l] = 0;
                for (size_t i = 0; i < l; i++)
                    if (s[i] == '\n' || s[i] == '\r') {
                        s[i] = 0;
                        break;
                    }
                if (s[0]) {
                    if (l >= n)
                        l = n - 1;
                    memcpy(out, s, l);
                    out[l] = 0;
                    /* Drop trailing decoration marks and trim. */
                    while (l > 0 && (out[l - 1] == ' ' || (unsigned char)out[l - 1] >= 0xCC))
                        out[--l] = 0;
                }
                free(txt);
            }
            t = find_tag(body, end, TAGS[hi], &tl);
        }
    }
}

/* Resolves href relative to the directory of base (OPF path). */
static void resolve_href(const char *base, const char *href, char *out, size_t n)
{
    char dir[256] = "";
    const char *slash = strrchr(base, '/');
    if (slash) {
        size_t dl = (size_t)(slash - base);
        if (dl >= sizeof(dir))
            dl = sizeof(dir) - 1;
        memcpy(dir, base, dl);
        dir[dl] = 0;
    }
    char joined[512];
    if (href[0] == '/')
        snprintf(joined, sizeof(joined), "%s", href + 1);
    else if (dir[0])
        snprintf(joined, sizeof(joined), "%s/%s", dir, href);
    else
        snprintf(joined, sizeof(joined), "%s", href);
    /* Normalize . and .. path segments; also decode %20. */
    char dec[512];
    size_t d = 0;
    for (const char *p = joined; *p && d + 1 < sizeof(dec); p++) {
        if (*p == '%' && isxdigit((unsigned char)p[1]) && isxdigit((unsigned char)p[2])) {
            char hx[3] = {p[1], p[2], 0};
            dec[d++] = (char)strtol(hx, NULL, 16);
            p += 2;
        } else {
            dec[d++] = *p;
        }
    }
    dec[d] = 0;
    char *parts[64];
    int np = 0;
    char *save = NULL;
    for (char *tok = strtok_r(dec, "/", &save); tok && np < 64; tok = strtok_r(NULL, "/", &save)) {
        if (!strcmp(tok, "."))
            continue;
        if (!strcmp(tok, "..")) {
            if (np > 0)
                np--;
            continue;
        }
        parts[np++] = tok;
    }
    size_t o = 0;
    out[0] = 0;
    for (int i = 0; i < np; i++) {
        size_t l = strlen(parts[i]);
        if (o + l + 2 >= n)
            break;
        if (i > 0)
            out[o++] = '/';
        memcpy(out + o, parts[i], l);
        o += l;
        out[o] = 0;
    }
}

/* Finds the value of attribute name in an XML/HTML tag slice; returns 1 when found. */
static int xml_attr(const char *tag, size_t taglen, const char *name, char *out, size_t n)
{
    size_t nl = strlen(name);
    size_t i = 0;
    while (i + nl < taglen) {
        if ((i == 0 || isspace((unsigned char)tag[i - 1]) || tag[i - 1] == '<') &&
            strncasecmp(tag + i, name, nl) == 0 &&
            (tag[i + nl] == '=' || isspace((unsigned char)tag[i + nl]))) {
            size_t q = i + nl;
            while (q < taglen && isspace((unsigned char)tag[q]))
                q++;
            if (q >= taglen || tag[q] != '=')
                goto next;
            q++;
            while (q < taglen && isspace((unsigned char)tag[q]))
                q++;
            char quote = 0;
            if (q < taglen && (tag[q] == '"' || tag[q] == '\''))
                quote = tag[q++];
            size_t s = q;
            if (quote) {
                while (q < taglen && tag[q] != quote)
                    q++;
            } else {
                while (q < taglen && !isspace((unsigned char)tag[q]) && tag[q] != '>')
                    q++;
            }
            size_t l = q - s;
            if (l >= n)
                l = n - 1;
            size_t o = 0;
            for (size_t k = 0; k < l; k++) {
                char ch = tag[s + k];
                if (ch == '&') {
                    int used = decode_entity(tag + s + k, out, n, &o);
                    if (used > 0) {
                        k += (size_t)used - 1;
                        continue;
                    }
                }
                if (o + 1 < n)
                    out[o++] = ch;
            }
            out[o] = 0;
            return 1;
        }
    next:
        i++;
    }
    return 0;
}

/* Finds <tag ...> occurrences inside [s, end); returns tag start or NULL. */
static const char *find_tag(const char *s, const char *end, const char *name, size_t *len)
{
    size_t nl = strlen(name);
    for (const char *p = s; p && p < end && *p; p = strchr(p + 1, '<')) {
        if (strncasecmp(p + 1, name, nl) == 0 &&
            (p[1 + nl] == '>' || p[1 + nl] == '/' || isspace((unsigned char)p[1 + nl]))) {
            const char *gt = strchr(p, '>');
            if (!gt || gt >= end)
                return NULL;
            *len = (size_t)(gt - p + 1);
            return p;
        }
    }
    return NULL;
}

typedef struct {
    char id[40];
    char href[256];
} ManifestItem;

static void load_epub_chapters(const unsigned char *d, size_t len, char ***arr, int *n, int *cap, char ***titles,
                               int *nt, int *tcap)
{
    ZipEnt *ents = NULL;
    int ne = 0;
    if (!zip_dir(d, len, &ents, &ne))
        return;
    size_t xlen = 0;
    char opf[256] = "";
    const ZipEnt *ce = zip_find(ents, ne, "META-INF/container.xml");
    if (ce) {
        unsigned char *cx = zip_get(d, len, ce, &xlen);
        if (cx) {
            const char *p = strstr((char *)cx, "full-path=");
            if (p) {
                p += 10;
                char q = *p;
                if (q == '"' || q == '\'') {
                    const char *e = strchr(p + 1, q);
                    if (e) {
                        size_t l = (size_t)(e - (p + 1));
                        if (l >= sizeof(opf))
                            l = sizeof(opf) - 1;
                        memcpy(opf, p + 1, l);
                        opf[l] = 0;
                    }
                }
            }
            free(cx);
        }
    }
    if (!opf[0])
        snprintf(opf, sizeof(opf), "OEBPS/content.opf");
    const ZipEnt *oe = zip_find(ents, ne, opf);
    if (!oe) {
        /* Try the first .opf file in the archive. */
        for (int i = 0; i < ne; i++) {
            size_t l = strlen(ents[i].name);
            if (l > 4 && !strcasecmp(ents[i].name + l - 4, ".opf")) {
                oe = &ents[i];
                snprintf(opf, sizeof(opf), "%s", ents[i].name);
                break;
            }
        }
    }
    if (!oe) {
        free(ents);
        return;
    }
    size_t olen = 0;
    unsigned char *ox = zip_get(d, len, oe, &olen);
    if (!ox) {
        free(ents);
        return;
    }
    const char *oxs = (const char *)ox;
    const char *oxe = oxs + olen;
    ManifestItem manifest[192];
    int nm = 0;
    char spine_ids[192][40];
    int ns = 0;
    /* Manifest items. */
    {
        const char *p = oxs;
        while (nm < 192) {
            size_t tl = 0;
            const char *t = find_tag(p, oxe, "item", &tl);
            if (!t)
                break;
            char id[40], href[256], media[64];
            if (xml_attr(t, tl, "id", id, sizeof(id)) && xml_attr(t, tl, "href", href, sizeof(href))) {
                media[0] = 0;
                xml_attr(t, tl, "media-type", media, sizeof(media));
                if (media[0] && !strstr(media, "html"))
                    ; /* unknown media type still accepted for spine use */
                snprintf(manifest[nm].id, sizeof(manifest[nm].id), "%s", id);
                snprintf(manifest[nm].href, sizeof(manifest[nm].href), "%s", href);
                nm++;
            }
            p = t + tl;
        }
    }
    /* Spine itemrefs. */
    {
        const char *sp = strstr(oxs, "<spine");
        if (sp) {
            const char *spe = strstr(sp, "</spine>");
            if (!spe)
                spe = oxe;
            const char *p = sp;
            while (ns < 192) {
                size_t tl = 0;
                const char *t = find_tag(p, spe, "itemref", &tl);
                if (!t)
                    break;
                char idref[40];
                if (xml_attr(t, tl, "idref", idref, sizeof(idref)))
                    snprintf(spine_ids[ns++], sizeof(spine_ids[0]), "%s", idref);
                p = t + tl;
            }
        }
    }
    if (ns == 0) {
        for (int i = 0; i < ne && ns < 192; i++) {
            size_t l = strlen(ents[i].name);
            if (l > 6 && (!strcasecmp(ents[i].name + l - 6, ".xhtml") || !strcasecmp(ents[i].name + l - 5, ".html") ||
                          !strcasecmp(ents[i].name + l - 4, ".htm"))) {
                const ZipEnt *xe = &ents[i];
                size_t xl = 0;
                unsigned char *xh = zip_get(d, len, xe, &xl);
                if (xh) {
                    char *txt = html_to_text((char *)xh, xl);
                    char hd[100];
                    html_heading((char *)xh, xl, hd, sizeof(hd));
                    free(xh);
                    add_chapter_full(arr, n, cap, titles, nt, tcap, txt, hd);
                }
            }
        }
    } else {
        for (int si = 0; si < ns; si++) {
            ManifestItem *mi = NULL;
            for (int m = 0; m < nm; m++)
                if (!strcmp(manifest[m].id, spine_ids[si])) {
                    mi = &manifest[m];
                    break;
                }
            if (!mi)
                continue;
            char path[320];
            resolve_href(opf, mi->href, path, sizeof(path));
            const ZipEnt *xe = zip_find(ents, ne, path);
            if (!xe) {
                /* Some EPUBs URL-encode or case-differ the href. */
                for (int i = 0; i < ne; i++)
                    if (!strcasecmp(ents[i].name, path)) {
                        xe = &ents[i];
                        break;
                    }
            }
            if (!xe)
                continue;
            size_t xl = 0;
            unsigned char *xh = zip_get(d, len, xe, &xl);
            if (!xh)
                continue;
            char *txt = html_to_text((char *)xh, xl);
            char hd[100];
            html_heading((char *)xh, xl, hd, sizeof(hd));
            free(xh);
            add_chapter_full(arr, n, cap, titles, nt, tcap, txt, hd);
        }
    }
    free(ox);
    free(ents);
}

static int load_txt_chapters(const unsigned char *d, size_t len, char ***arr, int *n, int *cap, char ***titles,
                             int *nt, int *tcap)
{
    size_t start = 0;
    if (len >= 3 && d[0] == 0xEF && d[1] == 0xBB && d[2] == 0xBF)
        start = 3;
    /* Split on form feeds first; then long chunks at a nearby newline. */
    size_t s = start;
    for (size_t i = start; i <= len; i++) {
        if (i == len || d[i] == '\f') {
            size_t a = s, b = i;
            while (a < b && (d[a] == ' ' || d[a] == '\t' || d[a] == '\r' || d[a] == '\n'))
                a++;
            while (b > a && (d[b - 1] == ' ' || d[b - 1] == '\t' || d[b - 1] == '\r' || d[b - 1] == '\n'))
                b--;
            const size_t chunk = 14000;
            while (b - a > chunk * 2) {
                size_t cut = a + chunk;
                while (cut < b && d[cut] != '\n')
                    cut++;
                if (cut >= b)
                    break;
                char *txt = malloc(cut - a + 1);
                if (!txt)
                    return -1;
                memcpy(txt, d + a, cut - a);
                txt[cut - a] = 0;
                /* Title: first short line of the chunk. */
                add_chapter_full(arr, n, cap, titles, nt, tcap, txt, "");
                a = cut + 1;
                while (a < b && (d[a] == '\r' || d[a] == '\n'))
                    a++;
            }
            if (b > a) {
                char *txt = malloc(b - a + 1);
                if (!txt)
                    return -1;
                memcpy(txt, d + a, b - a);
                txt[b - a] = 0;
                add_chapter_full(arr, n, cap, titles, nt, tcap, txt, "");
            }
            s = i + 1;
        }
    }
    return 0;
}

/* ---- MOBI / AZW / AZW3 (PalmDOC, HUFF/CDIC text, comic pages) ---- */

static unsigned be16(const unsigned char *p)
{
    return ((unsigned)p[0] << 8) | (unsigned)p[1];
}

static unsigned be32(const unsigned char *p)
{
    return ((unsigned)p[0] << 24) | ((unsigned)p[1] << 16) | ((unsigned)p[2] << 8) | (unsigned)p[3];
}

static unsigned char *buf_grow(unsigned char *buf, size_t *cap, size_t need)
{
    if (need <= *cap)
        return buf;
    size_t nc = *cap ? *cap : 4096;
    while (nc < need)
        nc *= 2;
    unsigned char *nb = realloc(buf, nc);
    if (!nb)
        return NULL;
    *cap = nc;
    return nb;
}

static int append_bytes(unsigned char **buf, size_t *len, size_t *cap, const void *src, size_t n)
{
    if (n == 0)
        return 1;
    unsigned char *nb = buf_grow(*buf, cap, *len + n + 1);
    if (!nb)
        return 0;
    *buf = nb;
    memcpy(*buf + *len, src, n);
    *len += n;
    (*buf)[*len] = 0;
    return 1;
}

/* PalmDOC LZ77 decompression (compression 2). */
static int palmdoc_unpack(const unsigned char *src, size_t slen, unsigned char **out, size_t *outlen)
{
    size_t cap = slen * 2 + 64, n = 0, i = 0;
    unsigned char *o = malloc(cap);
    if (!o)
        return 0;
    while (i < slen) {
        unsigned c = src[i++];
        if (c == 0) {
            o = buf_grow(o, &cap, n + 1);
            if (!o)
                return 0;
            o[n++] = 0;
        } else if (c <= 8) {
            if (i + c > slen)
                c = (unsigned)(slen - i);
            o = buf_grow(o, &cap, n + c + 1);
            if (!o)
                return 0;
            memcpy(o + n, src + i, c);
            n += c;
            i += c;
        } else if (c <= 0x7f) {
            o = buf_grow(o, &cap, n + 1);
            if (!o)
                return 0;
            o[n++] = (unsigned char)c;
        } else if (c <= 0xbf) {
            if (i >= slen)
                break;
            unsigned pair = (c << 8) | src[i++];
            size_t dist = (pair >> 3) & 0x7ff;
            size_t cnt = (pair & 7) + 3;
            if (dist == 0 || dist > n) {
                free(o);
                return 0;
            }
            o = buf_grow(o, &cap, n + cnt + 1);
            if (!o)
                return 0;
            for (size_t k = 0; k < cnt; k++) {
                o[n] = o[n - dist];
                n++;
            }
        } else {
            o = buf_grow(o, &cap, n + 2);
            if (!o)
                return 0;
            o[n++] = ' ';
            o[n++] = (unsigned char)(c ^ 0x80);
        }
    }
    o[n] = 0;
    *out = o;
    *outlen = n;
    return 1;
}

/* HUFF/CDIC decompression (compression 17480). Layout per calibre huffcdic.py. */
typedef struct {
    unsigned codelen, term;
    uint32_t maxcode;
} HEnt;

typedef struct {
    unsigned char *ptr;
    size_t len;
    int decoded, owned;
} HDict;

typedef struct {
    HEnt d1[256];
    uint32_t mincode[33], maxcode[33];
    HDict *dict;
    int ndict, capdict;
} Huff;

static int huff_load(Huff *h, const unsigned char *huff, size_t hlen)
{
    memset(h, 0, sizeof(*h));
    if (hlen < 16 || memcmp(huff, "HUFF", 4) != 0)
        return 0;
    unsigned off1 = be32(huff + 8), off2 = be32(huff + 12);
    if ((size_t)off1 + 256 * 4 > hlen || (size_t)off2 + 64 * 4 > hlen)
        return 0;
    for (int i = 0; i < 256; i++) {
        uint32_t v = be32(huff + off1 + (size_t)i * 4);
        unsigned codelen = v & 0x1f, term = (v & 0x80) != 0;
        if (codelen == 0 || codelen > 32)
            return 0;
        uint64_t mx = (uint64_t)(v >> 8) + 1;
        h->d1[i].codelen = codelen;
        h->d1[i].term = term;
        h->d1[i].maxcode = (uint32_t)((mx << (32 - codelen)) - 1);
    }
    for (int l = 1; l <= 32; l++) {
        uint32_t mn = be32(huff + off2 + (size_t)(l - 1) * 8);
        uint32_t mx = be32(huff + off2 + (size_t)(l - 1) * 8 + 4);
        h->mincode[l] = (uint32_t)((uint64_t)mn << (32 - l));
        h->maxcode[l] = (uint32_t)(((uint64_t)mx + 1) << (32 - l)) - 1;
    }
    return 1;
}

static int huff_add_cdic(Huff *h, const unsigned char *cdic, size_t clen)
{
    if (clen < 16 || memcmp(cdic, "CDIC", 4) != 0)
        return 0;
    uint32_t phrases = be32(cdic + 8), bits = be32(cdic + 12);
    if (bits == 0 || bits > 16 || phrases < (uint32_t)h->ndict)
        return 0;
    uint32_t avail = (1u << bits);
    uint32_t rem = phrases - (uint32_t)h->ndict;
    uint32_t n = rem < avail ? rem : avail;
    if (16 + (size_t)n * 2 > clen)
        return 0;
    if (h->ndict + (int)n > h->capdict) {
        int nc = h->capdict ? h->capdict : 256;
        while (nc < h->ndict + (int)n)
            nc *= 2;
        HDict *nd = realloc(h->dict, (size_t)nc * sizeof(HDict));
        if (!nd)
            return 0;
        h->dict = nd;
        h->capdict = nc;
    }
    for (uint32_t i = 0; i < n; i++) {
        unsigned off = be16(cdic + 16 + (size_t)i * 2);
        if (16 + (size_t)off + 2 > clen)
            return 0;
        unsigned blen = be16(cdic + 16 + off);
        size_t slen = blen & 0x7fff;
        if (18 + (size_t)off + slen > clen)
            return 0;
        HDict *e = &h->dict[h->ndict++];
        e->ptr = (unsigned char *)(cdic + 18 + off);
        e->len = slen;
        e->decoded = (blen & 0x8000) != 0;
        e->owned = 0;
    }
    return 1;
}

static void huff_free(Huff *h)
{
    for (int i = 0; i < h->ndict; i++)
        if (h->dict[i].owned)
            free(h->dict[i].ptr);
    free(h->dict);
    h->dict = NULL;
    h->ndict = h->capdict = 0;
}

static uint64_t be64_pad(const unsigned char *d, size_t len, size_t pos)
{
    uint64_t v = 0;
    for (int k = 0; k < 8; k++)
        v = (v << 8) | (pos + (size_t)k < len ? d[pos + (size_t)k] : 0);
    return v;
}

static int huff_unpack_rec(Huff *h, const unsigned char *data, size_t dlen, unsigned char **out, size_t *outlen,
                           int depth)
{
    if (depth > 20)
        return 0;
    unsigned char *buf = NULL;
    size_t len = 0, cap = 0;
    long long bitsleft = (long long)dlen * 8;
    size_t pos = 0;
    int n = 32;
    uint64_t x = be64_pad(data, dlen, 0);
    while (bitsleft > 0) {
        if (n <= 0) {
            pos += 4;
            x = be64_pad(data, dlen, pos);
            n += 32;
        }
        uint32_t code = (uint32_t)(x >> n);
        HEnt e = h->d1[code >> 24];
        int codelen = (int)e.codelen;
        uint32_t maxcode = e.maxcode;
        if (!e.term) {
            while (codelen <= 32 && code < h->mincode[codelen])
                codelen++;
            if (codelen > 32) {
                free(buf);
                return 0;
            }
            maxcode = h->maxcode[codelen];
        }
        n -= codelen;
        bitsleft -= codelen;
        if (bitsleft < 0)
            break;
        uint32_t r = (maxcode - code) >> (32 - codelen);
        if (r >= (uint32_t)h->ndict) {
            free(buf);
            return 0;
        }
        HDict *it = &h->dict[r];
        if (!it->decoded) {
            unsigned char *dec = NULL;
            size_t dlen2 = 0;
            if (!huff_unpack_rec(h, it->ptr, it->len, &dec, &dlen2, depth + 1)) {
                free(buf);
                return 0;
            }
            it->ptr = dec;
            it->len = dlen2;
            it->decoded = 1;
            it->owned = 1;
        }
        if (!append_bytes(&buf, &len, &cap, it->ptr, it->len)) {
            free(buf);
            return 0;
        }
    }
    if (!buf) {
        buf = malloc(1);
        if (!buf)
            return 0;
        buf[0] = 0;
    }
    *out = buf;
    *outlen = len;
    return 1;
}

static unsigned char *cp1252_to_utf8(const unsigned char *src, size_t len, size_t *outlen)
{
    static const unsigned short hi[32] = {
        0x20AC, 0,      0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039,
        0x0152, 0,      0x017D, 0,      0,      0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
        0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0,      0x017E, 0x0178};
    unsigned char *out = malloc(len * 3 + 1);
    if (!out)
        return NULL;
    size_t o = 0;
    for (size_t i = 0; i < len; i++) {
        unsigned c = src[i];
        if (c >= 0x80 && c < 0xA0) {
            c = hi[c - 0x80];
            if (!c)
                c = '?';
        }
        if (c < 0x80) {
            out[o++] = (unsigned char)c;
        } else if (c < 0x800) {
            out[o++] = (unsigned char)(0xC0 | (c >> 6));
            out[o++] = (unsigned char)(0x80 | (c & 0x3F));
        } else {
            out[o++] = (unsigned char)(0xE0 | (c >> 12));
            out[o++] = (unsigned char)(0x80 | ((c >> 6) & 0x3F));
            out[o++] = (unsigned char)(0x80 | (c & 0x3F));
        }
    }
    out[o] = 0;
    *outlen = o;
    return out;
}

typedef struct {
    int nrec, comp, trc, enc, ver, huff_idx, huff_cnt, first_img;
} MobiInfo;

static int mobi_parse_rec0(const unsigned char *r0, size_t r0len, MobiInfo *mi)
{
    memset(mi, 0, sizeof(*mi));
    if (r0len < 16)
        return 0;
    mi->comp = (int)be16(r0);
    mi->trc = (int)be16(r0 + 8);
    mi->enc = (int)be16(r0 + 12);
    if (r0len >= 16 + 24 && memcmp(r0 + 16, "MOBI", 4) == 0) {
        const unsigned char *mh = r0 + 16;
        size_t ml = r0len - 16;
        mi->enc = (int)be32(mh + 12);
        mi->ver = (int)be32(mh + 20);
        if (ml >= 0x60)
            mi->first_img = (int)be32(mh + 0x5c);
        if (ml >= 0x68) {
            mi->huff_idx = (int)be32(mh + 0x60);
            mi->huff_cnt = (int)be32(mh + 0x64);
        }
    }
    return mi->trc > 0;
}

typedef unsigned char *(*MobiLoadFn)(void *ctx, int idx, size_t *len);

static int mobi_decode_text(MobiLoadFn load, void *ctx, const MobiInfo *mi, unsigned char **out, size_t *outlen)
{
    unsigned char *text = NULL;
    size_t tl = 0, tc = 0;
    Huff *h = NULL;
    int ok = 1;
    if (mi->comp == 17480) {
        if (mi->huff_cnt <= 0 || mi->huff_idx <= 0)
            return 0;
        h = calloc(1, sizeof(*h));
        if (!h)
            return 0;
        size_t rl = 0;
        unsigned char *r = load(ctx, mi->huff_idx, &rl);
        if (!r || rl < 16 || !huff_load(h, r, rl))
            ok = 0;
        free(r);
        for (int i = 1; ok && i < mi->huff_cnt; i++) {
            r = load(ctx, mi->huff_idx + i, &rl);
            if (!r || !huff_add_cdic(h, r, rl))
                ok = 0;
            free(r);
        }
    } else if (mi->comp != 1 && mi->comp != 2) {
        ok = 0;
    }
    for (int i = 1; ok && i <= mi->trc; i++) {
        size_t rl = 0;
        unsigned char *r = load(ctx, i, &rl);
        if (!r) {
            ok = 0;
            break;
        }
        unsigned char *tmp = NULL;
        size_t n = 0;
        if (mi->comp == 1) {
            tmp = r;
            n = rl;
        } else if (mi->comp == 2) {
            ok = palmdoc_unpack(r, rl, &tmp, &n);
            free(r);
        } else {
            ok = huff_unpack_rec(h, r, rl, &tmp, &n, 0);
            free(r);
        }
        if (!ok) {
            free(tmp);
            break;
        }
        unsigned char *nt = buf_grow(text, &tc, tl + n + 1);
        if (!nt) {
            free(tmp);
            ok = 0;
            break;
        }
        text = nt;
        for (size_t k = 0; k < n; k++) {
            unsigned char c = tmp[k];
            if (c == 0)
                c = ' ';
            else if (c < 32 && c != '\n' && c != '\r' && c != '\t')
                c = ' ';
            text[tl++] = c;
        }
        text[tl] = 0;
        free(tmp);
    }
    if (h) {
        huff_free(h);
        free(h);
    }
    if (!ok || tl == 0) {
        free(text);
        return 0;
    }
    if (mi->enc != 65001) {
        size_t ul = 0;
        unsigned char *u = cp1252_to_utf8(text, tl, &ul);
        free(text);
        if (!u)
            return 0;
        text = u;
        tl = ul;
    }
    *out = text;
    *outlen = tl;
    return 1;
}

static const unsigned char *mobi_record_mem(const unsigned char *d, size_t len, int nrec, int idx, size_t *rlen)
{
    *rlen = 0;
    if (idx < 0 || idx >= nrec)
        return NULL;
    size_t off = 78 + (size_t)idx * 8;
    if (off + 8 > len)
        return NULL;
    unsigned a = be32(d + off);
    unsigned b = idx + 1 < nrec ? be32(d + off + 8) : (unsigned)len;
    if (a > len || b < a || b > len)
        return NULL;
    *rlen = b - a;
    return d + a;
}

static unsigned char *mobi_load_mem(void *ctx, int idx, size_t *len)
{
    struct {
        const unsigned char *d;
        size_t len;
        int nrec;
    } *m = ctx;
    size_t rl = 0;
    const unsigned char *r = mobi_record_mem(m->d, m->len, m->nrec, idx, &rl);
    if (!r)
        return NULL;
    unsigned char *c = malloc(rl + 1);
    if (!c)
        return NULL;
    memcpy(c, r, rl);
    c[rl] = 0;
    *len = rl;
    return c;
}

static void add_text_as_chapters(char *text, char ***arr, int *n, int *cap, char ***titles, int *nt, int *tcap)
{
    size_t total = strlen(text);
    size_t pos = 0;
    const size_t CH = 40000;
    while (pos < total) {
        while (pos < total && (text[pos] == '\n' || text[pos] == '\r' || text[pos] == ' '))
            pos++;
        if (pos >= total)
            break;
        size_t end;
        if (total - pos <= CH + 6000) {
            end = total;
        } else {
            end = pos + CH;
            size_t lim = pos + CH / 2, cut = 0;
            for (size_t k = end; k > lim; k--)
                if (text[k] == '\n' && k + 1 < total && text[k + 1] == '\n') {
                    cut = k;
                    break;
                }
            if (!cut)
                for (size_t k = end; k > lim; k--)
                    if (text[k] == '\n') {
                        cut = k;
                        break;
                    }
            if (cut)
                end = cut;
        }
        if (end <= pos)
            end = pos + 1;
        char *part = malloc(end - pos + 1);
        if (!part)
            break;
        memcpy(part, text + pos, end - pos);
        part[end - pos] = 0;
        add_chapter_full(arr, n, cap, titles, nt, tcap, part, "");
        pos = end;
    }
}

static int load_mobi_chapters(const unsigned char *data, size_t len, char ***arr, int *n, int *cap, char ***titles,
                              int *nt, int *tcap)
{
    if (len < 78 || memcmp(data + 60, "BOOK", 4) != 0)
        return 0;
    int nrec = (int)be16(data + 76);
    size_t r0len = 0;
    const unsigned char *r0 = mobi_record_mem(data, len, nrec, 0, &r0len);
    MobiInfo mi;
    if (!r0 || !mobi_parse_rec0(r0, r0len, &mi) || mi.trc >= nrec)
        return 0;
    struct {
        const unsigned char *d;
        size_t len;
        int nrec;
    } ctx = {data, len, nrec};
    unsigned char *text = NULL;
    size_t tlen = 0;
    if (!mobi_decode_text(mobi_load_mem, &ctx, &mi, &text, &tlen))
        return 0;
    char *plain = html_to_text((char *)text, tlen);
    free(text);
    if (!plain)
        return 0;
    add_text_as_chapters(plain, arr, n, cap, titles, nt, tcap);
    free(plain);
    return 1;
}

/* Streaming reader for the very large comic files (115 MB for one BD). */
typedef struct {
    FILE *f;
    long size;
    int nrec;
    long *tab;
} PdbFile;

static int pdb_open(const char *path, PdbFile *p)
{
    memset(p, 0, sizeof(*p));
    p->f = fopen(path, "rb");
    if (!p->f)
        return 0;
    if (fseek(p->f, 0, SEEK_END) != 0)
        goto fail;
    p->size = ftell(p->f);
    if (p->size < 78 || fseek(p->f, 0, SEEK_SET) != 0)
        goto fail;
    unsigned char h[78];
    if (fread(h, 1, 78, p->f) != 78 || memcmp(h + 60, "BOOK", 4) != 0)
        goto fail;
    p->nrec = (int)be16(h + 76);
    if (p->nrec <= 0 || p->nrec > 65535 || 78 + (long)p->nrec * 8 > p->size)
        goto fail;
    unsigned char *raw = malloc((size_t)p->nrec * 8);
    p->tab = malloc((size_t)p->nrec * sizeof(long));
    if (!raw || !p->tab) {
        free(raw);
        goto fail;
    }
    if (fread(raw, 1, (size_t)p->nrec * 8, p->f) != (size_t)p->nrec * 8) {
        free(raw);
        goto fail;
    }
    for (int i = 0; i < p->nrec; i++)
        p->tab[i] = (long)be32(raw + (size_t)i * 8);
    free(raw);
    return 1;
fail:
    free(p->tab);
    p->tab = NULL;
    fclose(p->f);
    p->f = NULL;
    return 0;
}

static void pdb_close(PdbFile *p)
{
    if (p->f)
        fclose(p->f);
    free(p->tab);
    p->f = NULL;
    p->tab = NULL;
}

static unsigned char *pdb_read(PdbFile *p, int idx, size_t *rlen)
{
    *rlen = 0;
    if (!p || idx < 0 || idx >= p->nrec)
        return NULL;
    long a = p->tab[idx];
    long b = idx + 1 < p->nrec ? p->tab[idx + 1] : p->size;
    if (a < 78 || b < a || b > p->size)
        return NULL;
    size_t n = (size_t)(b - a);
    unsigned char *buf = malloc(n + 1);
    if (!buf)
        return NULL;
    if (fseek(p->f, a, SEEK_SET) != 0 || fread(buf, 1, n, p->f) != n) {
        free(buf);
        return NULL;
    }
    buf[n] = 0;
    *rlen = n;
    return buf;
}

static unsigned char *mobi_load_file(void *ctx, int idx, size_t *len)
{
    return pdb_read((PdbFile *)ctx, idx, len);
}

static int mobi_file_text(PdbFile *p, MobiInfo *mi, unsigned char **text, size_t *tlen)
{
    size_t r0len = 0;
    unsigned char *r0 = pdb_read(p, 0, &r0len);
    if (!r0)
        return 0;
    MobiInfo parsed;
    if (!mobi_parse_rec0(r0, r0len, &parsed)) {
        free(r0);
        return 0;
    }
    free(r0);
    parsed.nrec = p->nrec;
    if (parsed.trc <= 0 || parsed.trc >= p->nrec)
        return 0;
    *mi = parsed;
    return mobi_decode_text(mobi_load_file, p, mi, text, tlen);
}

int mobi_comic_pages(const char *path, int *records, int max_records)
{
    if (!path || !records || max_records <= 0)
        return 0;
    PdbFile pf;
    if (!pdb_open(path, &pf))
        return 0;
    MobiInfo mi;
    unsigned char *html = NULL;
    size_t hlen = 0;
    int count = 0;
    if (!mobi_file_text(&pf, &mi, &html, &hlen) || mi.first_img <= 0) {
        pdb_close(&pf);
        free(html);
        return 0;
    }
    size_t i = 0;
    while (i + 4 < hlen && count < max_records) {
        if (html[i] == '<' && (html[i + 1] == 'i' || html[i + 1] == 'I') && (html[i + 2] == 'm' || html[i + 2] == 'M') &&
            (html[i + 3] == 'g' || html[i + 3] == 'G') && (html[i + 4] == ' ' || html[i + 4] == '\t' || html[i + 4] == '/')) {
            size_t e = i + 4;
            while (e < hlen && html[e] != '>')
                e++;
            const char *key = "kindle:embed:";
            size_t kl = 13;
            int id = 0;
            for (size_t k = i; k + kl < e; k++) {
                if (memcmp(html + k, key, kl) == 0) {
                    size_t q = k + kl;
                    while (q < e) {
                        unsigned char c = html[q];
                        int v = -1;
                        if (c >= '0' && c <= '9')
                            v = c - '0';
                        else if (c >= 'A' && c <= 'V')
                            v = c - 'A' + 10;
                        else if (c >= 'a' && c <= 'v')
                            v = c - 'a' + 10;
                        if (v < 0)
                            break;
                        id = id * 32 + v;
                        if (id > 100000)
                            break;
                        q++;
                    }
                    break;
                }
            }
            if (id > 0) {
                int rec = mi.first_img + id - 1;
                if (rec > 0 && rec < mi.nrec)
                    records[count++] = rec;
            }
            i = e + 1;
        } else {
            i++;
        }
    }
    free(html);
    pdb_close(&pf);
    return count;
}

int mobi_image_record(const char *path, int record, unsigned char **out, size_t *out_len)
{
    if (!path || !out || !out_len)
        return 0;
    PdbFile pf;
    if (!pdb_open(path, &pf))
        return 0;
    unsigned char *r = pdb_read(&pf, record, out_len);
    pdb_close(&pf);
    if (!r)
        return 0;
    size_t l = *out_len;
    int ok = (l > 3 && r[0] == 0xff && r[1] == 0xd8) || (l > 8 && memcmp(r, "\x89PNG", 4) == 0) ||
             (l > 6 && memcmp(r, "GIF8", 4) == 0);
    if (!ok) {
        free(r);
        return 0;
    }
    *out = r;
    return 1;
}

static int mobi_img_ok(const unsigned char *r, size_t l)
{
    return (l > 3 && r[0] == 0xff && r[1] == 0xd8) || (l > 8 && memcmp(r, "\x89PNG", 4) == 0) ||
           (l > 6 && memcmp(r, "GIF8", 4) == 0) || (l > 2 && r[0] == 'B' && r[1] == 'M');
}

/* Cover of a MOBI/AZW3: EXTH record 201 (cover offset) or 202 (thumbnail
 * offset), relative to the first image record; first image record as fallback. */
int mobi_cover(const char *path, unsigned char **out, size_t *out_len)
{
    *out = NULL;
    *out_len = 0;
    if (!path || !out || !out_len)
        return 0;
    PdbFile pf;
    if (!pdb_open(path, &pf))
        return 0;
    size_t r0len = 0;
    unsigned char *r0 = pdb_read(&pf, 0, &r0len);
    int ok = 0;
    if (r0) {
        MobiInfo mi;
        if (mobi_parse_rec0(r0, r0len, &mi) && mi.first_img > 0 && mi.first_img < pf.nrec) {
            int cover_off = -1, thumb_off = -1;
            if (r0len >= 16 + 24 && memcmp(r0 + 16, "MOBI", 4) == 0) {
                const unsigned char *mh = r0 + 16;
                size_t mh_len = be32(mh + 4);
                if (mh_len >= 0x10 && 16 + mh_len + 12 <= r0len) {
                    const unsigned char *ex = mh + mh_len;
                    if (memcmp(ex, "EXTH", 4) == 0) {
                        int nex = (int)be32(ex + 8);
                        size_t pos = 12, exlen = r0len - 16 - mh_len;
                        for (int i = 0; i < nex && pos + 8 <= exlen; i++) {
                            int type = (int)be32(ex + pos);
                            size_t len = be32(ex + pos + 4);
                            if (len < 8 || pos + len > exlen)
                                break;
                            if (type == 201 && len >= 12)
                                cover_off = (int)be32(ex + pos + 8);
                            else if (type == 202 && len >= 12 && thumb_off < 0)
                                thumb_off = (int)be32(ex + pos + 8);
                            pos += len;
                        }
                    }
                }
            }
            int tries[10], nt = 0;
            if (cover_off >= 0)
                tries[nt++] = mi.first_img + cover_off;
            if (thumb_off >= 0)
                tries[nt++] = mi.first_img + thumb_off;
            for (int k = 0; k < 8 && k + mi.first_img < pf.nrec; k++)
                tries[nt++] = mi.first_img + k;
            for (int t = 0; t < nt && !ok; t++) {
                int rec = tries[t];
                if (rec <= 0 || rec >= pf.nrec)
                    continue;
                size_t il = 0;
                unsigned char *img = pdb_read(&pf, rec, &il);
                if (img && mobi_img_ok(img, il)) {
                    *out = img;
                    *out_len = il;
                    ok = 1;
                } else {
                    free(img);
                }
            }
        }
        free(r0);
    }
    pdb_close(&pf);
    return ok;
}

int epub_load_book(const char *path, char ***chapters, char ***titles, int *count)
{
    if (chapters)
        *chapters = NULL;
    if (titles)
        *titles = NULL;
    if (count)
        *count = 0;
    if (!chapters || !count)
        return -1;
    size_t len = 0;
    unsigned char *data = read_file(path, &len);
    if (!data)
        return -1;
    char **arr = NULL;
    int n = 0, cap = 0;
    char **tt = NULL;
    int nt = 0, tcap = 0;
    char ***tp = titles ? &tt : NULL;
    int *ntp = titles ? &nt : NULL;
    int *tcapp = titles ? &tcap : NULL;
    if (len >= 4 && data[0] == 'P' && data[1] == 'K' && data[2] == 3 && data[3] == 4) {
        load_epub_chapters(data, len, &arr, &n, &cap, tp, ntp, tcapp);
    } else if (len >= 78 && memcmp(data + 60, "BOOK", 4) == 0) {
        load_mobi_chapters(data, len, &arr, &n, &cap, tp, ntp, tcapp);
    } else {
        load_txt_chapters(data, len, &arr, &n, &cap, tp, ntp, tcapp);
    }
    free(data);
    if (n <= 0) {
        free(arr);
        if (tt) {
            for (int i = 0; i < nt; i++)
                free(tt[i]);
            free(tt);
        }
        return -1;
    }
    *chapters = arr;
    *count = n;
    if (titles)
        *titles = tt;
    return n;
}

int epub_load_file(const char *path, char ***chapters, int *count)
{
    return epub_load_book(path, chapters, NULL, count);
}

void epub_free(char **chapters, int count)
{
    if (!chapters)
        return;
    for (int i = 0; i < count; i++)
        free(chapters[i]);
    free(chapters);
}

void epub_free_titles(char **titles, int count)
{
    if (!titles)
        return;
    for (int i = 0; i < count; i++)
        free(titles[i]);
    free(titles);
}

/* Finds the OPF path of an EPUB archive. */
static int find_opf_path(const unsigned char *d, size_t len, ZipEnt *ents, int ne, char *opf, size_t opfn)
{
    opf[0] = 0;
    size_t xlen = 0;
    const ZipEnt *ce = zip_find(ents, ne, "META-INF/container.xml");
    if (ce) {
        unsigned char *cx = zip_get(d, len, ce, &xlen);
        if (cx) {
            const char *p = strstr((char *)cx, "full-path=");
            if (p) {
                p += 10;
                char q = *p;
                if (q == '"' || q == '\'') {
                    const char *e = strchr(p + 1, q);
                    if (e) {
                        size_t l = (size_t)(e - (p + 1));
                        if (l >= opfn)
                            l = opfn - 1;
                        memcpy(opf, p + 1, l);
                        opf[l] = 0;
                    }
                }
            }
            free(cx);
        }
    }
    if (!opf[0])
        snprintf(opf, opfn, "OEBPS/content.opf");
    if (zip_find(ents, ne, opf))
        return 1;
    for (int i = 0; i < ne; i++) {
        size_t l = strlen(ents[i].name);
        if (l > 4 && !strcasecmp(ents[i].name + l - 4, ".opf")) {
            snprintf(opf, opfn, "%s", ents[i].name);
            return 1;
        }
    }
    return 0;
}

static int image_name(const char *name)
{
    size_t l = strlen(name);
    return l > 4 && (!strcasecmp(name + l - 4, ".jpg") || !strcasecmp(name + l - 5, ".jpeg") ||
                     !strcasecmp(name + l - 4, ".png") || !strcasecmp(name + l - 4, ".gif") ||
                     !strcasecmp(name + l - 4, ".bmp"));
}

int epub_cover(const char *path, unsigned char **out, size_t *out_len)
{
    *out = NULL;
    *out_len = 0;
    size_t len = 0;
    unsigned char *data = read_file(path, &len);
    if (!data)
        return 0;
    if (!(len >= 4 && data[0] == 'P' && data[1] == 'K' && data[2] == 3 && data[3] == 4)) {
        free(data);
        return 0;
    }
    ZipEnt *ents = NULL;
    int ne = 0;
    int ok = 0;
    if (!zip_dir(data, len, &ents, &ne)) {
        free(data);
        return 0;
    }
    char opf[256];
    char href[256] = "";
    if (find_opf_path(data, len, ents, ne, opf, sizeof(opf))) {
        const ZipEnt *oe = zip_find(ents, ne, opf);
        size_t olen = 0;
        unsigned char *ox = oe ? zip_get(data, len, oe, &olen) : NULL;
        if (ox) {
            const char *oxs = (const char *)ox, *oxe = oxs + olen;
            const char *p = oxs;
            /* 1. EPUB3 cover-image property. */
            while (!href[0]) {
                size_t tl = 0;
                const char *t = find_tag(p, oxe, "item", &tl);
                if (!t)
                    break;
                char id[64], h[256], media[64], props[128];
                id[0] = h[0] = media[0] = props[0] = 0;
                xml_attr(t, tl, "href", h, sizeof(h));
                xml_attr(t, tl, "media-type", media, sizeof(media));
                xml_attr(t, tl, "properties", props, sizeof(props));
                xml_attr(t, tl, "id", id, sizeof(id));
                if (h[0] && (strstr(props, "cover-image") ||
                             ((!strcasecmp(id, "cover") || !strcasecmp(id, "cover-image") ||
                               strstr(id, "cover")) && strstr(media, "image"))))
                    snprintf(href, sizeof(href), "%s", h);
                p = t + tl;
            }
            /* 2. EPUB2 <meta name="cover" content="id"/> then manifest item. */
            if (!href[0]) {
                const char *m = strstr(oxs, "name=\"cover\"");
                if (!m)
                    m = strstr(oxs, "name='cover'");
                if (m) {
                    const char *c = strstr(m, "content=");
                    if (c) {
                        c += 8;
                        char q = *c;
                        if (q == '"' || q == '\'') {
                            const char *e = strchr(c + 1, q);
                            if (e) {
                                char cid[64];
                                size_t cl = (size_t)(e - (c + 1));
                                if (cl >= sizeof(cid))
                                    cl = sizeof(cid) - 1;
                                memcpy(cid, c + 1, cl);
                                cid[cl] = 0;
                                p = oxs;
                                while (!href[0]) {
                                    size_t tl = 0;
                                    const char *t = find_tag(p, oxe, "item", &tl);
                                    if (!t)
                                        break;
                                    char id[64], h[256];
                                    if (xml_attr(t, tl, "id", id, sizeof(id)) && !strcmp(id, cid) &&
                                        xml_attr(t, tl, "href", h, sizeof(h)) && h[0])
                                        snprintf(href, sizeof(href), "%s", h);
                                    p = t + tl;
                                }
                            }
                        }
                    }
                }
            }
            /* 3. Any manifest image whose id or href looks like a cover. */
            if (!href[0]) {
                p = oxs;
                while (!href[0]) {
                    size_t tl = 0;
                    const char *t = find_tag(p, oxe, "item", &tl);
                    if (!t)
                        break;
                    char id[64], h[256], media[64];
                    id[0] = h[0] = media[0] = 0;
                    xml_attr(t, tl, "href", h, sizeof(h));
                    xml_attr(t, tl, "media-type", media, sizeof(media));
                    xml_attr(t, tl, "id", id, sizeof(id));
                    if (h[0] && strstr(media, "image") && (strstr(id, "cover") || strstr(h, "cover")))
                        snprintf(href, sizeof(href), "%s", h);
                    p = t + tl;
                }
            }
            if (href[0]) {
                char ipath[320];
                resolve_href(opf, href, ipath, sizeof(ipath));
                const ZipEnt *ie = zip_find(ents, ne, ipath);
                if (!ie) {
                    for (int i = 0; i < ne; i++)
                        if (!strcasecmp(ents[i].name, ipath)) {
                            ie = &ents[i];
                            break;
                        }
                }
                if (ie) {
                    size_t il = 0;
                    unsigned char *img = zip_get(data, len, ie, &il);
                    if (img && il > 0) {
                        *out = img;
                        *out_len = il;
                        ok = 1;
                    } else {
                        free(img);
                    }
                }
            }
            free(ox);
        }
    }
    if (!ok) {
        /* Fallback: first image file of the archive. */
        for (int i = 0; i < ne && !ok; i++) {
            if (image_name(ents[i].name) && !strchr(ents[i].name, '/')) {
                size_t il = 0;
                unsigned char *img = zip_get(data, len, &ents[i], &il);
                if (img && il > 0) {
                    *out = img;
                    *out_len = il;
                    ok = 1;
                } else {
                    free(img);
                }
            }
        }
    }
    free(ents);
    free(data);
    return ok;
}

/* Plain text of the first <tag>...</tag> element of the OPF package. */
static int opf_field(const char *oxs, const char *oxe, const char *tag, char *out, size_t n)
{
    out[0] = '\0';
    size_t tl = 0;
    const char *t = find_tag(oxs, oxe, tag, &tl);
    if (!t)
        return 0;
    const char *body = t + tl, *ce = NULL;
    char close[32];
    snprintf(close, sizeof(close), "</%s", tag);
    for (const char *q = body; q < oxe; q++)
        if (*q == '<' && strncasecmp(q, close, strlen(close)) == 0) {
            ce = q;
            break;
        }
    if (!ce)
        return 0;
    char *txt = html_to_text(body, (size_t)(ce - body));
    if (!txt)
        return 0;
    char *s = txt;
    while (*s == ' ' || *s == '\n' || *s == '\r' || *s == '\t')
        s++;
    size_t o = 0;
    for (; *s && o + 1 < n; s++) {
        if (*s == '\n' || *s == '\r' || *s == '\t')
            continue;
        out[o++] = *s;
    }
    while (o > 0 && out[o - 1] == ' ')
        o--;
    out[o] = '\0';
    free(txt);
    return out[0] != '\0';
}

int epub_meta(const char *path, char *title, size_t tn, char *author, size_t an, char *lang, size_t ln)
{
    if (title && tn)
        title[0] = '\0';
    if (author && an)
        author[0] = '\0';
    if (lang && ln)
        lang[0] = '\0';
    size_t len = 0;
    unsigned char *data = read_file(path, &len);
    if (!data)
        return 0;
    int ok = 0;
    ZipEnt *ents = NULL;
    int ne = 0;
    if ((len >= 4 && data[0] == 'P' && data[1] == 'K' && data[2] == 3 && data[3] == 4) &&
        zip_dir(data, len, &ents, &ne)) {
        char opf[256];
        if (find_opf_path(data, len, ents, ne, opf, sizeof(opf))) {
            const ZipEnt *oe = zip_find(ents, ne, opf);
            size_t olen = 0;
            unsigned char *ox = oe ? zip_get(data, len, oe, &olen) : NULL;
            if (ox && olen > 0) {
                const char *a = (const char *)ox, *b = a + olen;
                if (title && tn && opf_field(a, b, "dc:title", title, tn))
                    ok = 1;
                if (author && an && opf_field(a, b, "dc:creator", author, an))
                    ok = 1;
                if (lang && ln && opf_field(a, b, "dc:language", lang, ln))
                    ok = 1;
            }
            free(ox);
        }
    }
    free(ents);
    free(data);
    return ok;
}
