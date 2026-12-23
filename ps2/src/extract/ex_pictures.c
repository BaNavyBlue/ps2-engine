/* (build 189) tools/extract_pictures.py in C: the pictures, the art as the
 * game draws it (docs/asset_format.md), from what the earlier steps wrote
 * -- the window maps (assets/winart), the nametables, the palette PNGs --
 * and the art itself from the cartridge (exsheets.c). A portrait is its
 * window's interior drawn from its sheet in its palette line; a cut-scene
 * picture its nametable drawn whole in the screen's palettes, cut to the
 * cells that name a tile. Each is an RGBA PNG with its JSON, and where an
 * effect recolours it a slot map. extract_pictures.py says what each
 * table below is; they were written in from it by a script. */

#include "excommon.h"
#include "exart.h"
#include "exsheets.h"
#include "../core/png.h"
#include "../core/pngwrite.h"

#include <stdlib.h>
#include <string.h>

void ex_step_pictures(Extract *x, const ExArgs *a);

#define PORTRAIT_LINE 2
#define H_FLIP 0x80000000ull
#define V_FLIP 0x40000000ull
#define D_FLIP 0x20000000ull

typedef struct {
    const char *art;
    long long   palette;
    const char *name;
    int         line;
    int         art_byte;
} Portrait;

typedef struct {
    const char *thing;
    int         lo;
    int         hi;
} Slots;

typedef struct {
    const char *thing;
    const char *nametable;
    int         palettes[4];
    int         rows;           /* a stacked frame's rows */
    int         frames;         /* 0: one frame, "1" */
} Scene;

/* BUILDING_PORTRAITS[0] and LIBRARY_GRAPH */
static const Portrait ROLF = { "rolf_portrait", 0x11, "Rolf", 1, 0xA0 };
static const Portrait LIBRARY_GRAPH = { "graph_portrait", 0x2B, "LibraryGraph", 1, 0xA0 };
#define LIBRARY_WINDOW "WinArt_LibraryGraphPortrait"
#define LIBRARY_THING  "library_graph"

/* NEVER_SHOWN */
static const int NEVER_SHOWN[] = { 0x19, 0x1A, 0x1C, 0x1D };

/* SLOTS: the entries lo..hi an effect writes */
static const Slots SLOTS[] = {
    { "radar", 5, 5 },
    { "library_graph", 1, 15 },
    { "sega_logo", 2, 12 },
    { "ending_stars", 9, 12 },
    { "tyler_monitor", 12, 15 },
    { "mother_brain_stars", 8, 15 },
};

/* SCENES: the nametable, the palettes by line (a PalettePtrs index,
 * -1 for none), the stacked frames' rows (0: one frame) */
static const Scene SCENES[] = {
    { "lutz", "LutzPortraitTileInd",
      { -1, -1, -1, 0x3B }, 0, 0 },
    { "flight_planet_to_dezolis", "SpaceshipPlanetTileInd",
      { -1, -1, -1, 0x39 }, 0, 0 },
    { "flight_planet_to_motavia", "SpaceshipPlanetTileInd",
      { -1, -1, -1, 0x3A }, 0, 0 },
    { "nei_face", "NeiDeathTileInd",
      { -1, 0x35, -1, -1 }, 0, 0 },
    { "nei_face_starry", "NeiDeathTileInd",
      { -1, 0x36, -1, -1 }, 0, 0 },
    { "nei_eyes_closed", "NeiBodyTileInd",
      { -1, 0x36, -1, -1 }, 0, 0 },
    { "battle_floor", "BattleFloorTileInd",
      { 0x2F, -1, -1, -1 }, 0, 0 },
    { "ending_rudo", "EndingPage1PortraitTileInd",
      { -1, -1, 0x44, -1 }, 0, 0 },
    { "ending_amy", "EndingPage2PortraitTileInd",
      { -1, -1, 0x45, -1 }, 0, 0 },
    { "ending_kain", "EndingPage3PortraitTileInd",
      { -1, -1, 0x46, -1 }, 0, 0 },
    { "ending_shir", "EndingPage4PortraitTileInd",
      { -1, -1, 0x47, -1 }, 0, 0 },
    { "ending_hugh", "EndingPage5PortraitTileInd",
      { -1, -1, 0x48, -1 }, 0, 0 },
    { "ending_anna", "EndingPage6PortraitTileInd",
      { -1, -1, 0x49, -1 }, 0, 0 },
    { "ending_rolf", "EndingLastPictureTileInd",
      { -1, -1, 0x4A, -1 }, 0, 0 },
    { "sega_logo", "SegaLogoTileInd",
      { 0x00, -1, -1, -1 }, 0, 0 },
    { "ending_stars", "EndingStarfieldTileInd",
      { -1, -1, -1, 0x4B }, 0, 0 },
    { "tyler_monitor", "TylerSpcshp_MonitorTileInd",
      { -1, -1, -1, 0x2A }, 12, 5 },
    { "dream_waking", "DreamWakingTileInd",
      { -1, -1, -1, 0x30 }, 0, 0 },
    { "dream_battle", "DreamBattleTileInd",
      { -1, -1, -1, 0x01 }, 0, 0 },
    { "dream_help", "DreamHelpTileInd",
      { -1, -1, -1, 0x01 }, 0, 0 },
    { "tyler_portrait", "TylerPortraitTileInd",
      { -1, -1, 0x2A, -1 }, 0, 0 },
    { "title", "TitleScrPlaneATileInd",
      { -1, -1, 0x01, -1 }, 0, 0 },
    { "title_background", "TitleScrBGTileInd",
      { -1, 0x01, -1, -1 }, 0, 0 },
    { "gameover_background", "GameOverBGTileInd",
      { -1, 0x01, -1, -1 }, 0, 0 },
    { "mother_brain_stars", "MotherBrainMachineTileInd",
      { -1, -1, -1, 0x2F }, 0, 0 },
};

static const Slots *slots_of(const char *thing)
{
    for (size_t i = 0; i < sizeof SLOTS / sizeof SLOTS[0]; i++) {
        if (strcmp(SLOTS[i].thing, thing) == 0) {
            return &SLOTS[i];
        }
    }
    return NULL;
}

static bool in_slots(const Slots *s, int i)
{
    return s != NULL && i >= s->lo && i <= s->hi;
}

/* ---- the Tiled maps the earlier steps wrote ---- */

typedef struct {
    long long   first;
    long long   byte_base;
    long long   palette_line;
    long long   vram_base;
    const char *stem;           /* the image's file name less its suffix */
} Set;

typedef struct {
    Set                *sets;
    int                 nsets;
    int                 w;
    int                 h;
    unsigned long long *gids;
    int                 ngids;
} Tmx;

static bool digits_at(const char *p, long long *v, const char **end)
{
    const char *s = p;
    bool neg = false;
    if (*s == '-') {
        neg = true;
        s++;
    }
    if (*s < '0' || *s > '9') {
        return false;
    }
    long long n = 0;
    while (*s >= '0' && *s <= '9') {
        n = n * 10 + (*s - '0');
        s++;
    }
    *v   = neg ? -n : n;
    *end = s;
    return true;
}

static bool word_char(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
        || (c >= '0' && c <= '9') || c == '_';
}

/* A tileset's body: its int properties (the last of a name wins, as a
 * dict built from re.findall) and its image. */
static void read_set(Extract *x, const char *body, const char *stop, Set *s)
{
    static const char PROP[] = "<property name=\"";
    static const char MID[] = "\" type=\"int\" value=\"";
    for (const char *p = body; p < stop;) {
        const char *at = strstr(p, PROP);
        if (at == NULL || at >= stop) {
            break;
        }
        const char *name = at + strlen(PROP);
        const char *e = name;
        while (word_char(*e)) {
            e++;
        }
        long long v = 0;
        const char *after = NULL;
        if (e > name && strncmp(e, MID, strlen(MID)) == 0
            && digits_at(e + strlen(MID), &v, &after) && *after == '"'
            && after < stop) {
            size_t n = (size_t)(e - name);
            if (n == 9 && strncmp(name, "byte_base", 9) == 0) {
                s->byte_base = v;
            } else if (n == 12 && strncmp(name, "palette_line", 12) == 0) {
                s->palette_line = v;
            } else if (n == 9 && strncmp(name, "vram_base", 9) == 0) {
                s->vram_base = v;
            }
            p = after + 1;
        } else {
            p = at + 1;
        }
    }
    static const char IMAGE[] = "<image source=\"";
    const char *img = strstr(body, IMAGE);
    if (img != NULL && img < stop) {
        const char *src = img + strlen(IMAGE);
        const char *q = strchr(src, '"');
        if (q != NULL && q > src) {
            const char *base = src;
            for (const char *c = src; c < q; c++) {
                if (*c == '/' || *c == '\\') {
                    base = c + 1;
                }
            }
            const char *dot = NULL;
            for (const char *c = base + 1; c < q; c++) {
                if (*c == '.') {
                    dot = c;
                }
            }
            s->stem = ex_strndup(x, base, (size_t)(((dot != NULL) ? dot : q)
                                                   - base));
        }
    }
}

static int cmp_set(const void *a, const void *b)
{
    const Set *p = a;
    const Set *q = b;
    if (p->first != q->first) {
        return (p->first < q->first) ? -1 : 1;
    }
    return (p->byte_base > q->byte_base) - (p->byte_base < q->byte_base);
}

/* The layer tag's last ` key="N"` before its '>'. */
static long long layer_attr(Extract *x, const char *text, const char *key,
                            const char *path)
{
    const char *layer = strstr(text, "<layer");
    const char *close = (layer != NULL) ? strchr(layer, '>') : NULL;
    char *pat = ex_fmt(x, " %s=\"", key);
    long long v = -1;
    for (const char *p = layer; p != NULL && close != NULL;) {
        const char *at = strstr(p, pat);
        if (at == NULL || at >= close) {
            break;
        }
        long long n = 0;
        const char *end = NULL;
        if (digits_at(at + strlen(pat), &n, &end) && *end == '"'
            && at[strlen(pat)] != '-' && end < close) {
            v = n;
        }
        p = at + 1;
    }
    if (v < 0) {
        ex_fail(x, "%s: no layer %s", path, key);
    }
    return v;
}

static Tmx read_tmx(Extract *x, const char *path)
{
    Tmx t;
    memset(&t, 0, sizeof t);
    char *text = (char *)ex_read_file(x, path, NULL);
    if (text == NULL) {
        ex_fail(x, "%s: no such file", path);
    }
    int cap = 8;
    t.sets = ex_alloc(x, sizeof *t.sets * (size_t)cap);
    static const char OPEN[] = "<tileset firstgid=\"";
    for (const char *p = text;;) {
        const char *at = strstr(p, OPEN);
        if (at == NULL) {
            break;
        }
        long long first = 0;
        const char *end = NULL;
        const char *stop = NULL;
        if (!digits_at(at + strlen(OPEN), &first, &end) || *end != '"'
            || at[strlen(OPEN)] == '-'
            || (stop = strstr(end + 1, "</tileset>")) == NULL) {
            p = at + 1;
            continue;
        }
        if (t.nsets == cap) {
            Set *more = ex_alloc(x, sizeof *more * (size_t)cap * 2);
            memcpy(more, t.sets, sizeof *more * (size_t)cap);
            t.sets = more;
            cap *= 2;
        }
        Set s;
        memset(&s, 0, sizeof s);
        s.first = first;
        read_set(x, end + 1, stop, &s);
        t.sets[t.nsets++] = s;
        p = stop + strlen("</tileset>");
    }
    if (t.nsets > 1) {
        /* sets.sort(): by firstgid, the byte base after (stable enough:
         * the maps never give two tilesets one firstgid) */
        qsort(t.sets, (size_t)t.nsets, sizeof *t.sets, cmp_set);
    }
    t.w = (int)layer_attr(x, text, "width", path);
    t.h = (int)layer_attr(x, text, "height", path);
    static const char DATA[] = "<data encoding=\"csv\">";
    const char *csv = strstr(text, DATA);
    const char *csv_end = (csv != NULL) ? strstr(csv, "</data>") : NULL;
    if (csv_end == NULL) {
        ex_fail(x, "%s: no CSV layer", path);
    }
    csv += strlen(DATA);
    t.gids = ex_alloc(x, sizeof *t.gids * (size_t)(csv_end - csv + 1));
    const char *p = csv;
    while (p <= csv_end) {
        const char *comma = memchr(p, ',', (size_t)(csv_end - p));
        const char *stop = (comma != NULL) ? comma : csv_end;
        /* the value with the newlines out and its blanks round it */
        const char *s = p;
        const char *e = stop;
        while (s < e && (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')) {
            s++;
        }
        while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r'
                         || e[-1] == '\n')) {
            e--;
        }
        if (e > s) {
            unsigned long long v = 0;
            for (const char *c = s; c < e; c++) {
                if (*c == '\n') {
                    continue;
                }
                if (*c < '0' || *c > '9') {
                    ex_fail(x, "%s: a cell \"%.*s\" is not a number", path,
                            (int)(e - s), s);
                }
                v = v * 10 + (unsigned long long)(*c - '0');
            }
            t.gids[t.ngids++] = v;
        }
        if (comma == NULL) {
            break;
        }
        p = comma + 1;
    }
    return t;
}

/* ---- the palettes ---- */

typedef struct {
    u8   rgb[16][3];
    bool have[16];
    const char *name;           /* the PalettePtrs entry's */
} Line;

static const JsonValue *ptr_entry(Extract *x, const JsonValue *ptrs,
                                  long long index)
{
    for (const JsonValue *e = ptrs->child; e != NULL; e = e->next) {
        const JsonValue *i = json_get(e, "index");
        if (i != NULL && i->type == JSON_NUMBER
            && (long long)i->number == index) {
            return e;
        }
    }
    ex_fail(x, "no PalettePtrs entry %lld in paletteptrs.json", index);
}

static long long num(Extract *x, const JsonValue *o, const char *key)
{
    const JsonValue *v = json_get(o, key);
    if (v == NULL || v->type != JSON_NUMBER) {
        ex_fail(x, "an entry with no \"%s\"", key);
    }
    return (long long)v->number;
}

/* The palette PNG's colours, read back as Pillow's getpalette() gives
 * them. */
static int png_palette(Extract *x, const char *path, u8 pal[256][3])
{
    size_t size = 0;
    u8 *file = ex_read_file(x, path, &size);
    PngImage img;
    if (!png_decode_indexed(&img, file, size, path)) {
        ex_fail(x, "%s: not a palette PNG", path);
    }
    int n = img.pal_count;
    memcpy(pal, img.pal, sizeof img.pal);
    png_free(&img);
    return n;
}

/* palette_line: entry `index`'s first 16 colours. palette_for_line (for
 * `line` >= 0): its colours for that palette line, by where it loads. */
static Line palette(Extract *x, const char *assets, const JsonValue *ptrs,
                    long long index, int line)
{
    const JsonValue *e = ptr_entry(x, ptrs, index);
    Line out;
    memset(&out, 0, sizeof out);
    out.name = json_str(e, "name", "");
    u8 pal[256][3];
    int n = png_palette(x, ex_path(x, assets, ex_fmt(x, "palettes/%s",
                                                     json_str(e, "file", ""))),
                        pal);
    long long start = num(x, e, "line") * 16 + num(x, e, "entry");
    long long words = num(x, e, "words");
    for (int k = 0; k < 16; k++) {
        long long at = k;
        bool loaded = true;
        if (line >= 0) {
            at = line * 16 + k - start;
            loaded = at >= 0 && at < words;
        }
        if (!loaded) {
            continue;
        }
        if (at >= n) {
            ex_fail(x, "PalettePtrs %lld: its PNG has %d colours", index, n);
        }
        memcpy(out.rgb[k], pal[at], 3);
        out.have[k] = true;
    }
    return out;
}

/* ---- writing ---- */

static void write_rgba(Extract *x, const char *path, int w, int h,
                       const u8 *rgba)
{
    ex_write_png(x, path, w, h, 8, 6, rgba, (size_t)w * 4, NULL, 0);
}

/* A slot map: indices, a grey ramp of 16 for a palette (Pillow keeps the
 * 16 it is given). */
static void write_slots(Extract *x, const char *path, int w, int h,
                        const u8 *idx)
{
    u8 grey[16 * 3];
    for (int i = 0; i < 16; i++) {
        grey[3 * i] = grey[3 * i + 1] = grey[3 * i + 2] = (u8)(i * 17);
    }
    ex_write_png(x, path, w, h, 8, 3, idx, (size_t)w, grey, 16);
}

static void write_json(Extract *x, const char *path, const JOut *v)
{
    ex_write_text(x, path, ex_fmt(x, "%s\n", jo_dump(x, v, 2, false)));
}

static JOut *pair(Extract *x, long long p, long long q)
{
    JOut *a = jo_arr(x);
    jo_add(a, jo_int(x, p));
    jo_add(a, jo_int(x, q));
    return a;
}

/* ---- the portraits ---- */

typedef struct {
    int         w;
    int         h;
    u8         *rgba;
    const char *thing;
} Made;

typedef struct {
    Extract         *x;
    const char      *assets;
    const char      *out;
    ExSheets        *art;
    const JsonValue *ptrs;
    Made            *made;
    int              nmade;
    ExStr            problems;
} Ctx;

static void problem(Ctx *c, const char *text)
{
    ex_str_addf(&c->problems, "  %s\n", text);
}

/* re.sub(r"(?<!^)(?=[A-Z])", "_", name).lower(), runs of "_" one */
static char *snake_name(Extract *x, const char *name)
{
    ExStr s;
    ex_str_init(x, &s);
    for (size_t i = 0; name[i] != '\0'; i++) {
        char c = name[i];
        if (i > 0 && c >= 'A' && c <= 'Z') {
            ex_str_addc(&s, '_');
        }
        ex_str_addc(&s, (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c);
    }
    ExStr t;
    ex_str_init(x, &t);
    for (size_t i = 0; i < s.len; i++) {
        if (s.buf[i] == '_' && t.len > 0 && t.buf[t.len - 1] == '_') {
            continue;
        }
        ex_str_addc(&t, s.buf[i]);
    }
    return (t.buf != NULL) ? t.buf : ex_strdup(x, "");
}

/* make_picture: the window's interior cells drawn from the portrait's
 * art; its thing, or NULL. Windows that draw the same picture share
 * one. */
static const char *make_picture(Ctx *c, const char *win_art,
                                const Portrait *p, const char *thing)
{
    Extract *x = c->x;
    Tmx t = read_tmx(x, ex_path(x, c->assets,
                                ex_fmt(x, "winart/%s.tmx", win_art)));
    const ExSheet *sheet = ex_sheet(c->art, p->art);
    Line colours = palette(x, c->assets, c->ptrs, p->palette, -1);
    if (t.ngids < t.w * t.h) {
        ex_fail(x, "%s: %d cells, not %dx%d", win_art, t.ngids, t.w, t.h);
    }
    /* the cells inside the frame whose byte is the portrait's art */
    int r0 = -1;
    int r1 = -1;
    int c0 = -1;
    int c1 = -1;
    int *local = ex_alloc(x, sizeof *local * (size_t)(t.w * t.h + 1));
    for (int i = 0; i < t.w * t.h; i++) {
        local[i] = -1;
    }
    for (int r = 1; r < t.h - 1; r++) {
        for (int col = 0; col < t.w; col++) {
            long long gid = (long long)t.gids[r * t.w + col];
            const Set *set = NULL;
            for (int k = 0; k < t.nsets; k++) {
                if (t.sets[k].first <= gid) {
                    set = &t.sets[k];
                }
            }
            if (set == NULL) {
                ex_fail(x, "%s: gid %lld is in no tileset", win_art, gid);
            }
            long long byte = gid - set->first + set->byte_base;
            long long at = byte - p->art_byte;
            if (at < 0 || at >= sheet->count) {
                continue;
            }
            local[r * t.w + col] = (int)at;
            r0 = (r0 < 0 || r < r0) ? r : r0;
            r1 = (r > r1) ? r : r1;
            c0 = (c0 < 0 || col < c0) ? col : c0;
            c1 = (col > c1) ? col : c1;
        }
    }
    if (r0 < 0) {
        problem(c, ex_fmt(x, "%s: no cell from %s", win_art, p->art));
        return NULL;
    }
    int pw = (c1 - c0 + 1) * 8;
    int ph = (r1 - r0 + 1) * 8;
    u8 *rgba = ex_alloc(x, (size_t)pw * (size_t)ph * 4);
    u8 *entries = ex_alloc(x, (size_t)pw * (size_t)ph);
    for (int r = r0; r <= r1; r++) {
        for (int col = c0; col <= c1; col++) {
            int at = local[r * t.w + col];
            if (at < 0) {
                continue;
            }
            const u8 *tile = sheet->px + (size_t)at * 64;
            for (int i = 0; i < 64; i++) {
                int v = tile[i];
                if (v == 0) {
                    continue;
                }
                if (!colours.have[v]) {
                    ex_fail(x, "%s: colour %d is not in its palette", win_art,
                            v);
                }
                size_t o = (size_t)((r - r0) * 8 + i / 8) * (size_t)pw
                         + (size_t)((col - c0) * 8 + i % 8);
                memcpy(rgba + o * 4, colours.rgb[v], 3);
                rgba[o * 4 + 3] = 255;
                entries[o] = (u8)v;
            }
        }
    }
    if (thing == NULL) {
        thing = ex_ends(p->art, "_portrait")
              ? ex_strndup(x, p->art, strlen(p->art) - strlen("_portrait"))
              : p->art;
    }
    for (int i = 0; i < c->nmade; i++) {
        const Made *m = &c->made[i];
        if (m->w == pw && m->h == ph
            && memcmp(m->rgba, rgba, (size_t)pw * (size_t)ph * 4) == 0) {
            return m->thing;
        }
    }
    for (int i = 0; i < c->nmade; i++) {
        if (strcmp(c->made[i].thing, thing) == 0) {
            thing = snake_name(x, p->name);
            break;
        }
    }
    Made m = { pw, ph, rgba, thing };
    c->made[c->nmade++] = m;

    char *d = ex_path(x, c->out, ex_fmt(x, "portraits/%s", thing));
    ex_mkdirs(x, d);
    write_rgba(x, ex_path(x, d, ex_fmt(x, "%s.png", thing)), pw, ph, rgba);
    JOut *frame = jo_obj(x);
    jo_sets(x, frame, "file", ex_fmt(x, "%s.png", thing));
    const Slots *slots = slots_of(thing);
    if (slots != NULL) {
        for (int i = 0; i < pw * ph; i++) {
            entries[i] = in_slots(slots, entries[i]) ? entries[i] : 0;
        }
        write_slots(x, ex_path(x, d, ex_fmt(x, "%s_slots.png", thing)), pw,
                    ph, entries);
        jo_sets(x, frame, "slots", ex_fmt(x, "%s_slots.png", thing));
    }
    JOut *frames = jo_obj(x);
    jo_set(x, frames, "1", frame);
    JOut *desc = jo_obj(x);
    jo_sets(x, desc, "thing", thing);
    jo_sets(x, desc, "kind", "portrait");
    jo_set(x, desc, "size", pair(x, pw, ph));
    jo_set(x, desc, "anchor", pair(x, 0, 0));
    jo_set(x, desc, "frames", frames);
    jo_sets(x, desc, "window", win_art);
    jo_set(x, desc, "at", pair(x, c0 + 1, r0));
    jo_sets(x, desc, "source", ex_fmt(x, "%s.png, PalettePtrs %lld (%s) in "
                                         "line %d, %s", p->art, p->palette,
                                      colours.name, p->line, win_art));
    write_json(x, ex_path(x, d, ex_fmt(x, "%s.json", thing)), desc);
    return thing;
}

/* ---- the cut-scene pictures ---- */

typedef struct {
    int         frame;
    int         r;
    int         c;
    u8          tile[64];
    int         line;
} Drawn;

typedef struct {
    const char    *stem;
    const ExSheet *sheet;
} Used;

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static bool scene_picture(Ctx *c, const Scene *sp)
{
    Extract *x = c->x;
    const char *name = sp->nametable;
    Tmx t = read_tmx(x, ex_path(x, c->assets,
                                ex_fmt(x, "nametables/%s.tmx", name)));
    Line lines[4];
    bool has_line[4];
    for (int l = 0; l < 4; l++) {
        has_line[l] = sp->palettes[l] >= 0;
        if (has_line[l]) {
            lines[l] = palette(x, c->assets, c->ptrs, sp->palettes[l], l);
        }
    }
    int nframes = (sp->frames > 0) ? sp->frames : 1;
    int rows = (sp->frames > 0) ? sp->rows : t.h;
    bool *named = ex_alloc(x, sizeof *named * (size_t)(rows * t.w + 1));
    Used used[16];
    int nused = 0;
    Drawn *drawn = ex_alloc(x, sizeof *drawn
                                * (size_t)(nframes * rows * t.w + 1));
    int ndrawn = 0;
    for (int f = 0; f < nframes; f++) {
        int first = (sp->frames > 0) ? f * sp->rows : 0;
        for (int r = 0; r < rows; r++) {
            for (int col = 0; col < t.w; col++) {
                int k = (first + r) * t.w + col;
                if (k >= t.ngids) {
                    ex_fail(x, "%s: no cell %d,%d", name, col, first + r);
                }
                unsigned long long g = t.gids[k];
                long long gid = (long long)(g & ~(H_FLIP | V_FLIP | D_FLIP));
                if (gid == 0) {
                    continue;
                }
                char *at = ex_fmt(x, "%d,%d", col, first + r);
                if (g & D_FLIP) {
                    problem(c, ex_fmt(x, "%s: a diagonal flip at %s", name, at));
                    continue;
                }
                const Set *set = NULL;
                for (int s = 0; s < t.nsets; s++) {
                    if (t.sets[s].first <= gid
                        && (set == NULL || t.sets[s].first > set->first)) {
                        set = &t.sets[s];
                    }
                }
                if (set == NULL || set->stem == NULL) {
                    ex_fail(x, "%s: gid %lld is in no tileset", name, gid);
                }
                if (set->vram_base + gid - set->first != 0) {
                    named[r * t.w + col] = true;
                }
                const ExSheet *sheet = NULL;
                for (int u = 0; u < nused; u++) {
                    if (strcmp(used[u].stem, set->stem) == 0) {
                        sheet = used[u].sheet;
                    }
                }
                if (sheet == NULL) {
                    if (nused == 16) {
                        ex_fail(x, "%s: more than 16 sheets", name);
                    }
                    sheet = ex_sheet(c->art, set->stem);
                    used[nused].stem  = set->stem;
                    used[nused].sheet = sheet;
                    nused++;
                }
                long long idx = gid - set->first;
                if (idx >= sheet->count) {
                    ex_fail(x, "%s: tile %lld of %s, which has %d", name, idx,
                            set->stem, sheet->count);
                }
                Drawn d;
                memset(&d, 0, sizeof d);
                const u8 *src = sheet->px + (size_t)idx * 64;
                bool blank = true;
                for (int y = 0; y < 8; y++) {
                    int sy = (g & V_FLIP) ? 7 - y : y;
                    for (int xx = 0; xx < 8; xx++) {
                        int sx = (g & H_FLIP) ? 7 - xx : xx;
                        d.tile[y * 8 + xx] = src[sy * 8 + sx];
                        blank = blank && src[sy * 8 + sx] == 0;
                    }
                }
                if (blank) {
                    continue;
                }
                long long line = set->palette_line;
                if (line < 0 || line > 3 || !has_line[line]) {
                    problem(c, ex_fmt(x, "%s: cell %s draws in line %lld, "
                                         "which SCENES gives no palette",
                                      name, at, line));
                    continue;
                }
                bool missing = false;
                for (int i = 0; i < 64; i++) {
                    if (d.tile[i] != 0 && !lines[line].have[d.tile[i]]) {
                        missing = true;
                    }
                }
                if (missing) {
                    problem(c, ex_fmt(x, "%s: cell %s draws a colour of line "
                                         "%lld its palette does not load",
                                      name, at, line));
                    continue;
                }
                d.frame = f;
                d.r     = r;
                d.c     = col;
                d.line  = (int)line;
                drawn[ndrawn++] = d;
            }
        }
    }
    if (ndrawn == 0) {
        problem(c, ex_fmt(x, "%s: nothing drawn", name));
        return false;
    }
    int r0 = -1;
    int r1 = -1;
    int c0 = -1;
    int c1 = -1;
    for (int r = 0; r < rows; r++) {
        for (int col = 0; col < t.w; col++) {
            if (!named[r * t.w + col]) {
                continue;
            }
            r0 = (r0 < 0 || r < r0) ? r : r0;
            r1 = (r > r1) ? r : r1;
            c0 = (c0 < 0 || col < c0) ? col : c0;
            c1 = (col > c1) ? col : c1;
        }
    }
    if (r0 < 0) {
        ex_fail(x, "%s: no cell names a tile", name);
    }
    int pw = (c1 - c0 + 1) * 8;
    int ph = (r1 - r0 + 1) * 8;
    const Slots *slots = slots_of(sp->thing);
    char *d = ex_path(x, c->out, ex_fmt(x, "scenes/%s", sp->thing));
    ex_mkdirs(x, d);
    JOut *described = jo_obj(x);
    for (int f = 0; f < nframes; f++) {
        char *key = (sp->frames > 0) ? ex_fmt(x, "%d", f) : "1";
        char *stem = (nframes == 1) ? ex_strdup(x, sp->thing)
                                    : ex_fmt(x, "%s_%s", sp->thing, key);
        u8 *rgba = ex_alloc(x, (size_t)pw * (size_t)ph * 4);
        u8 *entries = ex_alloc(x, (size_t)pw * (size_t)ph);
        for (int k = 0; k < ndrawn; k++) {
            const Drawn *dr = &drawn[k];
            if (dr->frame != f) {
                continue;
            }
            for (int i = 0; i < 64; i++) {
                int v = dr->tile[i];
                if (v == 0) {
                    continue;
                }
                int px = (dr->c - c0) * 8 + i % 8;
                int py = (dr->r - r0) * 8 + i / 8;
                if (px < 0 || px >= pw || py < 0 || py >= ph) {
                    ex_fail(x, "%s: cell %d,%d drawn outside the picture",
                            name, dr->c, dr->r);
                }
                size_t o = (size_t)py * (size_t)pw + (size_t)px;
                memcpy(rgba + o * 4, lines[dr->line].rgb[v], 3);
                rgba[o * 4 + 3] = 255;
                entries[o] = in_slots(slots, v) ? (u8)v : 0;
            }
        }
        write_rgba(x, ex_path(x, d, ex_fmt(x, "%s.png", stem)), pw, ph, rgba);
        JOut *frame = jo_obj(x);
        jo_sets(x, frame, "file", ex_fmt(x, "%s.png", stem));
        if (slots != NULL) {
            write_slots(x, ex_path(x, d, ex_fmt(x, "%s_slots.png", stem)), pw,
                        ph, entries);
            jo_sets(x, frame, "slots", ex_fmt(x, "%s_slots.png", stem));
        }
        jo_set(x, described, key, frame);
    }

    ExStr pals;
    ex_str_init(x, &pals);
    for (int l = 0; l < 4; l++) {
        if (has_line[l]) {
            ex_str_addf(&pals, "%sline %d PalettePtrs %d (%s)",
                        (pals.len > 0) ? ", " : "", l, sp->palettes[l],
                        lines[l].name);
        }
    }
    ExStr table;
    ex_str_init(x, &table);
    ex_str_add(&table, name);
    if (nframes > 1) {
        ex_str_addf(&table, " (%d rows a frame, from row ", rows);
        for (int f = 0; f < nframes; f++) {
            ex_str_addf(&table, "%s%d for %d", (f > 0) ? ", " : "",
                        f * sp->rows, f);
        }
        ex_str_add(&table, ")");
    }
    const char **files = ex_alloc(x, sizeof *files * (size_t)(nused + 1));
    for (int u = 0; u < nused; u++) {
        files[u] = ex_fmt(x, "%s.png", used[u].stem);
    }
    if (nused > 1) {
        qsort(files, (size_t)nused, sizeof *files, cmp_str);
    }
    ExStr source;
    ex_str_init(x, &source);
    for (int u = 0; u < nused; u++) {
        ex_str_addf(&source, "%s%s", (u > 0) ? ", " : "", files[u]);
    }
    ex_str_addf(&source, ", %s, %s", pals.buf, table.buf);

    JOut *desc = jo_obj(x);
    jo_sets(x, desc, "thing", sp->thing);
    jo_sets(x, desc, "kind", "scene");
    jo_set(x, desc, "size", pair(x, pw, ph));
    jo_set(x, desc, "anchor", pair(x, 0, 0));
    jo_set(x, desc, "frames", described);
    jo_sets(x, desc, "nametable", name);
    jo_set(x, desc, "at", pair(x, c0, r0));
    jo_sets(x, desc, "source", source.buf);
    write_json(x, ex_path(x, d, ex_fmt(x, "%s.json", sp->thing)), desc);
    return true;
}

/* ---- (build 195) the sprites as pictures: extract_pictures.py's
 * sprite_pictures, which says what each table is -- the party, the Gaira
 * ring, the townspeople, the chests and the scene objects the map draws
 * in PALETTE_FIELD_COMMON's two lines, a picture a frame as the screen
 * shows it, every frame of a thing in one rectangle with its anchor. */

#define FIELD_COMMON      0x02
#define WALK_ART_TILES    72
#define WALK_FLIPPED_FROM 9
#define RING_LIST         13
#define RING_TILE         0x320
#define POOL_TILES        0x800     /* a tile number past any art list's */
#define OBJECTS_MAX       256       /* past any ObjID_ */

typedef struct {
    const char *name;
    int         art;
    int         line;
} PartyMember;

static const PartyMember PARTY[] = {
    { "rolf", 0, 0 }, { "nei", 1, 1 }, { "rudo", 4, 0 }, { "amy", 2, 0 },
    { "hugh", 5, 1 }, { "anna", 3, 0 }, { "kain", 5, 0 }, { "shir", 2, 1 },
};

static const int WALK_TILES[] = {
    0x18, 0x20, 0x28, 0x00, 0x08, 0x10, 0x30, 0x38, 0x40, 0x30, 0x38, 0x40,
};

/* OBJECT_LISTS: an object's art list where no level's places it */
static const int OBJECT_LISTS[][2] = {
    { 0x1D, 0 }, { 0x2B, 4 }, { 0x2D, 4 }, { 0x2C, 12 }, { 0x45, 12 },
};

/* SPRITE_THINGS */
static const char *const SPRITE_THINGS[][2] = {
    { "MotaYoungMan", "motavian_young_man" },
    { "MotaYoungWoman", "motavian_young_woman" },
    { "MotaOldMan", "motavian_old_man" },
    { "MotaChild", "motavian_child" },
    { "MotaYoungMan2", "motavian_young_man_2" },
    { "MotaYoungMan3", "motavian_young_man_3" },
    { "MotaYoungWoman2", "motavian_young_woman_2" },
    { "MotaOldMan2", "motavian_old_man_2" },
    { "MotaChild2", "motavian_child_2" },
    { "MotaRoron", "roron_mota" },
    { "Dezolian", "dezolian" },
    { "MuskCat", "musk_cat" },
    { "DezoTreasureChest", "dezolis_chest" },
    { "MotaTreasureChest", "motavia_chest" },
};

typedef struct {
    int  x, y, w, h, tile;
    bool flip_h, flip_v;
} Piece;

typedef struct {
    const Piece *pieces;
    int          count;
    const Line  *colours;
} SprFrame;

/* {tile: 64 indices}: NULL where no art is placed */
typedef struct {
    const u8 *px[POOL_TILES];
} Pool;

/* art_tiles, each label's art unpacked once */
typedef struct {
    const char *label;
    u8         *px;
    int         count;
} ArtCache;

typedef struct {
    ArtCache *art;
    int       count;
    int       cap;
} ArtCaches;

static const ArtCache *art_tiles(Extract *x, ArtCaches *ac, const char *label)
{
    for (int i = 0; i < ac->count; i++) {
        if (strcmp(ac->art[i].label, label) == 0) {
            return &ac->art[i];
        }
    }
    if (ac->count == ac->cap) {
        int cap = (ac->cap > 0) ? ac->cap * 2 : 16;
        ArtCache *more = ex_alloc(x, sizeof *more * (size_t)cap);
        if (ac->count > 0) {
            memcpy(more, ac->art, sizeof *more * (size_t)ac->count);
        }
        ac->art = more;
        ac->cap = cap;
    }
    long long at = ex_addr(x, label);
    ExTiles tiles = ex_art(x, x->map.rom + at, x->map.size - (size_t)at);
    ArtCache *a = &ac->art[ac->count++];
    a->label = label;
    a->count = tiles.count;
    a->px    = ex_alloc(x, (size_t)tiles.count * 64 + 1);
    for (int t = 0; t < tiles.count; t++) {
        for (int b = 0; b < 32; b++) {
            u8 v = tiles.data[t * 32 + b];
            a->px[t * 64 + b * 2]     = (u8)(v >> 4);
            a->px[t * 64 + b * 2 + 1] = (u8)(v & 0x0F);
        }
    }
    return a;
}

/* place_list */
static void place_list(Extract *x, ArtCaches *ac, const JsonValue *entries,
                       Pool *pool)
{
    memset(pool, 0, sizeof *pool);
    for (const JsonValue *e = (entries != NULL) ? entries->child : NULL;
         e != NULL; e = e->next) {
        const ArtCache *a = art_tiles(x, ac, json_str(e, "source", ""));
        long long tile = num(x, e, "tile");
        for (int i = 0; i < a->count; i++) {
            if (tile + i >= 0 && tile + i < POOL_TILES) {
                pool->px[tile + i] = a->px + i * 64;
            }
        }
    }
}

/* draw_frame: the pieces last first, (build 199) each pixel's entry into
 * `entries`; the count of tiles no art covers */
static int draw_frame(const SprFrame *f, const Pool *pool, int base, int ox,
                      int oy, int w, int h, u8 *rgba, u8 *entries)
{
    memset(rgba, 0, (size_t)w * (size_t)h * 4);
    memset(entries, 0, (size_t)w * (size_t)h);
    int missing = 0;
    for (int i = f->count - 1; i >= 0; i--) {
        const Piece *p = &f->pieces[i];
        int pw = p->w * 8;
        int ph = p->h * 8;
        for (int tx = 0; tx < p->w; tx++) {
            for (int ty = 0; ty < p->h; ty++) {
                int t = base + p->tile + tx * p->h + ty;
                if (t < 0 || t >= POOL_TILES || pool->px[t] == NULL) {
                    missing++;
                }
            }
        }
        for (int dy = 0; dy < ph; dy++) {
            for (int dx = 0; dx < pw; dx++) {
                int sx = p->flip_h ? pw - 1 - dx : dx;
                int sy = p->flip_v ? ph - 1 - dy : dy;
                int t = base + p->tile + (sx / 8) * p->h + sy / 8;
                if (t < 0 || t >= POOL_TILES || pool->px[t] == NULL) {
                    continue;
                }
                u8 k = pool->px[t][(sy % 8) * 8 + sx % 8];
                if (k == 0) {
                    continue;
                }
                size_t o = (size_t)(oy + p->y + dy) * (size_t)w
                         + (size_t)(ox + p->x + dx);
                u8 *q = rgba + o * 4;
                q[0] = f->colours->rgb[k][0];
                q[1] = f->colours->rgb[k][1];
                q[2] = f->colours->rgb[k][2];
                q[3] = 255;
                entries[o] = k;
            }
        }
    }
    return missing;
}

/* render_thing: a thing's frames drawn in the rectangle all of them fit
 * in, a buffer each, and the count of pieces' tiles no art covers */
typedef struct {
    int  w, h, x0, y0;
    u8 **rgba;
    u8 **entries;       /* (build 199) */
    int  missing;
} Rendered;

static Rendered render_thing(Extract *x, const char *thing,
                             const SprFrame *frames, int nframes,
                             const Pool *pool, int base)
{
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool any = false;
    for (int f = 0; f < nframes; f++) {
        for (int i = 0; i < frames[f].count; i++) {
            const Piece *p = &frames[f].pieces[i];
            int px1 = p->x + p->w * 8;
            int py1 = p->y + p->h * 8;
            x0 = (!any || p->x < x0) ? p->x : x0;
            y0 = (!any || p->y < y0) ? p->y : y0;
            x1 = (!any || px1 > x1) ? px1 : x1;
            y1 = (!any || py1 > y1) ? py1 : y1;
            any = true;
        }
    }
    if (!any) {
        ex_fail(x, "%s: no pieces", thing);
    }
    Rendered r;
    r.w  = x1 - x0;
    r.h  = y1 - y0;
    r.x0 = x0;
    r.y0 = y0;
    r.missing = 0;
    r.rgba    = ex_alloc(x, sizeof *r.rgba * (size_t)nframes);
    r.entries = ex_alloc(x, sizeof *r.entries * (size_t)nframes);
    for (int f = 0; f < nframes; f++) {
        r.rgba[f]    = ex_alloc(x, (size_t)r.w * (size_t)r.h * 4);
        r.entries[f] = ex_alloc(x, (size_t)r.w * (size_t)r.h);
        r.missing += draw_frame(&frames[f], pool, base, -x0, -y0, r.w, r.h,
                                r.rgba[f], r.entries[f]);
    }
    return r;
}

static JOut *colours_json(Extract *x, const Line *l);

static bool same_colours(const Line *a, const Line *b)
{
    return memcmp(a->rgb, b->rgb, sizeof a->rgb) == 0;
}

/* write_sprite_thing: its frames' PNGs, (build 199) each with its entry
 * map, and its description, with the sixteen colours of the line it was
 * made in, the first frame's, as `palette` (build 196 gave them for the
 * coloured things alone), and a frame made in other colours with its own;
 * the count of tiles no art covers */
static int write_sprite_thing(Ctx *c, const char *kind_dir, const char *kind,
                              const char *thing, const SprFrame *frames,
                              int nframes, const Pool *pool, int base,
                              const char *source)
{
    Extract *x = c->x;
    Rendered r = render_thing(x, thing, frames, nframes, pool, base);
    char *folder = ex_path(x, ex_path(x, c->out, kind_dir), thing);
    ex_mkdirs(x, folder);
    JOut *desc_frames = jo_obj(x);
    for (int f = 0; f < nframes; f++) {
        char *file = ex_fmt(x, "%s_%d.png", thing, f);
        write_rgba(x, ex_path(x, folder, file), r.w, r.h, r.rgba[f]);
        char *efile = ex_fmt(x, "%s_%d_entries.png", thing, f);
        write_slots(x, ex_path(x, folder, efile), r.w, r.h, r.entries[f]);
        JOut *fr = jo_obj(x);
        jo_sets(x, fr, "file", file);
        jo_sets(x, fr, "entries", efile);
        if (!same_colours(frames[f].colours, frames[0].colours)) {
            jo_set(x, fr, "palette", colours_json(x, frames[f].colours));
        }
        jo_set(x, desc_frames, ex_fmt(x, "%d", f), fr);
    }
    JOut *desc = jo_obj(x);
    jo_sets(x, desc, "thing", thing);
    jo_sets(x, desc, "kind", kind);
    jo_set(x, desc, "size", pair(x, r.w, r.h));
    jo_set(x, desc, "anchor", pair(x, -r.x0, -r.y0));
    jo_set(x, desc, "frames", desc_frames);
    jo_set(x, desc, "palette", colours_json(x, frames[0].colours));
    jo_sets(x, desc, "source", source);
    write_json(x, ex_path(x, folder, ex_fmt(x, "%s.json", thing)), desc);
    return r.missing;
}

/* A frame's pieces from the data's list of them. */
static Piece *read_pieces(Extract *x, const JsonValue *list, int *count)
{
    int n = (list != NULL) ? json_length(list) : 0;
    Piece *out = ex_alloc(x, sizeof *out * (size_t)(n + 1));
    int i = 0;
    for (const JsonValue *p = (list != NULL) ? list->child : NULL;
         p != NULL; p = p->next, i++) {
        out[i].x      = (int)json_int(p, "x", 0);
        out[i].y      = (int)json_int(p, "y", 0);
        out[i].w      = (int)json_int(p, "w", 1);
        out[i].h      = (int)json_int(p, "h", 1);
        out[i].tile   = (int)json_int(p, "tile", 0);
        out[i].flip_h = json_bool(p, "flip_h", false);
        out[i].flip_v = json_bool(p, "flip_v", false);
    }
    *count = i;
    return out;
}

static const char *sprite_thing(Extract *x, const char *name)
{
    for (size_t i = 0; i < sizeof SPRITE_THINGS / sizeof SPRITE_THINGS[0];
         i++) {
        if (strcmp(SPRITE_THINGS[i][0], name) == 0) {
            return SPRITE_THINGS[i][1];
        }
    }
    return snake_name(x, name);
}

/* ---- (build 196) the scene objects drawn in lines 2 and 3, a thing for
 * each palette they are drawn under: extract_pictures.py's COLOURED and
 * coloured_things, which say what each is. */

typedef struct {
    int         object;
    const char *art;
    int         at;
    int         palette;
} Coloured;

/* COLOURED: those the code places, no level's list */
static const Coloured COLOURED[] = {
    { 0x07, "tyler_spaceship_art", 1, 0x2A },
    { 0x44, "SpaceshipArt", 0x400, 0x3C },
    { 0x08, "EndingStarfieldUfoArt", 0x480, 0x4B },
};

#define LEVELS_MAX 256              /* past any level's number */

/* One palette an object is drawn under: the art lists of its levels (a
 * pool each), the levels' names. */
typedef struct {
    int         palette;
    int        *lists;
    int         nlists;
    Pool      **pools;
    int         npools;
    ExStr       levels;
    const char *where;
} ColourSet;

static bool rendered_same(const Rendered *a, const Rendered *b, int nframes)
{
    if (a->w != b->w || a->h != b->h) {
        return false;
    }
    for (int f = 0; f < nframes; f++) {
        if (memcmp(a->rgba[f], b->rgba[f], (size_t)a->w * (size_t)a->h * 4)
                != 0
            || memcmp(a->entries[f], b->entries[f],
                      (size_t)a->w * (size_t)a->h) != 0) {
            return false;
        }
    }
    return true;
}

/* coloured_things: the object `t`'s things, a colour set each, in the
 * order they come (the first level's first), named after their palette
 * where there are several; their "<kind>/<thing>"s into `index` under
 * the object. Returns how many. */
static int coloured_things(Ctx *c, const JsonValue *t, const char *kind_dir,
                           const char *kind, const JsonValue *levels,
                           const JsonValue *lists, const int *level_pal,
                           ArtCaches *ac, JOut *index, ExStr *notes)
{
    Extract *x = c->x;
    long long obj  = num(x, t, "object");
    long long tile = num(x, t, "tile");
    int line = (int)num(x, t, "palette_line");
    const char *name = json_str(t, "name", "");

    const JsonValue *fr  = json_get(t, "frames");
    const JsonValue *alt = json_get(t, "alt_frames");
    int nfr  = (fr != NULL) ? json_length(fr) : 0;
    int nalt = (alt != NULL) ? json_length(alt) : 0;
    SprFrame *frames = ex_alloc(x, sizeof *frames * (size_t)(nfr + nalt + 1));
    int nframes = 0;
    for (const JsonValue *l = (fr != NULL) ? fr->child : NULL; l != NULL;
         l = l->next, nframes++) {
        frames[nframes].pieces = read_pieces(x, l, &frames[nframes].count);
    }
    for (const JsonValue *l = (alt != NULL) ? alt->child : NULL; l != NULL;
         l = l->next, nframes++) {
        frames[nframes].pieces = read_pieces(x, l, &frames[nframes].count);
    }

    int nlevels = (levels != NULL) ? json_length(levels) : 0;
    ColourSet *sets = ex_alloc(x, sizeof *sets * (size_t)(nlevels + 1));
    memset(sets, 0, sizeof *sets * (size_t)(nlevels + 1));
    int nsets = 0;
    const Coloured *code = NULL;
    for (size_t i = 0; i < sizeof COLOURED / sizeof COLOURED[0]; i++) {
        if (COLOURED[i].object == obj) {
            code = &COLOURED[i];
        }
    }
    if (code != NULL) {
        ColourSet *s = &sets[nsets++];
        const ExSheet *sheet = ex_sheet(c->art, code->art);
        s->palette = code->palette;
        s->pools   = ex_alloc(x, sizeof *s->pools);
        s->pools[0] = ex_alloc(x, sizeof (Pool));
        memset(s->pools[0], 0, sizeof (Pool));
        for (int i = 0; i < sheet->count && code->at + i < POOL_TILES; i++) {
            s->pools[0]->px[code->at + i] = sheet->px + i * 64;
        }
        s->npools = 1;
        s->where  = ex_fmt(x, "%s at tile 0x%x", code->art, code->at);
    } else {
        for (const JsonValue *lv = (levels != NULL) ? levels->child : NULL;
             lv != NULL; lv = lv->next) {
            const JsonValue *objs = json_get(lv, "objects");
            bool here = false;
            for (const JsonValue *o = (objs != NULL) ? objs->child : NULL;
                 o != NULL; o = o->next) {
                here = here || num(x, o, "object") == obj;
            }
            if (!here) {
                continue;
            }
            long long at = num(x, lv, "level");
            int pal = (at >= 0 && at < LEVELS_MAX) ? level_pal[at] : -1;
            if (pal < 0) {
                problem(c, ex_fmt(x, "%s: level %lld has no palette", name,
                                  at));
                continue;
            }
            ColourSet *s = NULL;
            for (int i = 0; i < nsets; i++) {
                if (sets[i].palette == pal) {
                    s = &sets[i];
                }
            }
            if (s == NULL) {
                s = &sets[nsets++];
                s->palette = pal;
                s->lists   = ex_alloc(x, sizeof *s->lists
                                         * (size_t)(nlevels + 1));
                ex_str_init(x, &s->levels);
            }
            int lst = (int)num(x, lv, "art_list");
            bool listed = false;
            for (int i = 0; i < s->nlists; i++) {
                listed = listed || s->lists[i] == lst;
            }
            if (!listed) {
                s->lists[s->nlists++] = lst;
            }
            ex_str_addf(&s->levels, "%s%s", (s->levels.len > 0) ? ", " : "",
                        json_str(lv, "name", ""));
        }
        for (int i = 0; i < nsets; i++) {
            ColourSet *s = &sets[i];
            s->pools = ex_alloc(x, sizeof *s->pools * (size_t)s->nlists);
            for (int k = 0; k < s->nlists; k++) {
                s->pools[k] = ex_alloc(x, sizeof (Pool));
                place_list(x, ac, json_at(lists, s->lists[k]), s->pools[k]);
            }
            s->npools = s->nlists;
            s->where  = ex_fmt(x, "art list %d (%s)", s->lists[0],
                               s->levels.buf);
        }
    }
    if (nsets == 0) {
        problem(c, ex_fmt(x, "%s: no level and no COLOURED entry places it",
                          name));
        return 0;
    }

    const char *base = sprite_thing(x, name);
    JOut *paths = jo_arr(x);
    int made = 0;
    for (int i = 0; i < nsets; i++) {
        const ColourSet *s = &sets[i];
        Line colours = palette(x, c->assets, c->ptrs, s->palette, line);
        bool full = true;
        for (int k = 0; k < 16; k++) {
            full = full && colours.have[k];
        }
        if (!full) {
            problem(c, ex_fmt(x, "%s: PalettePtrs %d does not fill line %d",
                              name, s->palette, line));
            continue;
        }
        for (int f = 0; f < nframes; f++) {
            frames[f].colours = &colours;
        }
        Rendered first = render_thing(x, name, frames, nframes, s->pools[0],
                                      (int)tile);
        for (int k = 1; k < s->npools; k++) {
            Rendered other = render_thing(x, name, frames, nframes,
                                          s->pools[k], (int)tile);
            if (!rendered_same(&first, &other, nframes)) {
                problem(c, ex_fmt(x, "%s: the levels under PalettePtrs %d "
                                     "draw it from other art", name,
                                  s->palette));
            }
        }
        const char *thing = base;
        if (nsets > 1) {
            const char *pn = colours.name;
            if (strncmp(pn, "level_", 6) == 0) {
                pn += 6;
            }
            thing = ex_fmt(x, "%s_%s", base, pn);
        }
        int missing = write_sprite_thing(
            c, kind_dir, kind, thing, frames, nframes, s->pools[0], (int)tile,
            ex_fmt(x, "ObjID_%s (0x%llx), %s from tile 0x%llx, line %d of "
                      "PalettePtrs %d (%s)", name, obj, s->where, tile, line,
                   s->palette, colours.name));
        if (missing > 0) {
            ex_str_addf(notes, "%s: %d tiles no art covers\n", thing,
                        missing);
        }
        jo_add(paths, jo_str(x, ex_fmt(x, "%s/%s", kind_dir, thing)));
        made++;
    }
    if (made > 0) {
        jo_set(x, index, ex_fmt(x, "%lld", obj), paths);
    }
    return made;
}

/* ---- (build 197) the monsters: extract_pictures.py's monster_pictures,
 * which says what each is -- a picture set an enemy, a picture a frame of
 * its map, each cut to its cells or pieces with its own size and anchor,
 * in the enemy's colours (and Mother Brain's next line's). */

#define BATTLE_PALETTE 0x2F
#define ENEMY_LINE     2
#define ENEMY_TILE     0x4000
#define ENEMY_ART_AT   1

typedef struct {
    int x, y, w, h, tile;
} MonsterPiece;

/* monster_thing */
static const char *monster_thing(Extract *x, const char *label)
{
    const char *name = (strncmp(label, "Enemy_", 6) == 0) ? label + 6
                                                          : label;
    if (strcmp(name, "DarkFrce") == 0) {
        return "dark_force";
    }
    if (strcmp(name, "Mombrain") == 0) {
        return "mother_brain";
    }
    return snake_name(x, name);
}

/* map_frame_pieces: a block's non-zero cells as 1x1 pieces, or the
 * frame's pieces, in the frame's order; (build 198) a frame that is a
 * bare list of pieces (the party's maps) is its pieces */
static MonsterPiece *map_frame_pieces(Extract *x, const JsonValue *frame,
                                      int *count)
{
    const JsonValue *cells = json_get(frame, "cells");
    int n = 0;
    MonsterPiece *out;
    if (cells != NULL) {
        int fx = (int)num(x, frame, "x");
        int fy = (int)num(x, frame, "y");
        int cap = 1;
        for (const JsonValue *row = cells->child; row != NULL;
             row = row->next) {
            cap += json_length(row);
        }
        out = ex_alloc(x, sizeof *out * (size_t)cap);
        int r = 0;
        for (const JsonValue *row = cells->child; row != NULL;
             row = row->next, r++) {
            int col = 0;
            for (const JsonValue *w = row->child; w != NULL;
                 w = w->next, col++) {
                int word = (int)w->number;
                if (word == 0) {
                    continue;
                }
                out[n].x    = fx + col * 8;
                out[n].y    = fy + r * 8;
                out[n].w    = 1;
                out[n].h    = 1;
                out[n].tile = word;
                n++;
            }
        }
    } else {
        const JsonValue *list = (frame->type == JSON_ARRAY)
                              ? frame : json_get(frame, "pieces");
        out = ex_alloc(x, sizeof *out * (size_t)((list != NULL)
                                                 ? json_length(list) + 1 : 1));
        for (const JsonValue *p = (list != NULL) ? list->child : NULL;
             p != NULL; p = p->next) {
            int size = (int)num(x, p, "size");
            out[n].x    = (int)num(x, p, "x");
            out[n].y    = (int)num(x, p, "y");
            out[n].w    = ((size >> 2) & 3) + 1;
            out[n].h    = (size & 3) + 1;
            out[n].tile = (int)num(x, p, "tile");
            n++;
        }
    }
    *count = n;
    return out;
}

typedef struct {
    int  w, h, ax, ay;
    u8  *rgba;
    u8  *entries;       /* (build 199) each pixel's entry, 0 where none */
    int  missing;
    int  used;          /* the lines drawn in, a bit each */
} MonsterFrame;

/* draw_map_frame (build 198; draw_monster_frame until then): each
 * piece's tile word the map's plus `word_base`, its tile the one `pool`
 * holds at that number; `lines[line]` the colours of a line, NULL for one
 * the thing has none for */
static MonsterFrame draw_map_frame(Extract *x, const MonsterPiece *pc,
                                   int count, const Pool *pool, int word_base,
                                   const Line *const lines[4])
{
    int x0 = pc[0].x, y0 = pc[0].y;
    int x1 = pc[0].x + pc[0].w * 8, y1 = pc[0].y + pc[0].h * 8;
    for (int i = 1; i < count; i++) {
        x0 = (pc[i].x < x0) ? pc[i].x : x0;
        y0 = (pc[i].y < y0) ? pc[i].y : y0;
        x1 = (pc[i].x + pc[i].w * 8 > x1) ? pc[i].x + pc[i].w * 8 : x1;
        y1 = (pc[i].y + pc[i].h * 8 > y1) ? pc[i].y + pc[i].h * 8 : y1;
    }
    MonsterFrame f;
    f.w       = x1 - x0;
    f.h       = y1 - y0;
    f.ax      = -x0;
    f.ay      = -y0;
    f.missing = 0;
    f.used    = 0;
    f.rgba    = ex_alloc(x, (size_t)f.w * (size_t)f.h * 4);
    memset(f.rgba, 0, (size_t)f.w * (size_t)f.h * 4);
    f.entries = ex_alloc(x, (size_t)f.w * (size_t)f.h);
    memset(f.entries, 0, (size_t)f.w * (size_t)f.h);
    for (int i = count - 1; i >= 0; i--) {
        const MonsterPiece *p = &pc[i];
        int word   = (p->tile + word_base) & 0xFFFF;
        int line   = (word >> 13) & 3;
        bool fh    = ((word >> 11) & 1) != 0;
        bool fv    = ((word >> 12) & 1) != 0;
        int first  = word & 0x7FF;
        int pw     = p->w * 8;
        int ph     = p->h * 8;
        const Line *colours = lines[line];
        f.used |= 1 << line;
        for (int tx = 0; tx < p->w; tx++) {
            for (int ty = 0; ty < p->h; ty++) {
                int t = first + tx * p->h + ty;
                if (t >= POOL_TILES || pool->px[t] == NULL) {
                    f.missing++;
                }
            }
        }
        if (colours == NULL) {
            continue;
        }
        for (int dy = 0; dy < ph; dy++) {
            for (int dx = 0; dx < pw; dx++) {
                int sx = fh ? pw - 1 - dx : dx;
                int sy = fv ? ph - 1 - dy : dy;
                int t = first + (sx / 8) * p->h + sy / 8;
                if (t >= POOL_TILES || pool->px[t] == NULL) {
                    continue;
                }
                u8 k = pool->px[t][(sy % 8) * 8 + sx % 8];
                if (k == 0) {
                    continue;
                }
                size_t o = (size_t)(p->y - y0 + dy) * (size_t)f.w
                         + (size_t)(p->x - x0 + dx);
                u8 *q = f.rgba + o * 4;
                q[0] = colours->rgb[k][0];
                q[1] = colours->rgb[k][1];
                q[2] = colours->rgb[k][2];
                q[3] = 255;
                f.entries[o] = k;
            }
        }
    }
    return f;
}

static JOut *colours_json(Extract *x, const Line *l)
{
    JOut *a = jo_arr(x);
    for (int k = 0; k < 16; k++) {
        jo_add(a, jo_str(x, ex_fmt(x, "#%02x%02x%02x", l->rgb[k][0],
                                   l->rgb[k][1], l->rgb[k][2])));
    }
    return a;
}

/* (build 198; build 197's monster_pictures until then) A map's frames,
 * each drawn with draw_map_frame: `drawn[n]` whether frame n draws (one
 * that draws nothing is a problem), the count of tiles no art covers and
 * the lines drawn in, a bit each. */
typedef struct {
    MonsterFrame *frame;
    bool         *drawn;
    int           count;
    int           missing;
    int           used;
} MapThing;

/* draw_map_thing */
static MapThing draw_map_thing(Ctx *c, const char *thing,
                               const JsonValue *frames, const Pool *pool,
                               const Line *const lines[4], int word_base)
{
    Extract *x = c->x;
    MapThing m;
    memset(&m, 0, sizeof m);
    int n = (frames != NULL) ? json_length(frames) : 0;
    m.frame = ex_alloc(x, sizeof *m.frame * (size_t)(n + 1));
    m.drawn = ex_alloc(x, sizeof *m.drawn * (size_t)(n + 1));
    for (const JsonValue *fr = (frames != NULL) ? frames->child : NULL;
         fr != NULL; fr = fr->next, m.count++) {
        int count = 0;
        MonsterPiece *pc = map_frame_pieces(x, fr, &count);
        m.drawn[m.count] = count > 0;
        if (count == 0) {
            problem(c, ex_fmt(x, "%s: frame %d draws nothing", thing,
                              m.count));
            continue;
        }
        m.frame[m.count] = draw_map_frame(x, pc, count, pool, word_base,
                                          lines);
        m.missing += m.frame[m.count].missing;
        m.used    |= m.frame[m.count].used;
    }
    return m;
}

/* The same frames drawn the same (draw_map_thing's), for effect_pictures'
 * check that every art under a map draws it alike. */
static bool map_things_same(const MapThing *a, const MapThing *b)
{
    if (a->count != b->count) {
        return false;
    }
    for (int i = 0; i < a->count; i++) {
        const MonsterFrame *p = &a->frame[i];
        const MonsterFrame *q = &b->frame[i];
        if (a->drawn[i] != b->drawn[i]) {
            return false;
        }
        if (a->drawn[i]
            && (p->w != q->w || p->h != q->h || p->ax != q->ax
                || p->ay != q->ay
                || memcmp(p->rgba, q->rgba, (size_t)p->w * (size_t)p->h * 4)
                       != 0
                || memcmp(p->entries, q->entries, (size_t)p->w * (size_t)p->h)
                       != 0)) {
            return false;
        }
    }
    return true;
}

/* write_map_thing (build 198; build 197's monster_pictures until then):
 * the frames as PNGs and the description -- `size` and `anchor` the
 * rectangle every frame fits in at its anchor, `palette` the colours they
 * were made in, `next` (when not NULL) as `palette_next`, then `source` */
static void write_map_thing(Ctx *c, const char *folder, const char *thing,
                            const char *kind, const MapThing *m,
                            const Line *colours, const Line *next,
                            const char *source)
{
    Extract *x = c->x;
    ex_mkdirs(x, folder);
    JOut *desc_frames = jo_obj(x);
    int bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;
    bool any = false;
    for (int number = 0; number < m->count; number++) {
        if (!m->drawn[number]) {
            continue;
        }
        const MonsterFrame *f = &m->frame[number];
        char *file = ex_fmt(x, "%s_%d.png", thing, number);
        write_rgba(x, ex_path(x, folder, file), f->w, f->h, f->rgba);
        char *efile = ex_fmt(x, "%s_%d_entries.png", thing, number);
        write_slots(x, ex_path(x, folder, efile), f->w, f->h, f->entries);
        JOut *o = jo_obj(x);
        jo_sets(x, o, "file", file);
        jo_sets(x, o, "entries", efile);      /* (build 199) */
        jo_set(x, o, "size", pair(x, f->w, f->h));
        jo_set(x, o, "anchor", pair(x, f->ax, f->ay));
        jo_set(x, desc_frames, ex_fmt(x, "%d", number), o);
        bx0 = (!any || -f->ax < bx0) ? -f->ax : bx0;
        by0 = (!any || -f->ay < by0) ? -f->ay : by0;
        bx1 = (!any || f->w - f->ax > bx1) ? f->w - f->ax : bx1;
        by1 = (!any || f->h - f->ay > by1) ? f->h - f->ay : by1;
        any = true;
    }
    if (!any) {
        ex_fail(x, "%s: no frames", thing);
    }
    JOut *desc = jo_obj(x);
    jo_sets(x, desc, "thing", thing);
    jo_sets(x, desc, "kind", kind);
    jo_set(x, desc, "size", pair(x, bx1 - bx0, by1 - by0));
    jo_set(x, desc, "anchor", pair(x, -bx0, -by0));
    jo_set(x, desc, "frames", desc_frames);
    jo_set(x, desc, "palette", colours_json(x, colours));
    if (next != NULL) {
        jo_set(x, desc, "palette_next", colours_json(x, next));
    }
    jo_sets(x, desc, "source", source);
    write_json(x, ex_path(x, folder, ex_fmt(x, "%s.json", thing)), desc);
}

/* `used`'s lines but `want`'s, as Python prints a sorted list: "0, 1" */
static const char *other_lines(Extract *x, int used, int want)
{
    ExStr ls;
    ex_str_init(x, &ls);
    for (int l = 0; l < 4; l++) {
        if ((used & (1 << l)) != 0 && (want & (1 << l)) == 0) {
            ex_str_addf(&ls, "%s%d", (ls.len > 0) ? ", " : "", l);
        }
    }
    return (ls.buf != NULL) ? ls.buf : "";
}

/* art_pool: sheet `name`'s own tiles (not the grid's padding) placed in
 * `pool` from tile `at` */
static void art_pool(Ctx *c, const char *name, int at, Pool *pool)
{
    const ExSheet *sh = ex_sheet(c->art, name);
    for (int i = 0; i < sh->tiles && at + i < POOL_TILES; i++) {
        pool->px[at + i] = sh->px + (size_t)i * 64;
    }
}

/* monster_pictures: the index (enemy id -> "monsters/<thing>") */
static JOut *monster_pictures(Ctx *c, ExStr *notes, int *things)
{
    Extract *x = c->x;
    const JsonValue *battle = ex_read_json(x, ex_path(x, c->assets,
                                                      "data/battle.json"));
    const JsonValue *maps = json_get(battle, "maps");
    const JsonValue *enemies = json_get(battle, "enemies");
    Line line2 = palette(x, c->assets, c->ptrs, BATTLE_PALETTE, ENEMY_LINE);
    Line line3 = palette(x, c->assets, c->ptrs, BATTLE_PALETTE,
                         ENEMY_LINE + 1);
    const char *pal_name = ex_fmt(x, "PalettePtrs 0x%x (%s)", BATTLE_PALETTE,
                                  line2.name);
    char *dir = ex_path(x, c->out, "monsters");
    JOut *index = jo_obj(x);
    int n_enemies = (enemies != NULL) ? json_length(enemies) : 0;
    const char **names = ex_alloc(x, sizeof *names * (size_t)(n_enemies + 1));
    int n_names = 0;
    *things = 0;
    for (const JsonValue *e = (enemies != NULL) ? enemies->child : NULL;
         e != NULL; e = e->next) {
        const char *label = json_str(e, "label", "");
        const char *thing = monster_thing(x, label);
        bool twice = false;
        for (int i = 0; i < n_names; i++) {
            twice = twice || strcmp(names[i], thing) == 0;
        }
        if (twice) {
            problem(c, ex_fmt(x, "%s: a second enemy named %s", label, thing));
            continue;
        }
        names[n_names++] = thing;

        Line colours = line2;
        const JsonValue *pal = json_get(e, "palette");
        int k = 1;
        for (const JsonValue *w = (pal != NULL) ? pal->child : NULL;
             w != NULL && k < 16; w = w->next, k++) {
            const char *s = (w->type == JSON_STRING) ? w->string : "0";
            ex_cram_rgb((u16)strtol(s, NULL, 16), colours.rgb[k]);
            colours.have[k] = true;
        }
        const Line *lines[4] = { NULL, NULL, &colours, &line3 };
        Pool *pool = ex_alloc(x, sizeof *pool);
        memset(pool, 0, sizeof *pool);
        const ExSheet *art = ex_sheet(c->art, json_str(e, "art_file", ""));
        for (int i = 0; i < art->count && ENEMY_ART_AT + i < POOL_TILES; i++) {
            pool->px[ENEMY_ART_AT + i] = art->px + (size_t)i * 64;
        }
        const char *map = json_str(e, "map", "");
        MapThing m = draw_map_thing(c, thing, json_get(maps, map), pool, lines,
                                    ENEMY_TILE);
        int missing = m.missing;
        int used = m.used;
        if ((used & ~((1 << ENEMY_LINE) | (1 << (ENEMY_LINE + 1)))) != 0) {
            problem(c, ex_fmt(x, "%s: a frame in line [%s]", thing,
                              other_lines(x, used, (1 << ENEMY_LINE)
                                                   | (1 << (ENEMY_LINE + 1)))));
        }
        bool next = (used & (1 << (ENEMY_LINE + 1))) != 0;
        write_map_thing(c, ex_path(x, dir, thing), thing, "monster", &m,
                        &colours, next ? &line3 : NULL,
                        ex_fmt(x, "%s (%lld): %s over %s at tile %d, its "
                                  "fifteen colours in line %d of %s%s", label,
                               num(x, e, "id"), map, json_str(e, "art", ""),
                               ENEMY_ART_AT, ENEMY_LINE, pal_name,
                               next ? ex_fmt(x, ", the frames with $2000 in "
                                                "line %d", ENEMY_LINE + 1)
                                    : ""));
        if (missing > 0) {
            ex_str_addf(notes, "%s: %d tiles no art covers\n", thing,
                        missing);
        }
        jo_sets(x, index, ex_fmt(x, "%lld", num(x, e, "id")),
                ex_fmt(x, "monsters/%s", thing));
        (*things)++;
    }
    return index;
}

/* ---- (build 198) the party's battle poses and the weapons' and
 * techniques' effects: extract_pictures.py's battle_party_pictures and
 * effect_pictures, which say what each is -- a picture a frame of the
 * object's map, each cut to its own rectangle, as the monsters. */

#define LINE_SHIFT  13          /* a tile word's line, bits 13-14 */
#define EFFECT_TILE 0x400       /* $8000: the effects' art and tile word */
#define LINES_MAX   4

/* EFFECT_THINGS */
static const char *const EFFECT_THINGS[][2] = {
    { "WeaponBar", "steel_bar" },
    { "WeaponPulse", "pulse_cannon" },
    { "WpnBowGun", "bowgun" },
    { "WpnLacSword", "laco_sword" },
    { "WpnLaserSwd", "laser_sword" },
};

/* effect_thing */
static const char *effect_thing(Extract *x, const char *label)
{
    const char *name = (strncmp(label, "Map_", 4) == 0) ? label + 4 : label;
    for (size_t i = 0; i < sizeof EFFECT_THINGS / sizeof EFFECT_THINGS[0];
         i++) {
        if (strcmp(EFFECT_THINGS[i][0], name) == 0) {
            return EFFECT_THINGS[i][1];
        }
    }
    static const char *const FRONT[] = { "Tech", "Weapon", "Wpn" };
    for (size_t i = 0; i < sizeof FRONT / sizeof FRONT[0]; i++) {
        size_t n = strlen(FRONT[i]);
        if (strncmp(name, FRONT[i], n) == 0) {
            name += n;
            break;
        }
    }
    return snake_name(x, name);
}

/* battle_party_pictures: the index (character id ->
 * "battle_party/<character>") */
static JOut *battle_party_pictures(Ctx *c, ExStr *notes, int *things)
{
    Extract *x = c->x;
    const JsonValue *battle = ex_read_json(x, ex_path(x, c->assets,
                                                      "data/battle.json"));
    const JsonValue *chars = json_get(battle, "char_sprites");
    const JsonValue *sprites = json_get(battle, "sprites");
    char *dir = ex_path(x, c->out, "battle_party");
    int nparty = (int)(sizeof PARTY / sizeof PARTY[0]);
    JOut *index = jo_arr(x);
    *things = 0;
    int ch = 0;
    for (const JsonValue *cs = (chars != NULL) ? chars->child : NULL;
         cs != NULL; cs = cs->next, ch++) {
        if (ch >= nparty) {
            ex_fail(x, "battle.json: more char_sprites than the party");
        }
        const char *name = PARTY[ch].name;
        int line = (int)num(x, cs, "palette_line") & 3;
        Line colours = palette(x, c->assets, c->ptrs, BATTLE_PALETTE, line);
        const char *pal_name = ex_fmt(x, "PalettePtrs 0x%x (%s)",
                                      BATTLE_PALETTE, colours.name);
        const char *art = json_str(cs, "art", "");
        const char *map = json_str(cs, "map", "");
        Pool *pool = ex_alloc(x, sizeof *pool);
        memset(pool, 0, sizeof *pool);
        art_pool(c, snake_name(x, art), 0, pool);
        const Line *lines[LINES_MAX] = { NULL, NULL, NULL, NULL };
        lines[line] = &colours;
        MapThing m = draw_map_thing(c, name, json_get(sprites, map), pool,
                                    lines, line << LINE_SHIFT);
        if ((m.used & ~(1 << line)) != 0) {
            problem(c, ex_fmt(x, "%s: a frame in line [%s]", name,
                              other_lines(x, m.used, 1 << line)));
        }
        write_map_thing(c, ex_path(x, dir, name), name, "battle_party", &m,
                        &colours, NULL,
                        ex_fmt(x, "%s over %s at the party position's tile "
                                  "($200 + $80 n), line %d of %s", map, art,
                               line, pal_name));
        if (m.missing > 0) {
            ex_str_addf(notes, "%s: %d tiles no art covers\n", name,
                        m.missing);
        }
        jo_add(index, jo_str(x, ex_fmt(x, "battle_party/%s", name)));
        (*things)++;
    }
    return index;
}

/* effect_pictures: the index (effect map -> ["effects/<thing>", ...], a
 * thing a line it is drawn in) */
typedef struct {
    const char *map;
    int        *art[LINES_MAX];     /* the art indexes, in first use's order */
    int         arts[LINES_MAX];
} EffectUse;

static JOut *effect_pictures(Ctx *c, ExStr *notes, int *things)
{
    Extract *x = c->x;
    const JsonValue *battle = ex_read_json(x, ex_path(x, c->assets,
                                                      "data/battle.json"));
    const JsonValue *arts = json_get(battle, "effect_art");
    const JsonValue *maps = json_get(battle, "effect_maps");
    int nprops = 0;
    static const char *const KINDS[] = { "weapon_props", "tech_props" };
    for (int k = 0; k < 2; k++) {
        const JsonValue *props = json_get(battle, KINDS[k]);
        nprops += (props != NULL) ? json_length(props) : 0;
    }
    /* uses: map -> {line: [art index, ...]} */
    EffectUse *uses = ex_alloc(x, sizeof *uses * (size_t)(2 * nprops + 1));
    int nuses = 0;
    for (int k = 0; k < 2; k++) {
        const JsonValue *props = json_get(battle, KINDS[k]);
        for (const JsonValue *p = (props != NULL) ? props->child : NULL;
             p != NULL; p = p->next) {
            static const char *const KEY[2][2] = {
                { "map", "pal" }, { "map2", "pal2" },
            };
            for (int w = 0; w < 2; w++) {
                const char *map = json_str(p, KEY[w][0], NULL);
                if (map == NULL) {
                    continue;
                }
                int line = (int)num(x, p, KEY[w][1]);
                int art = (int)num(x, p, "art");
                if (line < 0 || line >= LINES_MAX) {
                    ex_fail(x, "battle.json: a palette line %d", line);
                }
                EffectUse *u = NULL;
                for (int i = 0; i < nuses && u == NULL; i++) {
                    u = (strcmp(uses[i].map, map) == 0) ? &uses[i] : NULL;
                }
                if (u == NULL) {
                    u = &uses[nuses++];
                    memset(u, 0, sizeof *u);
                    u->map = map;
                }
                if (u->art[line] == NULL) {
                    u->art[line] = ex_alloc(x, sizeof *u->art[line]
                                               * (size_t)(nprops + 1));
                }
                bool had = false;
                for (int i = 0; i < u->arts[line]; i++) {
                    had = had || u->art[line][i] == art;
                }
                if (!had) {
                    u->art[line][u->arts[line]++] = art;
                }
            }
        }
    }
    char *dir = ex_path(x, c->out, "effects");
    JOut *index = jo_obj(x);
    int nmaps = (maps != NULL) ? json_length(maps) : 0;
    const char **names = ex_alloc(x, sizeof *names
                                     * (size_t)(LINES_MAX * nmaps + 1));
    int n_names = 0;
    *things = 0;
    for (const JsonValue *mp = (maps != NULL) ? maps->child : NULL;
         mp != NULL; mp = mp->next) {
        const char *label = mp->key;
        const EffectUse *u = NULL;
        for (int i = 0; i < nuses && u == NULL; i++) {
            u = (strcmp(uses[i].map, label) == 0) ? &uses[i] : NULL;
        }
        if (u == NULL) {
            problem(c, ex_fmt(x, "%s: no weapon or technique draws it",
                              label));
            continue;
        }
        const char *base = effect_thing(x, label);
        int nlines = 0;
        for (int l = 0; l < LINES_MAX; l++) {
            nlines += (u->arts[l] > 0) ? 1 : 0;
        }
        JOut *made = jo_arr(x);
        for (int line = 0; line < LINES_MAX; line++) {
            if (u->arts[line] == 0) {
                continue;
            }
            Line colours = palette(x, c->assets, c->ptrs, BATTLE_PALETTE,
                                   line);
            const char *pal_name = ex_fmt(x, "PalettePtrs 0x%x (%s)",
                                          BATTLE_PALETTE, colours.name);
            const char *thing = (nlines == 1)
                              ? base : ex_fmt(x, "%s_line_%d", base, line);
            bool twice = false;
            for (int i = 0; i < n_names; i++) {
                twice = twice || strcmp(names[i], thing) == 0;
            }
            if (twice) {
                problem(c, ex_fmt(x, "%s: a second effect named %s", label,
                                  thing));
                continue;
            }
            names[n_names++] = thing;
            const Line *lines[LINES_MAX] = { NULL, NULL, NULL, NULL };
            lines[line] = &colours;
            MapThing first;
            memset(&first, 0, sizeof first);
            ExStr over;
            ex_str_init(x, &over);
            for (int i = 0; i < u->arts[line]; i++) {
                int n = u->art[line][i];
                const JsonValue *ea = json_at(arts, n);
                if (ea == NULL) {
                    ex_fail(x, "%s: no effect_art %d", label, n);
                }
                const JsonValue *parts = json_get(ea, "parts");
                Pool *pool = ex_alloc(x, sizeof *pool);
                memset(pool, 0, sizeof *pool);
                for (const JsonValue *pt = (parts != NULL) ? parts->child
                                                           : NULL;
                     pt != NULL; pt = pt->next) {
                    art_pool(c, json_str(pt, "file", ""),
                             (int)(num(x, pt, "vram") / 0x20), pool);
                }
                MapThing m = draw_map_thing(c, thing, mp, pool, lines,
                                            EFFECT_TILE + (line << LINE_SHIFT));
                if (i == 0) {
                    first = m;
                } else if (!map_things_same(&m, &first)) {
                    problem(c, ex_fmt(x, "%s: %s draws it otherwise than %s",
                                      thing, json_str(ea, "label", ""),
                                      json_str(json_at(arts, u->art[line][0]),
                                               "label", "")));
                }
                ex_str_addf(&over, "%s%s", (i > 0) ? ", " : "",
                            json_str(ea, "label", ""));
            }
            if ((first.used & ~(1 << line)) != 0) {
                problem(c, ex_fmt(x, "%s: a frame in line [%s]", thing,
                                  other_lines(x, first.used, 1 << line)));
            }
            write_map_thing(c, ex_path(x, dir, thing), thing, "effect",
                            &first, &colours, NULL,
                            ex_fmt(x, "%s over %s (WeaponTechArtPtrs: the "
                                      "art at tiles $400 and $480), line %d "
                                      "of %s", label, over.buf, line,
                                   pal_name));
            if (first.missing > 0) {
                ex_str_addf(notes, "%s: %d tiles no art covers\n", thing,
                            first.missing);
            }
            jo_add(made, jo_str(x, ex_fmt(x, "effects/%s", thing)));
            (*things)++;
        }
        jo_set(x, index, label, made);
    }
    return index;
}

/* sprite_pictures: how many things; `notes` the things some of whose
 * pieces name tiles no art covers; (build 197) `monsters`, the enemies'
 * index, into sprites.json under "monsters"; (build 198) `poses` and
 * `effects`, the party's battle poses' and the effects', under
 * "battle_party" and "effects" */
static int sprite_pictures(Ctx *c, ExStr *notes, JOut *monsters, JOut *poses,
                           JOut *effects)
{
    Extract *x = c->x;
    Line common[2];
    common[0] = palette(x, c->assets, c->ptrs, FIELD_COMMON, 0);
    common[1] = palette(x, c->assets, c->ptrs, FIELD_COMMON, 1);
    const char *field = ex_fmt(x, "PalettePtrs %d (field_common)",
                               FIELD_COMMON);
    int nparty = (int)(sizeof PARTY / sizeof PARTY[0]);
    int nwalk  = (int)(sizeof WALK_TILES / sizeof WALK_TILES[0]);

    const ExSheet *walk = ex_sheet(c->art, "CharWalkArt");
    Pool *pool = ex_alloc(x, sizeof *pool);
    memset(pool, 0, sizeof *pool);
    for (int i = 0; i < walk->count && i < POOL_TILES; i++) {
        pool->px[i] = walk->px + i * 64;
    }
    JOut *party = jo_arr(x);
    for (int m = 0; m < nparty; m++) {
        SprFrame *frames = ex_alloc(x, sizeof *frames * (size_t)nwalk);
        for (int f = 0; f < nwalk; f++) {
            Piece *p = ex_alloc(x, sizeof *p);
            p->x      = -8;
            p->y      = -32;
            p->w      = 2;
            p->h      = 4;
            p->tile   = PARTY[m].art * WALK_ART_TILES + WALK_TILES[f];
            p->flip_h = f >= WALK_FLIPPED_FROM;
            p->flip_v = false;
            frames[f].pieces  = p;
            frames[f].count   = 1;
            frames[f].colours = &common[PARTY[m].line];
        }
        int base = PARTY[m].art * WALK_ART_TILES;
        if (write_sprite_thing(c, "party", "party", PARTY[m].name, frames,
                               nwalk, pool, 0,
                               ex_fmt(x, "CharWalkArt tiles 0x%x+%d, line %d "
                                         "of %s", base, WALK_ART_TILES,
                                      PARTY[m].line, field)) > 0) {
            problem(c, ex_fmt(x, "%s: tiles past CharWalkArt",
                              PARTY[m].name));
        }
        jo_add(party, jo_str(x, PARTY[m].name));
    }

    const JsonValue *sprites = ex_read_json(x, ex_path(x, c->assets,
                                                       "data/level_sprites.json"));
    const JsonValue *lists = json_get(sprites, "art_lists");
    const JsonValue *levels = json_get(sprites, "levels");
    ArtCaches ac;
    memset(&ac, 0, sizeof ac);

    /* first_list: the art list of the first level an object stands in */

    int first_list[OBJECTS_MAX];
    for (int i = 0; i < OBJECTS_MAX; i++) {
        first_list[i] = -1;
    }
    for (const JsonValue *lv = (levels != NULL) ? levels->child : NULL;
         lv != NULL; lv = lv->next) {
        const JsonValue *objs = json_get(lv, "objects");
        for (const JsonValue *o = (objs != NULL) ? objs->child : NULL;
             o != NULL; o = o->next) {
            long long id = num(x, o, "object");
            if (id >= 0 && id < OBJECTS_MAX && first_list[id] < 0) {
                first_list[id] = (int)num(x, lv, "art_list");
            }
        }
    }

    /* The ring: frame line * 2 + flipped, the back row and the front. */
    SprFrame ring[4];
    for (int line = 0; line < 2; line++) {
        for (int flip = 0; flip < 2; flip++) {
            Piece *p = ex_alloc(x, sizeof *p * 2);
            p[0] = (Piece){ -8, -24, 2, 1, 0, flip != 0, false };
            p[1] = (Piece){ -8, -16, 2, 1, 2, flip != 0, false };
            ring[line * 2 + flip].pieces  = p;
            ring[line * 2 + flip].count   = 2;
            ring[line * 2 + flip].colours = &common[line];
        }
    }
    place_list(x, &ac, json_at(lists, RING_LIST), pool);
    if (write_sprite_thing(c, "objects", "object", "gaira_ring", ring, 4,
                           pool, RING_TILE,
                           ex_fmt(x, "art list %d at tile 0x%x, lines 0 and "
                                     "1 of %s: frame line * 2 + flipped",
                                  RING_LIST, RING_TILE, field)) > 0) {
        problem(c, "gaira_ring: tiles no art covers");
    }

    JOut *index = jo_obj(x);
    int things = nparty + 1;
    struct {
        const char      *dir;
        const char      *kind;
        const JsonValue *types;
    } groups[3] = {
        { "people", "person",
          ex_read_json(x, ex_path(x, c->assets, "data/npc_types.json")) },
        { "objects", "object",
          json_get(ex_read_json(x, ex_path(x, c->assets,
                                           "data/chests.json")), "types") },
        { "objects", "object",
          ex_read_json(x, ex_path(x, c->assets,
                                  "data/scene_objects.json")) },
    };
    int level_pal[LEVELS_MAX];
    for (int i = 0; i < LEVELS_MAX; i++) {
        level_pal[i] = -1;
    }
    const JsonValue *level_list = json_get(
        ex_read_json(x, ex_path(x, c->assets, "levels/levels.json")),
        "levels");
    for (const JsonValue *lv = (level_list != NULL) ? level_list->child
                                                    : NULL;
         lv != NULL; lv = lv->next) {
        long long at = num(x, lv, "index");
        if (at >= 0 && at < LEVELS_MAX) {
            level_pal[at] = (int)num(x, lv, "palette");
        }
    }
    for (int g = 0; g < 3; g++) {
        for (const JsonValue *t = (groups[g].types != NULL)
                                  ? groups[g].types->child : NULL;
             t != NULL; t = t->next) {
            int line = (int)num(x, t, "palette_line");
            if (line > 1) {
                /* (build 196) a thing a colour set */
                things += coloured_things(c, t, groups[g].dir,
                                          groups[g].kind, levels, lists,
                                          level_pal, &ac, index, notes);
                continue;
            }
            long long obj = num(x, t, "object");
            const char *name = json_str(t, "name", "");
            int lst = (obj >= 0 && obj < OBJECTS_MAX) ? first_list[obj] : -1;
            for (size_t i = 0; lst < 0
                 && i < sizeof OBJECT_LISTS / sizeof OBJECT_LISTS[0]; i++) {
                if (OBJECT_LISTS[i][0] == obj) {
                    lst = OBJECT_LISTS[i][1];
                }
            }
            if (lst < 0) {
                problem(c, ex_fmt(x, "%s: no art list places its art", name));
                continue;
            }
            const char *thing = sprite_thing(x, name);
            const JsonValue *fr  = json_get(t, "frames");
            const JsonValue *alt = json_get(t, "alt_frames");
            int nfr  = (fr != NULL) ? json_length(fr) : 0;
            int nalt = (alt != NULL) ? json_length(alt) : 0;
            SprFrame *frames = ex_alloc(x, sizeof *frames
                                           * (size_t)(nfr + nalt + 1));
            int f = 0;
            for (const JsonValue *l = (fr != NULL) ? fr->child : NULL;
                 l != NULL; l = l->next, f++) {
                frames[f].pieces  = read_pieces(x, l, &frames[f].count);
                frames[f].colours = &common[line];
            }
            for (const JsonValue *l = (alt != NULL) ? alt->child : NULL;
                 l != NULL; l = l->next, f++) {
                frames[f].pieces  = read_pieces(x, l, &frames[f].count);
                frames[f].colours = &common[line];
            }
            long long tile = num(x, t, "tile");
            place_list(x, &ac, json_at(lists, lst), pool);
            int missing = write_sprite_thing(
                c, groups[g].dir, groups[g].kind, thing, frames, f, pool,
                (int)tile,
                ex_fmt(x, "ObjID_%s (0x%llx), art list %d from tile 0x%llx, "
                          "line %d of %s", name, obj, lst, tile, line,
                       field));
            if (missing > 0) {
                ex_str_addf(notes, "%s: %d tiles no art covers\n", thing,
                            missing);
            }
            jo_sets(x, index, ex_fmt(x, "%lld", obj),
                    ex_fmt(x, "%s/%s", groups[g].dir, thing));
            things++;
        }
    }


    JOut *doc = jo_obj(x);
    jo_set(x, doc, "party", party);
    jo_sets(x, doc, "gaira_ring", "objects/gaira_ring");
    jo_set(x, doc, "objects", index);
    if (monsters != NULL) {
        jo_set(x, doc, "monsters", monsters);
    }
    if (poses != NULL) {
        jo_set(x, doc, "battle_party", poses);
    }
    if (effects != NULL) {
        jo_set(x, doc, "effects", effects);
    }
    write_json(x, ex_path(x, c->out, "sprites.json"), doc);
    return things;
}

/* ---- (build 205) the world maps' block sheets: extract_pictures.py's
 * level_pictures, whose comment says what each is. A thing a level
 * palette: every block of its tileset drawn 16 across over the tile pool
 * the game has while the level shows, in the level's colours as loaded,
 * the low cells' pixels and the high cells' apart, with an entry map; a
 * sheet a tile animation frame where its level has one. ---- */

#define LEVEL_TILES         0x800       /* a word's tile field, 11 bits */
#define LEVEL_TILESET_TABLE "loc_9342"
#define LEVEL_MIST_ART      "loc_412F8" /* loc_9222, on the level types */
#define LEVEL_MIST_TILE     0x181       /* 1, 3 and 6 */
#define LEVEL_MIST_ENTRY    (1 * 16 + 7)
#define LEVEL_MIST_COLOUR   0x0ECA
#define LEVEL_STARS_ART     "loc_39E9C" /* loc_923C, from NoahGroundF on */
#define LEVEL_STARS_TILE    0xF1
#define LEVEL_STARS_FROM    "LevelID_NoahGroundF"
#define LEVEL_BLOCK_PX      32
#define LEVEL_SHEET_BLOCKS  16          /* extract_levels' SHEET_BLOCKS */
#define LEVEL_FIELD_COMMON  0x02        /* FIELD_COMMON */

static bool level_mist_tileset(long long ts)
{
    return ts == 1 || ts == 3 || ts == 6;
}

/* extract_levels.stream: every byte from a label to the end of the ROM */
static const u8 *level_stream(Extract *x, const char *label, size_t *len)
{
    long long at = ex_addr(x, label);
    *len = x->map.size - (size_t)at;
    return ex_read(x, at, (long long)*len);
}

/* extract_levels.tileset_pointers' pair n: every pointer in the table
 * named by its label, as the Python reads them all */
static void level_tileset(Extract *x, long long n, const char **art,
                          const char **defs)
{
    size_t len = 0;
    const u8 *raw = ex_blob(x, LEVEL_TILESET_TABLE, &len);
    const char *names[2] = { NULL, NULL };
    int k = 0;
    for (size_t i = 0; i + 3 < len; i += 4, k++) {
        u32 v = (u32)raw[i] << 24 | (u32)raw[i + 1] << 16
              | (u32)raw[i + 2] << 8 | raw[i + 3];
        const char *name = ex_label_closing_at(x, v & 0xFFFFFF);
        if (name == NULL) {
            ex_fail(x, "%s: $%08X points where no label is",
                    LEVEL_TILESET_TABLE, (unsigned)v);
        }
        if (k / 2 == n) {
            names[k % 2] = name;
        }
    }
    if (names[0] == NULL || names[1] == NULL) {
        ex_fail(x, "%s has no tileset %lld", LEVEL_TILESET_TABLE, n);
    }
    *art  = names[0];
    *defs = names[1];
}

static const char *level_tileset_name(Extract *x, long long n)
{
    for (int i = 0; EX_TILESET_NAMES[i].name != NULL; i++) {
        if (EX_TILESET_NAMES[i].index == n) {
            return EX_TILESET_NAMES[i].name;
        }
    }
    ex_fail(x, "tileset %lld has no name in tools/asset_names.py", n);
}

/* A packed tile's pixel k (high nibble first). */
static int tile_px(const u8 *tile, int k)
{
    return (k % 2 == 0) ? tile[k / 2] >> 4 : tile[k / 2] & 0x0F;
}

typedef struct {
    int  w;
    int  h;
    u8  *low;                   /* RGBA, the low cells' pixels */
    u8  *high;                  /* RGBA, the high cells' */
    u8  *entries;               /* line * 16 + entry, 0 where none */
} LevelSheet;

/* level_sheet: a tileset's blocks drawn over `pool` (a packed tile a tile
 * number, NULL where it holds none) in `colours`; lacking[b] set for a
 * block that names a tile the pool lacks */
static LevelSheet level_sheet(Extract *x, const u8 *defs, int count,
                              const u8 *const *pool, const u8 (*colours)[3],
                              int across, bool *lacking)
{
    LevelSheet s;
    int down = (count + across - 1) / across;
    s.w = across * LEVEL_BLOCK_PX;
    s.h = down * LEVEL_BLOCK_PX;
    size_t n = (size_t)s.w * (size_t)s.h;
    s.low     = ex_alloc(x, n * 4);
    s.high    = ex_alloc(x, n * 4);
    s.entries = ex_alloc(x, n);
    for (int b = 0; b < count; b++) {
        int bx = (b % across) * LEVEL_BLOCK_PX;
        int by = (b / across) * LEVEL_BLOCK_PX;
        for (int r = 0; r < 4; r++) {
            for (int c = 0; c < 4; c++) {
                size_t o = (size_t)b * 32 + (size_t)(r * 4 + c) * 2;
                int word = defs[o] << 8 | defs[o + 1];
                const u8 *tile = pool[word & 0x7FF];
                if (tile == NULL) {
                    lacking[b] = true;
                    continue;
                }
                int hf   = (word >> 11) & 1;
                int vf   = (word >> 12) & 1;
                int line = (word >> 13) & 3;
                u8 *out  = (word & 0x8000) ? s.high : s.low;
                for (int y = 0; y < 8; y++) {
                    int sy = vf ? 7 - y : y;
                    for (int xx = 0; xx < 8; xx++) {
                        int sx = hf ? 7 - xx : xx;
                        int k  = tile_px(tile, sy * 8 + sx);
                        if (k == 0) {
                            continue;
                        }
                        size_t i = (size_t)(by + r * 8 + y) * (size_t)s.w
                                 + (size_t)(bx + c * 8 + xx);
                        memcpy(out + i * 4, colours[line * 16 + k], 3);
                        out[i * 4 + 3] = 0xFF;
                        s.entries[i] = (u8)(line * 16 + k);
                    }
                }
            }
        }
    }
    return s;
}

/* tmx_layers_gids: every gid of every layer of a Tiled map, set in
 * `used` as its block (gid - 1) */
static void level_tmx_blocks(Extract *x, const char *path, bool *used,
                             int nused)
{
    char *text = (char *)ex_read_file(x, path, NULL);
    if (text == NULL) {
        ex_fail(x, "%s: no such file", path);
    }
    static const char OPEN[] = "<data encoding=\"csv\">";
    for (const char *p = text;;) {
        const char *at = strstr(p, OPEN);
        if (at == NULL) {
            break;
        }
        at += strlen(OPEN);
        const char *stop = strstr(at, "</data>");
        if (stop == NULL) {
            ex_fail(x, "%s: a layer's data has no end", path);
        }
        for (const char *q = at; q < stop;) {
            long long v = 0;
            const char *end = NULL;
            if (digits_at(q, &v, &end) && end <= stop) {
                if (v >= 1 && v - 1 < nused) {
                    used[v - 1] = true;
                }
                q = end;
            } else {
                q++;
            }
        }
        p = stop;
    }
}

/* level_blocks_used: the blocks a level's maps draw and the map patches'
 * on it */
static void level_blocks_used(Ctx *c, const JsonValue *lv,
                              const JsonValue *patches, bool *used,
                              int nused)
{
    Extract *x = c->x;
    const JsonValue *files = json_get(lv, "files");
    const JsonValue *map = json_get(files, "map");
    char *dir = ex_path(x, c->assets, "levels");
    if (map != NULL && map->type == JSON_STRING) {
        level_tmx_blocks(x, ex_path(x, dir, map->string), used, nused);
    }
    const JsonValue *back = json_get(files, "backdrop");
    for (const JsonValue *b = (back != NULL) ? back->child : NULL; b != NULL;
         b = b->next) {
        if (b->type == JSON_STRING) {
            level_tmx_blocks(x, ex_path(x, dir, b->string), used, nused);
        }
    }
    long long index = num(x, lv, "index");
    for (const JsonValue *p = patches->child; p != NULL; p = p->next) {
        if (num(x, p, "level") != index) {
            continue;
        }
        long long blocks[2] = { -1, -1 };
        const JsonValue *rep = json_get(p, "replace");
        const JsonValue *set = json_get(p, "set");
        const JsonValue *runs = json_get(p, "runs");
        if (rep != NULL) {
            blocks[0] = num(x, rep, "to");
        }
        if (set != NULL) {
            blocks[1] = num(x, set, "block");
        }
        for (int k = 0; k < 2; k++) {
            if (blocks[k] >= 0 && blocks[k] < nused) {
                used[blocks[k]] = true;
            }
        }
        if (runs != NULL) {
            long long block = num(x, runs, "block");
            if (block >= 0 && block < nused) {
                used[block] = true;
            }
            const JsonValue *es = json_get(runs, "entries");
            for (const JsonValue *e = (es != NULL) ? es->child : NULL;
                 e != NULL; e = e->next) {
                const JsonValue *n = (json_length(e) == 3)
                                   ? e->child->next->next : NULL;
                if (n == NULL || n->type != JSON_NUMBER) {
                    ex_fail(x, "map_patches.json: a run is not three numbers");
                }
                long long v = (long long)n->number;
                if ((v & 0x80) && v < nused) {
                    used[v] = true;
                }
            }
        }
    }
}

/* Python's str of a sorted list of ints: "[69, 70]" */
static char *level_list(Extract *x, const bool *set, int n)
{
    ExStr s;
    ex_str_init(x, &s);
    ex_str_addc(&s, '[');
    bool first = true;
    for (int i = 0; i < n; i++) {
        if (set[i]) {
            ex_str_addf(&s, "%s%d", first ? "" : ", ", i);
            first = false;
        }
    }
    ex_str_addc(&s, ']');
    return s.buf;
}

/* level_pictures: the sheets and their index, levels/levels.json; the
 * count of things */
static int level_pictures(Ctx *c, ExStr *notes)
{
    Extract *x = c->x;
    const JsonValue *levels = json_get(ex_read_json(x, ex_path(x, c->assets,
                                       "levels/levels.json")), "levels");
    const JsonValue *anims = json_get(ex_read_json(x, ex_path(x, c->assets,
                                      "data/level_anims.json")), "anims");
    const JsonValue *patches = json_get(ex_read_json(x, ex_path(x, c->assets,
                                        "data/map_patches.json")), "patches");
    if (levels == NULL || levels->type != JSON_ARRAY || anims == NULL
        || anims->type != JSON_ARRAY || patches == NULL
        || patches->type != JSON_ARRAY) {
        ex_fail(x, "levels.json, level_anims.json or map_patches.json has "
                   "no list");
    }
    long long stars_from = ex_const(x, LEVEL_STARS_FROM);

    size_t len = 0;
    const u8 *s = level_stream(x, LEVEL_MIST_ART, &len);
    ExTiles mist = ex_art(x, s, len);
    s = level_stream(x, LEVEL_STARS_ART, &len);
    ExTiles stars = ex_art(x, s, len);
    Line common[2];
    for (int line = 0; line < 2; line++) {
        common[line] = palette(x, c->assets, c->ptrs, LEVEL_FIELD_COMMON,
                               line);
    }

    /* the palettes, in the order their first levels come */
    int nlevels = json_length(levels);
    long long *pals = ex_alloc(x, sizeof *pals * (size_t)(nlevels + 1));
    int npals = 0;
    for (const JsonValue *lv = levels->child; lv != NULL; lv = lv->next) {
        long long pal = num(x, lv, "palette");
        bool seen = false;
        for (int i = 0; i < npals; i++) {
            seen = seen || pals[i] == pal;
        }
        if (!seen) {
            pals[npals++] = pal;
        }
    }

    char *folder = ex_path(x, c->out, "levels");
    const char **made = ex_alloc(x, sizeof *made * (size_t)(npals + 1));
    for (int pi = 0; pi < npals; pi++) {
        long long pal = pals[pi];
        const JsonValue *lvs[256];
        int nlvs = 0;
        for (const JsonValue *lv = levels->child; lv != NULL; lv = lv->next) {
            if (num(x, lv, "palette") == pal) {
                if (nlvs == 256) {
                    ex_fail(x, "PalettePtrs %lld: more than 256 levels", pal);
                }
                lvs[nlvs++] = lv;
            }
        }
        long long ts = num(x, lvs[0], "tileset");
        Line lines[4] = { common[0], common[1],
                          palette(x, c->assets, c->ptrs, pal, 2),
                          palette(x, c->assets, c->ptrs, pal, 3) };
        const char *pname = lines[2].name;
        const char *thing = ex_starts(pname, "level_") ? pname + 6 : pname;
        bool one_set = true;
        for (int i = 0; i < nlvs; i++) {
            one_set = one_set && num(x, lvs[i], "tileset") == ts;
        }
        if (!one_set) {
            problem(c, ex_fmt(x, "%s: its levels are on more than one "
                                 "tileset", thing));
            continue;
        }
        bool loaded = true;
        u8 colours[64][3];
        for (int line = 0; line < 4; line++) {
            for (int k = 0; k < 16; k++) {
                loaded = loaded && lines[line].have[k];
                memcpy(colours[line * 16 + k], lines[line].rgb[k], 3);
            }
        }
        if (!loaded) {
            problem(c, ex_fmt(x, "%s: a palette line is not loaded", thing));
            continue;
        }
        const char *art_sym = NULL;
        const char *def_sym = NULL;
        level_tileset(x, ts, &art_sym, &def_sym);
        s = level_stream(x, art_sym, &len);
        ExTiles art = ex_nemesis(x, s, len);
        s = level_stream(x, def_sym, &len);
        ExTiles defs = ex_art(x, s, len);
        int blocks = defs.count;    /* a block's 16 words, a "tile" each */

        const u8 **pool = ex_alloc(x, sizeof *pool * LEVEL_TILES);
        for (int t = 0; t < art.count && t < LEVEL_TILES; t++) {
            pool[t] = art.data + (size_t)t * EX_TILE_BYTES;
        }
        ExStr source;
        ex_str_init(x, &source);
        ex_str_addf(&source, "tileset %lld (%s: %s at tile 0, blocks %s)", ts,
                    level_tileset_name(x, ts), art_sym, def_sym);
        if (level_mist_tileset(ts)) {
            for (int t = 0; t < mist.count; t++) {
                pool[(LEVEL_MIST_TILE + t) % LEVEL_TILES]
                    = mist.data + (size_t)t * EX_TILE_BYTES;
            }
            ex_cram_rgb(LEVEL_MIST_COLOUR, colours[LEVEL_MIST_ENTRY]);
            ex_str_addf(&source, "; the mist (%s) at tile 0x%x",
                        LEVEL_MIST_ART, LEVEL_MIST_TILE);
        }
        int late = 0;
        for (int i = 0; i < nlvs; i++) {
            late += (num(x, lvs[i], "index") >= stars_from) ? 1 : 0;
        }
        if (late > 0 && late < nlvs) {
            problem(c, ex_fmt(x, "%s: levels before and after %s", thing,
                              LEVEL_STARS_FROM));
        }
        if (late == nlvs) {
            for (int t = 0; t < stars.count; t++) {
                pool[(LEVEL_STARS_TILE + t) % LEVEL_TILES]
                    = stars.data + (size_t)t * EX_TILE_BYTES;
            }
            ex_str_addf(&source, "; Noah's stars (%s) at tile 0x%x",
                        LEVEL_STARS_ART, LEVEL_STARS_TILE);
        }
        ex_str_addf(&source, "; lines 0 and 1 PalettePtrs %d (field_common)",
                    LEVEL_FIELD_COMMON);
        if (level_mist_tileset(ts)) {
            ex_str_addf(&source, "; line 1 entry 7 $%03X", LEVEL_MIST_COLOUR);
        }
        ex_str_addf(&source, "; lines 2 and 3 PalettePtrs %lld (%s)", pal,
                    pname);

        /* the tile animation on one of the palette's levels, if any */
        const JsonValue *anim = NULL;
        int nanim = 0;
        for (const JsonValue *an = anims->child; an != NULL; an = an->next) {
            bool here = false;
            for (int i = 0; i < nlvs; i++) {
                here = here || num(x, lvs[i], "index") == num(x, an, "level");
            }
            if (here) {
                anim = (anim == NULL) ? an : anim;
                nanim++;
            }
        }
        int nframes = 1;
        const u8 *raw = NULL;
        size_t frame_bytes = 0;
        long long anim_tile = 0;
        if (anim != NULL) {
            if (nanim > 1 || nlvs > 1) {
                problem(c, ex_fmt(x, "%s: a tile animation on a palette more "
                                     "than one level uses", thing));
            }
            const char *art_name = json_str(anim, "source", "");
            size_t rlen = 0;
            raw = ex_blob(x, art_name, &rlen);
            nframes = json_length(json_get(anim, "frames"));
            if (nframes < 1) {
                ex_fail(x, "level_anims.json: %s has no frames", art_name);
            }
            frame_bytes = rlen / (size_t)nframes;
            if (frame_bytes * (size_t)nframes != rlen
                || frame_bytes % 32 != 0) {
                problem(c, ex_fmt(x, "%s: %s is not %d frames of whole tiles",
                                  thing, art_name, nframes));
            }
            anim_tile = num(x, anim, "tile");
            ex_str_addf(&source, "; the tile animation's frame (%s) at tile "
                                 "0x%llx, a frame each", art_name, anim_tile);
        }

        int across = (blocks < LEVEL_SHEET_BLOCKS) ? blocks
                                                   : LEVEL_SHEET_BLOCKS;
        if (across == 0) {
            across = 1;
        }
        bool *used = ex_alloc(x, (size_t)blocks + 1);
        for (int i = 0; i < nlvs; i++) {
            level_blocks_used(c, lvs[i], patches, used, blocks);
        }
        char *tdir = ex_path(x, folder, thing);
        ex_mkdirs(x, tdir);
        bool *lacking = ex_alloc(x, (size_t)blocks + 1);
        JOut *desc_frames = jo_obj(x);
        LevelSheet sheet;
        memset(&sheet, 0, sizeof sheet);
        ExRgb rgb;
        memset(&rgb, 0, sizeof rgb);
        for (int k = 0; k < 64; k++) {
            ex_rgb_add(&rgb, colours[k][0], colours[k][1], colours[k][2]);
        }
        for (int f = 0; f < nframes; f++) {
            const u8 **p = pool;
            char *stem = ex_fmt(x, "%s", thing);
            char *key = ex_fmt(x, "1");
            if (anim != NULL) {
                p = ex_alloc(x, sizeof *p * LEVEL_TILES);
                memcpy(p, pool, sizeof *p * LEVEL_TILES);
                for (size_t t = 0; t < frame_bytes / 32; t++) {
                    p[(anim_tile + (long long)t) % LEVEL_TILES]
                        = raw + (size_t)f * frame_bytes + t * 32;
                }
                stem = ex_fmt(x, "%s_%d", thing, f);
                key  = ex_fmt(x, "%d", f);
            }
            sheet = level_sheet(x, defs.data, blocks, p,
                                (const u8 (*)[3])colours, across, lacking);
            char *file  = ex_fmt(x, "%s.png", stem);
            char *over  = ex_fmt(x, "%s_over.png", stem);
            char *efile = ex_fmt(x, "%s_entries.png", stem);
            write_rgba(x, ex_path(x, tdir, file), sheet.w, sheet.h, sheet.low);
            write_rgba(x, ex_path(x, tdir, over), sheet.w, sheet.h,
                       sheet.high);
            ex_png_flat(x, ex_path(x, tdir, efile), sheet.w, sheet.h,
                        sheet.entries, &rgb);
            JOut *fr = jo_obj(x);
            jo_sets(x, fr, "file", file);
            jo_sets(x, fr, "over", over);
            jo_sets(x, fr, "entries", efile);
            jo_set(x, desc_frames, key, fr);
        }
        bool *drawn = ex_alloc(x, (size_t)blocks + 1);
        bool any_drawn = false;
        bool any_lacking = false;
        for (int b = 0; b < blocks; b++) {
            drawn[b] = lacking[b] && used[b];
            any_drawn = any_drawn || drawn[b];
            any_lacking = any_lacking || lacking[b];
        }
        if (any_drawn) {
            problem(c, ex_fmt(x, "%s: blocks its levels draw name tiles the "
                                 "pool lacks: %s", thing,
                              level_list(x, drawn, blocks)));
        } else if (any_lacking) {
            ex_str_addf(notes, "%s: blocks %s name tiles the pool lacks (none "
                               "of its levels draws them)\n", thing,
                        level_list(x, lacking, blocks));
        }
        JOut *pal_json = jo_arr(x);
        for (int k = 0; k < 64; k++) {
            jo_add(pal_json, jo_str(x, ex_fmt(x, "#%02x%02x%02x",
                                              colours[k][0], colours[k][1],
                                              colours[k][2])));
        }
        JOut *ids = jo_arr(x);
        for (int i = 0; i < nlvs; i++) {
            jo_add(ids, jo_int(x, num(x, lvs[i], "index")));
        }
        JOut *desc = jo_obj(x);
        jo_sets(x, desc, "thing", thing);
        jo_sets(x, desc, "kind", "level");
        jo_sets(x, desc, "tileset", level_tileset_name(x, ts));
        jo_set(x, desc, "size", pair(x, sheet.w, sheet.h));
        jo_set(x, desc, "block", pair(x, LEVEL_BLOCK_PX, LEVEL_BLOCK_PX));
        jo_seti(x, desc, "blocks", blocks);
        jo_seti(x, desc, "across", across);
        jo_set(x, desc, "levels", ids);
        jo_set(x, desc, "frames", desc_frames);
        jo_set(x, desc, "palette", pal_json);
        jo_sets(x, desc, "source", source.buf);
        write_json(x, ex_path(x, tdir, ex_fmt(x, "%s.json", thing)), desc);
        made[pi] = thing;
    }
    ex_mkdirs(x, folder);
    JOut *index = jo_obj(x);    /* in the levels' order */
    for (const JsonValue *lv = levels->child; lv != NULL; lv = lv->next) {
        long long pal = num(x, lv, "palette");
        for (int pi = 0; pi < npals; pi++) {
            if (pals[pi] == pal && made[pi] != NULL) {
                jo_sets(x, index, ex_fmt(x, "%lld", num(x, lv, "index")),
                        made[pi]);
            }
        }
    }
    JOut *doc = jo_obj(x);
    jo_set(x, doc, "levels", index);
    write_json(x, ex_path(x, folder, "levels.json"), doc);
    return npals;
}

/* ---- (build 210) the windows and the font: the font (FontsIconsArt) and
 * the ending's credits letters as sheets, a cell a part, 16 across; the
 * title's text object (loc_6D75A) as a sprite thing. extract_pictures.py
 * says how each is drawn. ---- */

#define FONT_ART            "FontsIconsArt"
#define FONT_CELLS          192
#define FONT_CLEARED_ENTRY  11              /* DrawArtTiles2: the fill */
#define CREDITS_ART         "EndingCreditsLettersArt"
#define CREDITS_LETTERS     26
#define TITLE_SCREEN        0x01            /* PalettePtrs: Pal_TitleScr */
#define TITLE_TEXT_ART      "title_copyright_art"
#define TITLE_TEXT_TILE     0x300
#define TITLE_TEXT_MAP      "loc_6D75A"
#define SHEET_ACROSS        16

static const char *const COMMANDS[] = {
    "attack", "technique", "item", "defend",
};
static const char *const PUNCTUATION[] = {          /* $5B-$69 */
    ",", ".", ";", "\"", "?", "!", "'", "-", "ellipsis_dot", "/",
    "down_triangle", "lamp_housing_left_2", "lamp_housing_right_2",
    "lamp_left_2", "lamp_right_2",
};
static const char *const STATUS_MARKS[] = {         /* $6A-$75, loc_114EA */
    "asleep_0", "asleep_1", "paralysed_0", "paralysed_1", "poisoned_0",
    "poisoned_1", "dead_0", "dead_1", "poisoned_2", "poisoned_3", "dead_2",
    "dead_3",
};
static const char *const KATAKANA[] = {             /* $81-$8E */
    "mo", "ya", "yu", "yo", "ra", "ri", "ru", "re", "ro", "wa", "wo", "n",
    "small_a", "small_i",
};
static const char *const KATAKANA_LATE[] = {        /* $90-$96 */
    "small_e", "small_o", "small_tsu", "small_ya", "small_yu", "small_yo",
    "long_vowel",
};
static const char LABELS[] = "ADEHLMNOPSTVWXY";     /* $A1-$AF */
static const char *const LAST_ROW[] = {             /* $B0-$BF */
    "corner_bracket_open", "corner_bracket_close", "slash_2",
    "down_triangle_2", "lamp_housing_left", "lamp_housing_right",
    "lamp_left", "lamp_right", "frame_top_left", "frame_top",
    "frame_top_right", "frame_left", "frame_right", "frame_bottom_left",
    "frame_bottom", "frame_bottom_right",
};

#define COUNT(a) ((int)(sizeof (a) / sizeof (a)[0]))

static void font_put(Extract *x, const char **names, int at, const char *name)
{
    if (names[at] != NULL) {
        ex_fail(x, "font cell %#x named twice", at);
    }
    names[at] = name;
}

/* font_names: a name for each of the font's 192 cells, by its number */
static const char **font_names(Extract *x)
{
    const char **names = ex_alloc(x, sizeof *names * FONT_CELLS);
    memset(names, 0, sizeof *names * FONT_CELLS);
    for (int i = 0; i < 16; i++) {
        font_put(x, names, 0x00 + i, ex_fmt(x, "empty_place_%d", i));
    }
    font_put(x, names, 0x10, "B_wide");
    font_put(x, names, 0x11, "C_wide");
    for (int i = 0; i < COUNT(COMMANDS); i++) {
        for (int k = 0; k < 4; k++) {
            font_put(x, names, 0x12 + 4 * i + k,
                     ex_fmt(x, "%s_icon_%d", COMMANDS[i], k));
        }
    }
    for (int k = 0; k < 4; k++) {
        font_put(x, names, 0x22 + k, ex_fmt(x, "triangle_%d", k));
    }
    font_put(x, names, 0x26, "fill");
    for (int i = 0; i < 26; i++) {
        font_put(x, names, 0x27 + i, ex_fmt(x, "%c", 'A' + i));
        font_put(x, names, 0x41 + i, ex_fmt(x, "%c", 'a' + i));
    }
    for (int i = 0; i < COUNT(PUNCTUATION); i++) {
        font_put(x, names, 0x5B + i, PUNCTUATION[i]);
    }
    for (int i = 0; i < COUNT(STATUS_MARKS); i++) {
        font_put(x, names, 0x6A + i, STATUS_MARKS[i]);
    }
    for (int i = 0; i < 10; i++) {
        font_put(x, names, 0x76 + i, ex_fmt(x, "%c", '0' + i));
    }
    font_put(x, names, 0x80, ":");
    for (int i = 0; i < COUNT(KATAKANA); i++) {
        font_put(x, names, 0x81 + i, ex_fmt(x, "katakana_%s", KATAKANA[i]));
    }
    font_put(x, names, 0x8F, "frame_top_dakuten");
    for (int i = 0; i < COUNT(KATAKANA_LATE); i++) {
        font_put(x, names, 0x90 + i,
                 ex_fmt(x, "katakana_%s", KATAKANA_LATE[i]));
    }
    for (int i = 0; i < 10; i++) {
        font_put(x, names, 0x97 + i, ex_fmt(x, "number_%d", i));
    }
    for (int i = 0; LABELS[i] != '\0'; i++) {
        font_put(x, names, 0xA1 + i, ex_fmt(x, "label_%c", LABELS[i]));
    }
    for (int i = 0; i < COUNT(LAST_ROW); i++) {
        font_put(x, names, 0xB0 + i, LAST_ROW[i]);
    }
    for (int n = 0; n < FONT_CELLS; n++) {
        if (names[n] == NULL) {
            ex_fail(x, "font cell %#x has no name", n);
        }
    }
    return names;
}

/* write_cell_sheet (cell_sheet within): windows/<thing>/, the tiles (64
 * indices each) a cell each, 16 across, in `colours`; its entry map and
 * its description. `cleared` < 0: no cleared entry. */
static void write_cell_sheet(Ctx *c, const char *thing, const u8 *tiles,
                             int count, const Line *colours,
                             const char *const *names, const int *lines,
                             int nlines, int cleared, const char *source)
{
    Extract *x = c->x;
    char *folder = ex_path(x, ex_path(x, c->out, "windows"), thing);
    ex_mkdirs(x, folder);
    int rows = (count + SHEET_ACROSS - 1) / SHEET_ACROSS;
    int w = SHEET_ACROSS * 8;
    int h = rows * 8;
    u8 *rgba = ex_alloc(x, (size_t)w * (size_t)h * 4);
    u8 *entries = ex_alloc(x, (size_t)w * (size_t)h);
    memset(rgba, 0, (size_t)w * (size_t)h * 4);
    memset(entries, 0, (size_t)w * (size_t)h);
    for (int n = 0; n < count; n++) {
        int cx = (n % SHEET_ACROSS) * 8;
        int cy = (n / SHEET_ACROSS) * 8;
        for (int y = 0; y < 8; y++) {
            for (int xx = 0; xx < 8; xx++) {
                u8 k = tiles[(size_t)n * 64 + (size_t)(y * 8 + xx)];
                if (k == 0) {
                    continue;
                }
                size_t i = (size_t)(cy + y) * (size_t)w + (size_t)(cx + xx);
                rgba[i * 4]     = colours->rgb[k][0];
                rgba[i * 4 + 1] = colours->rgb[k][1];
                rgba[i * 4 + 2] = colours->rgb[k][2];
                rgba[i * 4 + 3] = 255;
                entries[i] = k;
            }
        }
    }
    char *file  = ex_fmt(x, "%s.png", thing);
    char *efile = ex_fmt(x, "%s_entries.png", thing);
    write_rgba(x, ex_path(x, folder, file), w, h, rgba);
    ExRgb rgb;
    memset(&rgb, 0, sizeof rgb);
    for (int k = 0; k < 16; k++) {
        ex_rgb_add(&rgb, colours->rgb[k][0], colours->rgb[k][1],
                   colours->rgb[k][2]);
    }
    ex_png_flat(x, ex_path(x, folder, efile), w, h, entries, &rgb);

    JOut *name_list = jo_arr(x);
    for (int n = 0; n < count; n++) {
        jo_add(name_list, jo_str(x, names[n]));
    }
    JOut *line_list = jo_arr(x);
    for (int i = 0; i < nlines; i++) {
        jo_add(line_list, jo_int(x, lines[i]));
    }
    JOut *fr = jo_obj(x);
    jo_sets(x, fr, "file", file);
    jo_sets(x, fr, "entries", efile);
    JOut *desc_frames = jo_obj(x);
    jo_set(x, desc_frames, "1", fr);
    JOut *desc = jo_obj(x);
    jo_sets(x, desc, "thing", thing);
    jo_sets(x, desc, "kind", "windows");
    jo_set(x, desc, "size", pair(x, w, h));
    jo_set(x, desc, "cell", pair(x, 8, 8));
    jo_seti(x, desc, "cells", count);
    jo_seti(x, desc, "across", SHEET_ACROSS);
    jo_set(x, desc, "names", name_list);
    jo_set(x, desc, "lines", line_list);
    if (cleared >= 0) {
        jo_seti(x, desc, "cleared_entry", cleared);
    }
    jo_set(x, desc, "frames", desc_frames);
    jo_set(x, desc, "palette", colours_json(x, colours));
    jo_sets(x, desc, "source", source);
    write_json(x, ex_path(x, folder, ex_fmt(x, "%s.json", thing)), desc);
}

/* extract_npcs.parse_mappings: a sprite map's frames -- word offsets from
 * its label to the next, then for each frame a piece count and five bytes
 * a piece (y, size, tile word, x) */
static SprFrame *map_frames(Extract *x, const char *label,
                            const Line *colours, int *nframes)
{
    long long base = ex_addr(x, label);
    size_t len = 0;
    const u8 *offsets = ex_blob(x, label, &len);
    int n = (int)(len / 2);
    SprFrame *frames = ex_alloc(x, sizeof *frames * (size_t)(n + 1));
    for (int f = 0; f < n; f++) {
        long long at = base + (offsets[2 * f] << 8 | offsets[2 * f + 1]);
        int count = ex_u8(x, at);
        Piece *pieces = ex_alloc(x, sizeof *pieces * (size_t)(count + 1));
        for (int i = 0; i < count; i++) {
            const u8 *p = ex_read(x, at + 1 + i * 5, 5);
            int word = p[2] << 8 | p[3];
            pieces[i].x      = (p[4] > 127) ? p[4] - 256 : p[4];
            pieces[i].y      = (p[0] > 127) ? p[0] - 256 : p[0];
            pieces[i].w      = ((p[1] >> 2) & 3) + 1;
            pieces[i].h      = (p[1] & 3) + 1;
            pieces[i].tile   = word & 0x7FF;
            pieces[i].flip_h = (word & 0x0800) != 0;
            pieces[i].flip_v = (word & 0x1000) != 0;
        }
        frames[f].pieces  = pieces;
        frames[f].count   = count;
        frames[f].colours = colours;
    }
    *nframes = n;
    return frames;
}

static bool line_loaded(const Line *l)
{
    for (int k = 0; k < 16; k++) {
        if (!l->have[k]) {
            return false;
        }
    }
    return true;
}

/* windows_pictures: the font, the credits letters and the title's text;
 * how many things */
static int windows_pictures(Ctx *c)
{
    Extract *x = c->x;
    Line field = palette(x, c->assets, c->ptrs, FIELD_COMMON, 0);
    Line title[2];
    for (int line = 0; line < 2; line++) {
        title[line] = palette(x, c->assets, c->ptrs, TITLE_SCREEN, line);
    }
    if (!line_loaded(&field) || !line_loaded(&title[0])
        || !line_loaded(&title[1])) {
        problem(c, "windows: a palette line is not loaded");
        return 0;
    }

    const ExSheet *font = ex_sheet(c->art, FONT_ART);
    const char **names = font_names(x);
    if (font->tiles != FONT_CELLS) {
        problem(c, ex_fmt(x, "font: %d tiles, %d names", font->tiles,
                          FONT_CELLS));
        return 0;
    }
    static const int FONT_LINES[] = { 0 };
    write_cell_sheet(c, "font", font->px, font->tiles, &field, names,
                     FONT_LINES, COUNT(FONT_LINES), FONT_CLEARED_ENTRY,
                     ex_fmt(x, "%s at tile 0x500, line 0 of PalettePtrs %d "
                               "(field_common); entry %d cleared on the game "
                               "over and the ending (DrawArtTiles2)",
                            FONT_ART, FIELD_COMMON, FONT_CLEARED_ENTRY));

    const ExSheet *letters = ex_sheet(c->art, CREDITS_ART);
    if (letters->tiles != CREDITS_LETTERS) {
        problem(c, ex_fmt(x, "credits_letters: %d tiles, not 26",
                          letters->tiles));
        return 1;
    }
    const char *capitals[CREDITS_LETTERS];
    for (int i = 0; i < CREDITS_LETTERS; i++) {
        capitals[i] = ex_fmt(x, "%c", 'A' + i);
    }
    static const int CREDITS_LINES[] = { 0, 1 };
    write_cell_sheet(c, "credits_letters", letters->px, letters->tiles,
                     &title[0], capitals, CREDITS_LINES,
                     COUNT(CREDITS_LINES), -1,
                     ex_fmt(x, "%s (loc_B6C2C) over the font's first 26 "
                               "tiles in the ending, line 0 of PalettePtrs "
                               "%d (title_screen); a lower-case letter the "
                               "capital in line 1, its entry 1 $A44",
                            CREDITS_ART, TITLE_SCREEN));

    Pool pool;
    memset(&pool, 0, sizeof pool);
    art_pool(c, TITLE_TEXT_ART, TITLE_TEXT_TILE, &pool);
    int nframes = 0;
    SprFrame *frames = map_frames(x, TITLE_TEXT_MAP, &title[1], &nframes);
    if (write_sprite_thing(c, "objects", "object", "title_text", frames,
                           nframes, &pool, TITLE_TEXT_TILE,
                           ex_fmt(x, "ObjID_CopyrightText (frame 0) and "
                                     "ObjID_PushStartButton5 (frame 1): %s "
                                     "over %s at tile %#x, line 1 of "
                                     "PalettePtrs %d (title_screen)",
                                  TITLE_TEXT_MAP, TITLE_TEXT_ART,
                                  TITLE_TEXT_TILE, TITLE_SCREEN)) != 0) {
        problem(c, "title_text: tiles no art covers");
    }
    return 3;
}

/* ---- the step ---- */

/* The notes, a line each, indented. */
static void say_notes(Extract *x, char *buf)
{
    for (char *n = buf; n != NULL && *n != '\0';) {
        char *end = strchr(n, '\n');
        *end = '\0';
        ex_say(x, "  %s", n);
        n = end + 1;
    }
}

static bool never_shown(long long n)
{
    for (size_t i = 0; i < sizeof NEVER_SHOWN / sizeof NEVER_SHOWN[0]; i++) {
        if (NEVER_SHOWN[i] == n) {
            return true;
        }
    }
    return false;
}

void ex_step_pictures(Extract *x, const ExArgs *a)
{
    Ctx c;
    memset(&c, 0, sizeof c);
    c.x      = x;
    c.assets = (a->assets != NULL) ? a->assets : "assets";
    c.out    = a->out;
    c.art    = ex_sheets(x);
    ex_str_init(x, &c.problems);
    /* (build 216) The same files made as one before (assets/art.pack),
     * which the game would read in place of these. */
    if (x->pack == NULL) {
        ex_remove(x, ex_fmt(x, "%s.pack", c.out));
    }
    const JsonValue *windows = ex_read_json(x, ex_path(x, c.assets,
                                                       "data/portrait_windows.json"));
    const JsonValue *portraits = ex_read_json(x, ex_path(x, c.assets,
                                                         "data/portraits.json"));
    c.ptrs = ex_read_json(x, ex_path(x, c.assets, "palettes/paletteptrs.json"));
    if (windows->type != JSON_ARRAY || portraits->type != JSON_ARRAY
        || c.ptrs->type != JSON_ARRAY) {
        ex_fail(x, "portrait_windows.json, portraits.json or "
                   "paletteptrs.json is not a list");
    }
    c.made = ex_alloc(x, sizeof *c.made * (size_t)(json_length(windows) + 2));

    JOut *index = jo_obj(x);
    int pictures = 0;
    for (const JsonValue *win = windows->child; win != NULL; win = win->next) {
        long long n = num(x, win, "portrait");
        const JsonValue *entry = NULL;
        for (const JsonValue *p = portraits->child; p != NULL; p = p->next) {
            const JsonValue *i = json_get(p, "index");
            if (i != NULL && i->type == JSON_NUMBER
                && (long long)i->number == n) {
                entry = p;
            }
        }
        if (never_shown(n)) {
            continue;
        }
        Portrait p;
        if (entry != NULL) {
            p.art      = json_str(entry, "art", "");
            p.palette  = num(x, entry, "palette");
            p.name     = json_str(entry, "name", "");
            p.line     = (int)json_int(entry, "line", PORTRAIT_LINE);
            p.art_byte = (int)json_int(entry, "art_byte", 0);
        } else if (n == 0) {
            p = ROLF;
        } else {
            problem(&c, ex_fmt(x, "window %lld: no portrait", n));
            continue;
        }
        const char *thing = make_picture(&c, json_str(win, "art", ""), &p,
                                         NULL);
        if (thing != NULL) {
            char *key = ex_fmt(x, "%lld", n);
            bool had = jo_get(index, key) != NULL;
            jo_sets(x, index, key, thing);
            pictures += had ? 0 : 1;
        }
    }
    const char *graph = make_picture(&c, LIBRARY_WINDOW, &LIBRARY_GRAPH,
                                     LIBRARY_THING);
    char *pdir = ex_path(x, c.out, "portraits");
    ex_mkdirs(x, pdir);
    JOut *doc = jo_obj(x);
    jo_set(x, doc, "windows", index);
    jo_set(x, doc, "library_graph", (graph != NULL) ? jo_str(x, graph)
                                                    : jo_null(x));
    write_json(x, ex_path(x, pdir, "portraits.json"), doc);
    ex_say(x, "portraits: %d pictures and the library graph -> %s", pictures,
           pdir);

    int scenes = 0;
    for (size_t i = 0; i < sizeof SCENES / sizeof SCENES[0]; i++) {
        scenes += scene_picture(&c, &SCENES[i]) ? 1 : 0;
    }
    ex_say(x, "scenes: %d pictures -> %s", scenes, ex_path(x, c.out,
                                                           "scenes"));
    ExStr notes;
    ex_str_init(x, &notes);
    ExStr monster_notes;
    ex_str_init(x, &monster_notes);
    int monsters = 0;
    JOut *monster_index = monster_pictures(&c, &monster_notes, &monsters);
    ExStr pose_notes;
    ex_str_init(x, &pose_notes);
    int poses = 0;
    JOut *pose_index = battle_party_pictures(&c, &pose_notes, &poses);
    ExStr effect_notes;
    ex_str_init(x, &effect_notes);
    int effects = 0;
    JOut *effect_index = effect_pictures(&c, &effect_notes, &effects);
    int things = sprite_pictures(&c, &notes, monster_index, pose_index,
                                 effect_index);
    ex_say(x, "sprites: %d things -> %s (party, people, objects)", things,
           c.out);
    for (char *n = notes.buf; n != NULL && *n != '\0';) {
        char *end = strchr(n, '\n');
        *end = '\0';
        ex_say(x, "  %s", n);
        n = end + 1;
    }
    ex_say(x, "monsters: %d things -> %s", monsters,
           ex_path(x, c.out, "monsters"));
    say_notes(x, monster_notes.buf);
    ex_say(x, "battle poses: %d things -> %s", poses,
           ex_path(x, c.out, "battle_party"));
    say_notes(x, pose_notes.buf);
    ex_say(x, "effects: %d things -> %s", effects,
           ex_path(x, c.out, "effects"));
    say_notes(x, effect_notes.buf);
    ExStr level_notes;
    ex_str_init(x, &level_notes);
    int sheets = level_pictures(&c, &level_notes);
    ex_say(x, "levels: %d things -> %s", sheets, ex_path(x, c.out, "levels"));
    say_notes(x, level_notes.buf);
    int window_things = windows_pictures(&c);
    ex_say(x, "windows: %d things -> %s (the font, the credits letters) and "
              "%s (the title's text)", window_things,
           ex_path(x, c.out, "windows"),
           ex_path(x, c.out, "objects"));
    if (c.problems.len > 0) {
        c.problems.buf[c.problems.len - 1] = '\0';
        ex_fail(x, "%s", c.problems.buf);
    }
}
