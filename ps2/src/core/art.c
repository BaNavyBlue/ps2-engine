#include "art.h"

#include "assetfs.h"
#include "json.h"
#include "palette.h"
#include "png.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A pair of whole numbers, "size": [w, h] or "at": [col, row]. */
static bool json_pair(const JsonValue *obj, const char *key, int *a, int *b)
{
    const JsonValue *arr = json_get(obj, key);
    const JsonValue *x   = json_at(arr, 0);
    const JsonValue *y   = json_at(arr, 1);
    if (arr == NULL || json_length(arr) != 2 || x == NULL || y == NULL
        || x->type != JSON_NUMBER || y->type != JSON_NUMBER
        || x->number != (double)(int)x->number
        || y->number != (double)(int)y->number) {
        return false;
    }
    *a = (int)x->number;
    *b = (int)y->number;
    return true;
}

/* A file named in a description sits beside it: a name, no folder. */
static bool beside(const char *file)
{
    return file != NULL && file[0] != '\0' && strchr(file, '/') == NULL
        && strchr(file, '\\') == NULL;
}

bool picture_load(Picture *p, const char *json)
{
    return picture_load_frame(p, json, 1);
}

static bool palette_colours(const JsonValue *desc, const char *json,
                            const char *key, Rgb8 *out, bool *present);

/* (build 146) A slot map, (build 199) or an entry map: an indexed PNG of
 * the picture's size, each index a palette entry 0-15. NULL, said on
 * stderr naming it, when it does not load, is another size or holds an
 * index past 15. */
static u8 *index_map_load(const char *json, const char *path,
                          const char *what, int w, int h)
{
    PngImage map;
    bool good = png_load_indexed(&map, path);
    if (!good) {
        fprintf(stderr, "art: %s: its %s %s does not load\n", json, what,
                path);
        return NULL;
    }
    if (map.width != w || map.height != h) {
        fprintf(stderr, "art: %s is %dx%d, its picture %dx%d\n", path,
                map.width, map.height, w, h);
        good = false;
    }
    for (int i = 0; good && i < w * h; i++) {
        if (map.px[i] >= PAL_ENTRIES) {
            fprintf(stderr, "art: %s: index %u at (%d,%d) is past a "
                            "palette line's 15\n", path,
                    (unsigned)map.px[i], i % w, i / w);
            good = false;
        }
    }
    if (!good) {
        png_free(&map);
        return NULL;
    }
    return map.px;      /* taken over: png_free not called */
}

static bool picture_read_frame(Picture *p, const char *json, int number)
{
    memset(p, 0, sizeof *p);
    char key[12];
    snprintf(key, sizeof key, "%d", number);

    JsonValue *desc = json_parse_file(json);
    if (desc == NULL) {
        fprintf(stderr, "art: cannot read %s\n", json);
        return false;
    }

    bool ok = true;
    int  w = 0, h = 0;
    if (!json_pair(desc, "size", &w, &h) || w <= 0 || h <= 0) {
        fprintf(stderr, "art: %s has no \"size\": [w, h]\n", json);
        ok = false;
    }
    /* (build 195) A sprite's description places it by its "anchor" and
     * has no "at"; any other needs "at". */
    bool anchored = json_get(desc, "anchor") != NULL;
    if (ok && anchored
        && !json_pair(desc, "anchor", &p->anchor_x, &p->anchor_y)) {
        fprintf(stderr, "art: %s: its \"anchor\" is not [x, y]\n", json);
        ok = false;
    }
    bool has_at = json_get(desc, "at") != NULL;
    if (ok && (has_at || !anchored)
        && (!json_pair(desc, "at", &p->at_col, &p->at_row)
            || p->at_col < 0 || p->at_row < 0)) {
        fprintf(stderr, "art: %s has no \"at\": [col, row]\n", json);
        ok = false;
    }
    const JsonValue *frame = json_get(json_get(desc, "frames"), key);
    const char *file = json_str(frame, "file", NULL);
    const char *slots = json_str(frame, "slots", NULL);
    const char *entries = json_str(frame, "entries", NULL);   /* (199) */
    /* (build 197) A frame cut to its own rectangle gives its own "size"
     * and "anchor" (the monsters'); the description's are then the
     * rectangle every frame fits in. */
    if (ok && json_get(frame, "size") != NULL
        && (!json_pair(frame, "size", &w, &h) || w <= 0 || h <= 0)) {
        fprintf(stderr, "art: %s: frame \"%s\"'s \"size\" is not [w, h]\n",
                json, key);
        ok = false;
    }
    if (ok && json_get(frame, "anchor") != NULL
        && !json_pair(frame, "anchor", &p->anchor_x, &p->anchor_y)) {
        fprintf(stderr, "art: %s: frame \"%s\"'s \"anchor\" is not [x, y]\n",
                json, key);
        ok = false;
    }
    if (ok && !beside(file)) {
        fprintf(stderr, "art: %s has no frame \"%s\" with a \"file\" beside "
                        "it\n", json, key);
        ok = false;
    }
    if (ok && slots != NULL && !beside(slots)) {
        fprintf(stderr, "art: %s: frame \"%s\"'s \"slots\" is not a file "
                        "beside it\n", json, key);
        ok = false;
    }
    if (ok && entries != NULL && !beside(entries)) {
        fprintf(stderr, "art: %s: frame \"%s\"'s \"entries\" is not a "
                        "file beside it\n", json, key);
        ok = false;
    }
    /* (build 199) A frame made in another line's colours than its
     * thing's gives its own "palette" (the Gaira ring's line-1 frames). */
    if (ok && frame != NULL
        && !palette_colours(frame, json, "palette", p->palette,
                            &p->coloured)) {
        ok = false;
    }
    snprintf(p->thing, sizeof p->thing, "%s", json_str(desc, "thing", ""));
    p->frame = number;

    char png[256];
    char slots_png[256] = "";
    char entries_png[256] = "";
    if (ok) {
        const char *slash = strrchr(json, '/');
        int dir = (slash != NULL) ? (int)(slash - json) + 1 : 0;
        if (snprintf(png, sizeof png, "%.*s%s", dir, json, file)
            >= (int)sizeof png
            || (slots != NULL
                && snprintf(slots_png, sizeof slots_png, "%.*s%s", dir, json,
                            slots) >= (int)sizeof slots_png)
            || (entries != NULL
                && snprintf(entries_png, sizeof entries_png, "%.*s%s", dir,
                            json, entries) >= (int)sizeof entries_png)) {
            fprintf(stderr, "art: %s: the frame's path is too long\n", json);
            ok = false;
        }
    }
    json_free(desc);

    PngRgba img;
    if (ok && !png_load_rgba(&img, png)) {
        fprintf(stderr, "art: %s: its frame %s does not load\n", json, png);
        ok = false;
    } else if (ok && (img.width != w || img.height != h)) {
        fprintf(stderr, "art: %s is %dx%d, its description says %dx%d\n",
                png, img.width, img.height, w, h);
        png_rgba_free(&img);
        ok = false;
    }
    if (!ok) {
        memset(p, 0, sizeof *p);
        return false;
    }
    p->w    = w;
    p->h    = h;
    p->rgba = img.rgba;       /* taken over: png_rgba_free not called */

    if (slots_png[0] != '\0') {
        p->slots = index_map_load(json, slots_png, "slot map", w, h);
        if (p->slots == NULL) {
            picture_free(p);
            return false;
        }
    }
    if (entries_png[0] != '\0') {
        p->entries = index_map_load(json, entries_png, "entry map", w, h);
        if (p->entries == NULL) {
            picture_free(p);
            return false;
        }
    }
    return true;
}

bool picture_load_frame(Picture *p, const char *json, int number)
{
    if (picture_read_frame(p, json, number)) {
        return true;
    }
    /* (build 157d) A mod it refuses is set aside and the game's own
     * read in its place (docs/mods.md, "When a mod is refused"): the
     * thing's whole folder, its description, picture and slot map
     * being one. */
    char folder[256];
    const char *slash = strrchr(json, '/');
    int dir = (slash != NULL) ? (int)(slash - json) + 1 : 0;
    snprintf(folder, sizeof folder, "%.*s", dir, json);
    return dir > 0 && assetfs_mods_refused_under(folder) > 0
        && picture_read_frame(p, json, number);
}

void picture_free(Picture *p)
{
    free(p->rgba);
    free(p->slots);
    free(p->entries);
    memset(p, 0, sizeof *p);
}

/* ------------------------------------------------------------------ */
/* The portraits                                                      */
/* ------------------------------------------------------------------ */

/* The windows' pictures and (build 146) the library graph's. */
#define ART_PORTRAIT_PICTURES (ART_PORTRAIT_WINDOWS + 1)

static Picture  g_portrait_pictures[ART_PORTRAIT_PICTURES];
static int      g_portrait_picture_count;
static const Picture *g_portrait_of[ART_PORTRAIT_WINDOWS];
static const Picture *g_library_graph;

void art_portraits_free(void)
{
    for (int i = 0; i < g_portrait_picture_count; i++) {
        picture_free(&g_portrait_pictures[i]);
    }
    g_portrait_picture_count = 0;
    memset(g_portrait_of, 0, sizeof g_portrait_of);
    g_library_graph = NULL;
}

/* A thing name is a folder: letters, digits and underscores. */
static bool thing_name(const char *s)
{
    if (s == NULL || s[0] == '\0' || strlen(s) >= sizeof(((Picture *)0)->thing)) {
        return false;
    }
    for (const char *c = s; *c != '\0'; c++) {
        bool word = (*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9')
                 || *c == '_';
        if (!word) {
            return false;
        }
    }
    return true;
}

/* assets/art/portraits/<thing>/<thing>.json, loaded once however many
 * windows show it; NULL, and `*ok` false, when it does not load. */
static const Picture *portrait_thing(const char *thing, bool *ok)
{
    for (int i = 0; i < g_portrait_picture_count; i++) {
        if (strcmp(g_portrait_pictures[i].thing, thing) == 0) {
            return &g_portrait_pictures[i];
        }
    }
    if (g_portrait_picture_count >= ART_PORTRAIT_PICTURES) {
        return NULL;
    }
    char json[160];
    snprintf(json, sizeof json, "assets/art/portraits/%s/%s.json", thing,
             thing);
    Picture *p = &g_portrait_pictures[g_portrait_picture_count];
    if (!picture_load(p, json)) {
        *ok = false;
        return NULL;
    }
    if (strcmp(p->thing, thing) != 0) {
        fprintf(stderr, "art: %s says it is \"%s\"; read as \"%s\"\n", json,
                p->thing, thing);
        snprintf(p->thing, sizeof p->thing, "%s", thing);
    }
    g_portrait_picture_count++;
    return p;
}

bool art_portraits_load(void)
{
    static const char INDEX[] = "assets/art/portraits/portraits.json";

    art_portraits_free();
    JsonValue *root = json_parse_file(INDEX);
    const JsonValue *windows = json_get(root, "windows");
    if (windows == NULL || windows->type != JSON_OBJECT) {
        fprintf(stderr, "art: cannot read %s's \"windows\": the portraits "
                        "draw from their tiles\n", INDEX);
        json_free(root);
        return false;
    }

    bool ok = true;
    for (const JsonValue *e = windows->child; e != NULL; e = e->next) {
        char *end = NULL;
        long  n   = strtol(e->key, &end, 10);
        if (end == e->key || *end != '\0' || n < 0
            || n >= ART_PORTRAIT_WINDOWS) {
            fprintf(stderr, "art: %s: window \"%s\" is not 0-%d\n", INDEX,
                    e->key, ART_PORTRAIT_WINDOWS - 1);
            ok = false;
            continue;
        }
        const char *thing = (e->type == JSON_STRING) ? e->string : NULL;
        if (!thing_name(thing)) {
            fprintf(stderr, "art: %s: window %ld's thing is not a name of "
                            "lower-case letters, digits and _\n", INDEX, n);
            ok = false;
            continue;
        }
        g_portrait_of[n] = portrait_thing(thing, &ok);
    }

    /* (build 146) The library graph. */
    const JsonValue *graph = json_get(root, "library_graph");
    const char *thing = (graph != NULL && graph->type == JSON_STRING)
                      ? graph->string : NULL;
    if (!thing_name(thing)) {
        fprintf(stderr, "art: %s has no \"library_graph\" naming a thing: "
                        "the graph draws from its tiles\n", INDEX);
        ok = false;
    } else {
        g_library_graph = portrait_thing(thing, &ok);
    }
    json_free(root);
    return ok;
}

const Picture *art_portrait(int n)
{
    return (n >= 0 && n < ART_PORTRAIT_WINDOWS) ? g_portrait_of[n] : NULL;
}

const Picture *art_library_graph(void)
{
    return g_library_graph;
}

/* ------------------------------------------------------------------ */
/* (build 147) The cut-scene pictures                                 */
/* ------------------------------------------------------------------ */

#define ART_SCENES 32      /* (build 149) a frame each */

static Picture g_scene_pictures[ART_SCENES];
static int     g_scene_count;

const Picture *art_scene(const char *thing)
{
    return art_scene_frame(thing, 1);
}

const Picture *art_scene_frame(const char *thing, int frame)
{
    for (int i = 0; i < g_scene_count; i++) {
        if (strcmp(g_scene_pictures[i].thing, thing) == 0
            && g_scene_pictures[i].frame == frame) {
            return &g_scene_pictures[i];
        }
    }
    if (!thing_name(thing)) {
        fprintf(stderr, "art: scene \"%s\" is not a name of lower-case "
                        "letters, digits and _\n", thing);
        return NULL;
    }
    if (g_scene_count >= ART_SCENES) {
        fprintf(stderr, "art: more than %d scene pictures; \"%s\" frame %d "
                        "not loaded\n", ART_SCENES, thing, frame);
        return NULL;
    }
    char json[160];
    snprintf(json, sizeof json, "assets/art/scenes/%s/%s.json", thing,
             thing);
    Picture *p = &g_scene_pictures[g_scene_count];
    if (!picture_load_frame(p, json, frame)) {
        return NULL;
    }
    snprintf(p->thing, sizeof p->thing, "%s", thing);
    g_scene_count++;
    return p;
}

void art_scenes_free(void)
{
    for (int i = 0; i < g_scene_count; i++) {
        picture_free(&g_scene_pictures[i]);
    }
    g_scene_count = 0;
}

/* ------------------------------------------------------------------ */
/* (build 195) The sprites as pictures                                */
/* ------------------------------------------------------------------ */

#define ART_PARTY       8
#define ART_OBJECT_IDS  256     /* past any ObjID_ */
#define ART_THING_MAX   256     /* 54 at build 196, 180 with 197's
                                   monsters and 219 with 198's battle
                                   poses and effects (the cap 64 until
                                   196, 128 until 197) */
#define ART_COLOUR_SETS 16      /* an object's things: 6 at most so far */
#define ART_MONSTERS    256     /* (build 197) past any EnemyData id */
#define ART_EFFECT_MAPS 64      /* (build 198) battle.json's effect maps:
                                   30 */
#define ART_PATH        64      /* a thing's "<kind>/<thing>" */

/* A thing's frames, by the game's numbers 0..count-1. (build 196) A
 * coloured thing's description gives the sixteen colours of the line it
 * was made in ("palette"): it is shown only while its line holds them.
 * (build 197) A monster's may give the line after's too ("palette_next":
 * Mother Brain's frames drawn one line on). Its kind, with the frames'
 * thing, says which it is: two kinds may name a thing alike (build 197:
 * monsters/neifirst, the battle's, and objects/neifirst, the map's). */
typedef struct {
    Picture *frames;
    int      count;
    char     kind[32];
    bool     coloured;
    Rgb8     palette[PAL_ENTRIES];
    bool     has_next;
    Rgb8     palette_next[PAL_ENTRIES];
} SpriteThing;

static SpriteThing g_sprite_things[ART_THING_MAX];
static int         g_sprite_thing_count;
static int         g_party_thing[ART_PARTY];
static int         g_ring_thing;
/* (build 196) An object's things: one, or one a colour set. */
static int         g_object_thing[ART_OBJECT_IDS][ART_COLOUR_SETS];
static int         g_object_things[ART_OBJECT_IDS];
static unsigned long long g_colour_misses;
/* (build 197) The monsters by enemy id: sprites.json's path, and the
 * thing once loaded (MONSTER_UNTRIED until the first ask, -1 when it did
 * not load). */
#define MONSTER_UNTRIED (-2)
static char        g_monster_path[ART_MONSTERS][ART_PATH];
static int         g_monster_thing[ART_MONSTERS];
/* (build 198) The party's battle poses by character, as the monsters;
 * and the effects by map, each a list of things (one a line). */
static char        g_pose_path[ART_PARTY][ART_PATH];
static int         g_pose_thing[ART_PARTY];
typedef struct {
    char map[32];
    char path[ART_COLOUR_SETS][ART_PATH];
    int  thing[ART_COLOUR_SETS];
    int  things;
    bool tried;
} EffectThings;
static EffectThings g_effect[ART_EFFECT_MAPS];
static int          g_effect_count;
/* (build 211) The things asked for by their path alone (art_thing_frame:
 * the title's text), loaded or not. */
#define ART_NAMED_THINGS 8
typedef struct {
    char path[ART_PATH];
    int  thing;
} NamedThing;
static NamedThing   g_named[ART_NAMED_THINGS];
static int          g_named_count;

void art_sprites_free(void)
{
    for (int t = 0; t < g_sprite_thing_count; t++) {
        for (int f = 0; f < g_sprite_things[t].count; f++) {
            picture_free(&g_sprite_things[t].frames[f]);
        }
        free(g_sprite_things[t].frames);
    }
    memset(g_sprite_things, 0, sizeof g_sprite_things);
    g_sprite_thing_count = 0;
    for (int i = 0; i < ART_PARTY; i++) {
        g_party_thing[i] = -1;
    }
    g_ring_thing = -1;
    memset(g_object_things, 0, sizeof g_object_things);
    memset(g_monster_path, 0, sizeof g_monster_path);
    for (int i = 0; i < ART_MONSTERS; i++) {
        g_monster_thing[i] = -1;
    }
    memset(g_pose_path, 0, sizeof g_pose_path);     /* (build 198) */
    for (int i = 0; i < ART_PARTY; i++) {
        g_pose_thing[i] = -1;
    }
    memset(g_effect, 0, sizeof g_effect);
    g_effect_count = 0;
    memset(g_named, 0, sizeof g_named);     /* (build 211) */
    g_named_count = 0;
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

/* (build 196) A description's colours under `key`, sixteen "#rrggbb",
 * into `out`: `*present` whether it has them; false, said on stderr, for
 * anything but none or sixteen. (build 206) `count` of them: a level
 * sheet's are the 64 of the four lines. */
static bool colours_read(const JsonValue *desc, const char *json,
                         const char *key, Rgb8 *out, int count,
                         bool *present)
{
    const JsonValue *pal = (desc != NULL) ? json_get(desc, key) : NULL;
    bool ok = pal == NULL || (pal->type == JSON_ARRAY
                              && json_length(pal) == count);
    *present = pal != NULL;
    int k = 0;
    for (const JsonValue *c = (ok && pal != NULL) ? pal->child : NULL;
         c != NULL && ok; c = c->next, k++) {
        const char *s = (c->type == JSON_STRING) ? c->string : "";
        int v[6];
        ok = strlen(s) == 7 && s[0] == '#';
        for (int i = 0; ok && i < 6; i++) {
            v[i] = hex_digit(s[1 + i]);
            ok = v[i] >= 0;
        }
        if (ok) {
            out[k].r = (u8)(v[0] * 16 + v[1]);
            out[k].g = (u8)(v[2] * 16 + v[3]);
            out[k].b = (u8)(v[4] * 16 + v[5]);
        }
    }
    if (!ok) {
        fprintf(stderr, "art: %s: its \"%s\" is not %s \"#rrggbb\" "
                        "colours\n", json, key,
                (count == PAL_ENTRIES) ? "sixteen" : "64");
    }
    return ok;
}

static bool palette_colours(const JsonValue *desc, const char *json,
                            const char *key, Rgb8 *out, bool *present)
{
    return colours_read(desc, json, key, out, PAL_ENTRIES, present);
}

/* (build 196) The description's "palette" into `st`: true with none (a
 * thing in the field's lines) or sixteen; false, said on stderr, for
 * anything else. (build 197) And "palette_next" the same. */
static bool sprite_palette_read(SpriteThing *st, const char *json)
{
    JsonValue *desc = json_parse_file(json);
    bool ok = palette_colours(desc, json, "palette", st->palette,
                              &st->coloured)
           && palette_colours(desc, json, "palette_next", st->palette_next,
                              &st->has_next);
    json_free(desc);
    return ok;
}

/* "<kind>/<thing>": a kind folder and a thing name, each a name. */
static bool kind_thing(const char *path, char *kind, size_t kind_size,
                       const char **thing)
{
    const char *slash = (path != NULL) ? strchr(path, '/') : NULL;
    if (slash == NULL || (size_t)(slash - path) >= kind_size) {
        return false;
    }
    snprintf(kind, kind_size, "%.*s", (int)(slash - path), path);
    *thing = slash + 1;
    return thing_name(kind) && thing_name(*thing);
}

/* The thing at `path` ("<kind>/<thing>"), every frame its description
 * lists; its index in g_sprite_things, -1 when it does not load. The
 * same path twice is one thing. */
static int sprite_thing_load(const char *path)
{
    char kind[32];
    const char *thing = NULL;
    if (!kind_thing(path, kind, sizeof kind, &thing)) {
        fprintf(stderr, "art: sprites.json: \"%s\" is not <kind>/<thing>\n",
                (path != NULL) ? path : "");
        return -1;
    }
    char json[160];
    snprintf(json, sizeof json, "assets/art/%s/%s/%s.json", kind, thing,
             thing);
    /* (build 197) By kind and thing: by the thing's name alone, the
     * battle's Neifirst was given the map's, which has no colours, and
     * drawn from her tiles. */
    for (int t = 0; t < g_sprite_thing_count; t++) {
        const SpriteThing *st = &g_sprite_things[t];
        if (st->count > 0 && strcmp(st->kind, kind) == 0
            && strcmp(st->frames[0].thing, thing) == 0) {
            return t;
        }
    }
    if (g_sprite_thing_count >= ART_THING_MAX) {
        fprintf(stderr, "art: more than %d sprite things; %s not loaded\n",
                ART_THING_MAX, path);
        return -1;
    }
    SpriteThing *st = &g_sprite_things[g_sprite_thing_count];
    if (!sprite_palette_read(st, json)) {
        /* (build 196) A mod's description refused as its frames would be
         * (picture_load_frame): the thing's folder set aside, the game's
         * own read in its place. */
        char folder[160];
        snprintf(folder, sizeof folder, "assets/art/%s/%s/", kind, thing);
        if (assetfs_mods_refused_under(folder) == 0
            || !sprite_palette_read(st, json)) {
            return -1;
        }
    }
    JsonValue *desc = json_parse_file(json);
    int count = (desc != NULL) ? json_length(json_get(desc, "frames")) : 0;
    json_free(desc);
    if (count <= 0) {
        fprintf(stderr, "art: %s has no \"frames\"\n", json);
        return -1;
    }
    st->frames = calloc((size_t)count, sizeof *st->frames);
    if (st->frames == NULL) {
        return -1;
    }
    for (int f = 0; f < count; f++) {
        if (!picture_load_frame(&st->frames[f], json, f)) {
            for (int g = 0; g < f; g++) {
                picture_free(&st->frames[g]);
            }
            free(st->frames);
            st->frames = NULL;
            return -1;
        }
        snprintf(st->frames[f].thing, sizeof st->frames[f].thing, "%s",
                 thing);
        snprintf(st->frames[f].kind, sizeof st->frames[f].kind, "%s",
                 kind);     /* (build 198) */
        /* (build 199) The colours it was made in: its own, or its
         * thing's. */
        Picture *fp = &st->frames[f];
        if (!fp->coloured && st->coloured) {
            fp->coloured = true;
            memcpy(fp->palette, st->palette, sizeof fp->palette);
        }
        fp->has_next = st->has_next;
        memcpy(fp->palette_next, st->palette_next, sizeof fp->palette_next);
    }
    st->count = count;
    snprintf(st->kind, sizeof st->kind, "%s", kind);
    return g_sprite_thing_count++;
}

bool art_sprites_load(void)
{
    art_sprites_free();
    JsonValue *root = json_parse_file("assets/art/sprites.json");
    if (root == NULL) {
        fprintf(stderr, "art: cannot read assets/art/sprites.json\n");
        return false;
    }
    bool ok = true;
    const JsonValue *party = json_get(root, "party");
    int m = 0;
    for (const JsonValue *p = (party != NULL) ? party->child : NULL;
         p != NULL && m < ART_PARTY; p = p->next, m++) {
        char path[64];
        snprintf(path, sizeof path, "party/%s",
                 (p->type == JSON_STRING) ? p->string : "");
        g_party_thing[m] = sprite_thing_load(path);
        ok = ok && g_party_thing[m] >= 0;
    }
    g_ring_thing = sprite_thing_load(json_str(root, "gaira_ring", NULL));
    ok = ok && g_ring_thing >= 0;
    const JsonValue *objects = json_get(root, "objects");
    for (const JsonValue *o = (objects != NULL) ? objects->child : NULL;
         o != NULL; o = o->next) {
        char *end = NULL;
        long id = strtol(o->key, &end, 10);
        /* (build 196) A thing, or a list of them, one a colour set. */
        bool list = o->type == JSON_ARRAY && json_length(o) > 0
                 && json_length(o) <= ART_COLOUR_SETS;
        if (end == o->key || *end != '\0' || id < 0 || id >= ART_OBJECT_IDS
            || (o->type != JSON_STRING && !list)) {
            fprintf(stderr, "art: sprites.json: object \"%s\" is not a "
                            "number naming a thing or up to %d\n", o->key,
                    ART_COLOUR_SETS);
            ok = false;
            continue;
        }
        const JsonValue *first = list ? o->child : o;
        for (const JsonValue *p = first; p != NULL;
             p = list ? p->next : NULL) {
            int t = sprite_thing_load((p->type == JSON_STRING) ? p->string
                                                               : NULL);
            ok = ok && t >= 0;
            if (t >= 0) {
                g_object_thing[id][g_object_things[id]++] = t;
            }
        }
    }
    /* (build 197) The monsters: their paths now, each thing the first
     * time a battle asks for it (art_monster_frame). */
    const JsonValue *monsters = json_get(root, "monsters");
    for (const JsonValue *o = (monsters != NULL) ? monsters->child : NULL;
         o != NULL; o = o->next) {
        char *end = NULL;
        long id = strtol(o->key, &end, 10);
        if (end == o->key || *end != '\0' || id < 0 || id >= ART_MONSTERS
            || o->type != JSON_STRING
            || strlen(o->string) >= sizeof g_monster_path[0]) {
            fprintf(stderr, "art: sprites.json: monster \"%s\" is not an "
                            "enemy's number naming a thing\n", o->key);
            ok = false;
            continue;
        }
        snprintf(g_monster_path[id], sizeof g_monster_path[id], "%s",
                 o->string);
        g_monster_thing[id] = MONSTER_UNTRIED;
    }
    /* (build 198) The party's battle poses and the effects: their paths
     * now, each thing the first time a battle asks for it. */
    const JsonValue *poses = json_get(root, "battle_party");
    int c = 0;
    for (const JsonValue *p = (poses != NULL) ? poses->child : NULL;
         p != NULL; p = p->next, c++) {
        if (c >= ART_PARTY || p->type != JSON_STRING
            || strlen(p->string) >= sizeof g_pose_path[0]) {
            fprintf(stderr, "art: sprites.json: battle_party %d is not a "
                            "character's thing\n", c);
            ok = false;
            continue;
        }
        snprintf(g_pose_path[c], sizeof g_pose_path[c], "%s", p->string);
        g_pose_thing[c] = MONSTER_UNTRIED;
    }
    const JsonValue *effects = json_get(root, "effects");
    for (const JsonValue *o = (effects != NULL) ? effects->child : NULL;
         o != NULL; o = o->next) {
        bool fits = g_effect_count < ART_EFFECT_MAPS
                 && strlen(o->key) < sizeof g_effect[0].map
                 && o->type == JSON_ARRAY && json_length(o) > 0
                 && json_length(o) <= ART_COLOUR_SETS;
        for (const JsonValue *p = fits ? o->child : NULL; p != NULL;
             p = p->next) {
            fits = p->type == JSON_STRING
                && strlen(p->string) < sizeof g_effect[0].path[0];
        }
        if (!fits) {
            fprintf(stderr, "art: sprites.json: effect \"%s\" is not a map "
                            "naming up to %d things\n", o->key,
                    ART_COLOUR_SETS);
            ok = false;
            continue;
        }
        EffectThings *e = &g_effect[g_effect_count++];
        snprintf(e->map, sizeof e->map, "%s", o->key);
        for (const JsonValue *p = o->child; p != NULL; p = p->next) {
            snprintf(e->path[e->things], sizeof e->path[0], "%s", p->string);
            e->thing[e->things++] = -1;
        }
    }
    json_free(root);
    return ok;
}

static const Picture *thing_frame(int thing, int frame)
{
    if (thing < 0 || thing >= g_sprite_thing_count || frame < 0
        || frame >= g_sprite_things[thing].count) {
        return NULL;
    }
    return &g_sprite_things[thing].frames[frame];
}

/* (build 199) The colours frame `p`'s pixels drawn `line_step` lines past
 * its own were made in, into `*made` (when `made` is not NULL): its
 * palette, or its next line's; NULL for a frame with none. */
static const Picture *with_made(const Picture *p, int line_step,
                                const Rgb8 **made)
{
    if (made != NULL) {
        *made = (p == NULL)                       ? NULL
              : (line_step == 0 && p->coloured)   ? p->palette
              : (line_step == 1 && p->has_next)   ? p->palette_next
              : NULL;
    }
    return p;
}

const Picture *art_party_frame(int member, int frame, const Rgb8 **made)
{
    return with_made((member >= 0 && member < ART_PARTY)
                     ? thing_frame(g_party_thing[member], frame) : NULL,
                     0, made);
}

const Picture *art_ring_frame(int line, bool flipped, const Rgb8 **made)
{
    return with_made(thing_frame(g_ring_thing, line * 2 + (flipped ? 1 : 0)),
                     0, made);
}

/* (build 196) The line holds a coloured thing's colours: entries 1-15
 * (0 is no colour, transparent). */
static bool colours_held(const Rgb8 *palette, const Rgb8 *line)
{
    for (int k = 1; k < PAL_ENTRIES; k++) {
        if (line[k].r != palette[k].r || line[k].g != palette[k].g
            || line[k].b != palette[k].b) {
            return false;
        }
    }
    return true;
}

static bool line_holds(const SpriteThing *st, const Rgb8 *line)
{
    return colours_held(st->palette, line);
}

const Picture *art_object_frame(int object, int frame, const Rgb8 *line,
                                const Rgb8 **made)
{
    if (object < 0 || object >= ART_OBJECT_IDS
        || g_object_things[object] == 0) {
        return with_made(NULL, 0, made);
    }
    for (int i = 0; i < g_object_things[object]; i++) {
        const SpriteThing *st = &g_sprite_things[g_object_thing[object][i]];
        if (!st->coloured || (line != NULL && line_holds(st, line))) {
            return with_made(thing_frame(g_object_thing[object][i], frame),
                             0, made);
        }
    }
    /* (build 199) No colouring's colours: the first thing's frame, drawn
     * through its entry map in the line's colours (every colouring of an
     * object has the same entries); until 199 NULL, the tiles. */
    g_colour_misses++;
    return with_made(thing_frame(g_object_thing[object][0], frame), 0, made);
}

const Picture *art_monster_frame(int enemy, int frame, int line_step,
                                 const Rgb8 *line, const Rgb8 **made)
{
    if (enemy < 0 || enemy >= ART_MONSTERS || g_monster_path[enemy][0] == 0) {
        return with_made(NULL, 0, made);
    }
    if (g_monster_thing[enemy] == MONSTER_UNTRIED) {
        g_monster_thing[enemy] = sprite_thing_load(g_monster_path[enemy]);
    }
    int t = g_monster_thing[enemy];
    if (t < 0 || t >= g_sprite_thing_count) {
        return with_made(NULL, 0, made);
    }
    const SpriteThing *st = &g_sprite_things[t];
    const Rgb8 *want = (line_step == 0 && st->coloured) ? st->palette
                     : (line_step == 1 && st->has_next) ? st->palette_next
                     : NULL;
    if (want == NULL || line == NULL || !colours_held(want, line)) {
        g_colour_misses++;      /* (build 199) drawn in the line's colours */
    }
    return with_made(thing_frame(t, frame), line_step, made);
}

/* (build 198) Thing `t` loaded and made in the colours `line` holds. */
static bool thing_held(int t, const Rgb8 *line)
{
    if (t < 0 || t >= g_sprite_thing_count) {
        return false;
    }
    const SpriteThing *st = &g_sprite_things[t];
    return st->coloured && line != NULL && line_holds(st, line);
}

const Picture *art_battle_party_frame(int character, int frame,
                                      const Rgb8 *line, const Rgb8 **made)
{
    if (character < 0 || character >= ART_PARTY
        || g_pose_path[character][0] == 0) {
        return with_made(NULL, 0, made);
    }
    if (g_pose_thing[character] == MONSTER_UNTRIED) {
        g_pose_thing[character] = sprite_thing_load(g_pose_path[character]);
    }
    int t = g_pose_thing[character];
    if (t < 0) {
        return with_made(NULL, 0, made);
    }
    if (!thing_held(t, line)) {
        g_colour_misses++;      /* (build 199) drawn in the line's colours */
    }
    return with_made(thing_frame(t, frame), 0, made);
}

const Picture *art_effect_frame(const char *map, int frame, const Rgb8 *line,
                                const Rgb8 **made)
{
    EffectThings *e = NULL;
    for (int i = 0; i < g_effect_count && e == NULL && map != NULL; i++) {
        e = (strcmp(g_effect[i].map, map) == 0) ? &g_effect[i] : NULL;
    }
    if (e == NULL) {
        return with_made(NULL, 0, made);
    }
    if (!e->tried) {
        e->tried = true;
        for (int k = 0; k < e->things; k++) {
            e->thing[k] = sprite_thing_load(e->path[k]);
        }
    }
    int first = -1;
    for (int k = 0; k < e->things; k++) {
        if (first < 0 && e->thing[k] >= 0) {
            first = e->thing[k];
        }
        if (thing_held(e->thing[k], line)) {
            return with_made(thing_frame(e->thing[k], frame), 0, made);
        }
    }
    if (first < 0) {
        return with_made(NULL, 0, made);
    }
    /* (build 199) No thing's colours: the first's frame, drawn through its
     * entry map in the line's colours; until 199 NULL, the tiles. */
    g_colour_misses++;
    return with_made(thing_frame(first, frame), 0, made);
}

/* The thing at `path`, loaded the first time it is asked for; -1 when it
 * does not load, said once. */
static int named_thing(const char *path)
{
    if (path == NULL || strlen(path) >= sizeof g_named[0].path) {
        return -1;
    }
    for (int i = 0; i < g_named_count; i++) {
        if (strcmp(g_named[i].path, path) == 0) {
            return g_named[i].thing;
        }
    }
    if (g_named_count >= ART_NAMED_THINGS) {
        return -1;
    }
    NamedThing *n = &g_named[g_named_count++];
    snprintf(n->path, sizeof n->path, "%s", path);
    n->thing = sprite_thing_load(path);
    return n->thing;
}

bool art_thing_load(const char *path)
{
    return named_thing(path) >= 0;
}

const Picture *art_thing_frame(const char *path, int frame, const Rgb8 *line,
                               const Rgb8 **made)
{
    int t = named_thing(path);
    if (t < 0) {
        return with_made(NULL, 0, made);
    }
    if (!thing_held(t, line)) {
        g_colour_misses++;      /* drawn in the line's colours */
    }
    return with_made(thing_frame(t, frame), 0, made);
}

unsigned long long art_colour_misses(void)
{
    return g_colour_misses;
}

/* ------------------------------------------------------------------ */
/* (build 206) The world maps' block sheets                           */
/* ------------------------------------------------------------------ */

#define ART_LEVELS       256    /* past any level number (101 levels) */
#define ART_LEVEL_SHEETS 64     /* a thing's frame each: 27 at build 205 */

/* Each (thing, frame) asked for, loaded or not: one that did not load
 * (`low` NULL) is said once, and not read again. */
static LevelSheet g_level_sheets[ART_LEVEL_SHEETS];
static int        g_level_sheet_count;
static char       g_level_thing[ART_LEVELS][32];
static bool       g_levels_read;

static void level_sheet_free(LevelSheet *s)
{
    free(s->low);
    free(s->over);
    free(s->entries);
    memset(s, 0, sizeof *s);
}

void art_levels_free(void)
{
    for (int i = 0; i < g_level_sheet_count; i++) {
        level_sheet_free(&g_level_sheets[i]);
    }
    g_level_sheet_count = 0;
    memset(g_level_thing, 0, sizeof g_level_thing);
    g_levels_read = false;
}

/* assets/art/levels/levels.json: each level's thing, by its number. */
static void levels_index_read(void)
{
    static const char INDEX[] = "assets/art/levels/levels.json";

    g_levels_read = true;
    JsonValue *root = json_parse_file(INDEX);
    const JsonValue *levels = json_get(root, "levels");
    if (levels == NULL || levels->type != JSON_OBJECT) {
        fprintf(stderr, "art: cannot read %s's \"levels\": the levels have "
                        "no sheets and are not drawn\n", INDEX);
        json_free(root);
        return;
    }
    for (const JsonValue *e = levels->child; e != NULL; e = e->next) {
        char *end = NULL;
        long  n   = strtol(e->key, &end, 10);
        const char *thing = (e->type == JSON_STRING) ? e->string : NULL;
        if (end == e->key || *end != '\0' || n < 0 || n >= ART_LEVELS
            || !thing_name(thing)) {
            fprintf(stderr, "art: %s: \"%s\" is not a level's number naming "
                            "a thing\n", INDEX, e->key);
            continue;
        }
        snprintf(g_level_thing[n], sizeof g_level_thing[n], "%s", thing);
    }
    json_free(root);
}

/* One of a sheet's two pictures, RGBA of the sheet's size; NULL, said on
 * stderr naming it, when it does not load or is another size. */
static u8 *level_picture_load(const char *json, const char *path, int w,
                              int h)
{
    PngRgba img;
    if (!png_load_rgba(&img, path)) {
        fprintf(stderr, "art: %s: its picture %s does not load\n", json,
                path);
        return NULL;
    }
    if (img.width != w || img.height != h) {
        fprintf(stderr, "art: %s is %dx%d, its description says %dx%d\n",
                path, img.width, img.height, w, h);
        png_rgba_free(&img);
        return NULL;
    }
    return img.rgba;    /* taken over: png_rgba_free not called */
}

/* The sheet's entry map: an indexed PNG of its size, each index a line *
 * 16 + entry, 0-63; NULL, said on stderr naming it, otherwise. */
static u8 *level_entries_load(const char *json, const char *path, int w,
                              int h)
{
    PngImage map;
    if (!png_load_indexed(&map, path)) {
        fprintf(stderr, "art: %s: its entry map %s does not load\n", json,
                path);
        return NULL;
    }
    bool good = map.width == w && map.height == h;
    if (!good) {
        fprintf(stderr, "art: %s is %dx%d, its sheet %dx%d\n", path,
                map.width, map.height, w, h);
    }
    for (int i = 0; good && i < w * h; i++) {
        if (map.px[i] >= PAL_TOTAL) {
            fprintf(stderr, "art: %s: index %u at (%d,%d) is past the "
                            "palette's 63\n", path, (unsigned)map.px[i],
                    i % w, i / w);
            good = false;
        }
    }
    if (!good) {
        png_free(&map);
        return NULL;
    }
    return map.px;      /* taken over: png_free not called */
}

/* assets/art/levels/<thing>/<thing>.json's frame `frame` into `s`; false,
 * said on stderr naming the file and why, for a description without its
 * "size", a "block" not [32, 32], an "across" and "blocks" that do not fit
 * the size, a "palette" not 64 colours, no such frame, or a frame's
 * picture or entry map that does not load or is another size. */
static bool level_sheet_read(LevelSheet *s, const char *thing, int frame)
{
    memset(s, 0, sizeof *s);
    char json[160];
    snprintf(json, sizeof json, "assets/art/levels/%s/%s.json", thing, thing);
    JsonValue *desc = json_parse_file(json);
    if (desc == NULL) {
        fprintf(stderr, "art: cannot read %s\n", json);
        return false;
    }
    bool ok = true;
    int  bw = 0, bh = 0;
    if (!json_pair(desc, "size", &s->w, &s->h) || s->w <= 0 || s->h <= 0) {
        fprintf(stderr, "art: %s has no \"size\": [w, h]\n", json);
        ok = false;
    }
    if (ok && (!json_pair(desc, "block", &bw, &bh)
               || bw != LEVEL_SHEET_BLOCK || bh != LEVEL_SHEET_BLOCK)) {
        fprintf(stderr, "art: %s: its \"block\" is not [%d, %d]\n", json,
                LEVEL_SHEET_BLOCK, LEVEL_SHEET_BLOCK);
        ok = false;
    }
    s->across = (int)json_int(desc, "across", 0);
    s->blocks = (int)json_int(desc, "blocks", 0);
    if (ok && (s->across <= 0 || s->blocks <= 0
               || s->across * LEVEL_SHEET_BLOCK > s->w
               || (s->blocks + s->across - 1) / s->across * LEVEL_SHEET_BLOCK
                  > s->h)) {
        fprintf(stderr, "art: %s: its \"across\" and \"blocks\" do not fit "
                        "its \"size\"\n", json);
        ok = false;
    }
    bool present = false;
    if (ok && !colours_read(desc, json, "palette", s->palette, PAL_TOTAL,
                            &present)) {
        ok = false;
    } else if (ok && !present) {
        fprintf(stderr, "art: %s has no \"palette\"\n", json);
        ok = false;
    }
    char key[12];
    snprintf(key, sizeof key, "%d", frame);
    const JsonValue *f = json_get(json_get(desc, "frames"), key);
    static const char *const PART[3] = { "file", "over", "entries" };
    char path[3][256];
    if (ok && f == NULL) {
        fprintf(stderr, "art: %s has no frame \"%s\"\n", json, key);
        ok = false;
    }
    const char *slash = strrchr(json, '/');
    int dir = (slash != NULL) ? (int)(slash - json) + 1 : 0;
    for (int i = 0; i < 3 && ok; i++) {
        const char *name = json_str(f, PART[i], NULL);
        if (!beside(name)) {
            fprintf(stderr, "art: %s: frame \"%s\" has no \"%s\" beside it\n",
                    json, key, PART[i]);
            ok = false;
        } else if (snprintf(path[i], sizeof path[i], "%.*s%s", dir, json,
                            name) >= (int)sizeof path[i]) {
            fprintf(stderr, "art: %s: the frame's path is too long\n", json);
            ok = false;
        }
    }
    json_free(desc);
    if (ok) {
        s->low     = level_picture_load(json, path[0], s->w, s->h);
        s->over    = level_picture_load(json, path[1], s->w, s->h);
        s->entries = level_entries_load(json, path[2], s->w, s->h);
        ok = s->low != NULL && s->over != NULL && s->entries != NULL;
    }
    if (!ok) {
        level_sheet_free(s);
        return false;
    }
    snprintf(s->thing, sizeof s->thing, "%s", thing);
    s->frame = frame;
    return true;
}

const LevelSheet *art_level_sheet(int level, int frame)
{
    if (!g_levels_read) {
        levels_index_read();
    }
    if (level < 0 || level >= ART_LEVELS || g_level_thing[level][0] == '\0') {
        return NULL;
    }
    const char *thing = g_level_thing[level];
    for (int i = 0; i < g_level_sheet_count; i++) {
        LevelSheet *s = &g_level_sheets[i];
        if (s->frame == frame && strcmp(s->thing, thing) == 0) {
            return (s->low != NULL) ? s : NULL;
        }
    }
    if (g_level_sheet_count >= ART_LEVEL_SHEETS) {
        return NULL;
    }
    LevelSheet *s = &g_level_sheets[g_level_sheet_count++];
    if (!level_sheet_read(s, thing, frame)) {
        /* A mod it refuses: the thing's folder set aside, the game's own
         * read in its place (picture_load_frame's way). */
        char folder[160];
        snprintf(folder, sizeof folder, "assets/art/levels/%s/", thing);
        if (assetfs_mods_refused_under(folder) == 0
            || !level_sheet_read(s, thing, frame)) {
            snprintf(s->thing, sizeof s->thing, "%s", thing);
            s->frame = frame;       /* remembered: not read again */
            return NULL;
        }
    }
    return s;
}

/* ------------------------------------------------------------------ */
/* (build 211) The windows' sheets: the font, the credits letters     */
/* ------------------------------------------------------------------ */

#define ART_WINDOW_SHEETS 8     /* 2 at build 210: the font and the
                                   credits letters */

/* Each thing asked for, loaded or not: one that did not load (`rgba`
 * NULL) is said once, and not read again. */
static CellSheet g_window_sheets[ART_WINDOW_SHEETS];
static int       g_window_sheet_count;

static void cell_sheet_free(CellSheet *s)
{
    free(s->rgba);
    free(s->entries);
    memset(s, 0, sizeof *s);
}

void art_windows_free(void)
{
    for (int i = 0; i < g_window_sheet_count; i++) {
        cell_sheet_free(&g_window_sheets[i]);
    }
    g_window_sheet_count = 0;
}

/* assets/art/windows/<thing>/<thing>.json's frame "1" into `s`; false,
 * said on stderr naming the file and why (art.h). */
static bool cell_sheet_read(CellSheet *s, const char *thing)
{
    memset(s, 0, sizeof *s);
    s->cleared_entry = -1;
    char json[160];
    snprintf(json, sizeof json, "assets/art/windows/%s/%s.json", thing, thing);
    JsonValue *desc = json_parse_file(json);
    if (desc == NULL) {
        fprintf(stderr, "art: cannot read %s\n", json);
        return false;
    }
    bool ok = true;
    int  cw = 0, ch = 0;
    if (!json_pair(desc, "size", &s->w, &s->h) || s->w <= 0 || s->h <= 0) {
        fprintf(stderr, "art: %s has no \"size\": [w, h]\n", json);
        ok = false;
    }
    if (ok && (!json_pair(desc, "cell", &cw, &ch) || cw != CELL_SHEET_PART
               || ch != CELL_SHEET_PART)) {
        fprintf(stderr, "art: %s: its \"cell\" is not [%d, %d]\n", json,
                CELL_SHEET_PART, CELL_SHEET_PART);
        ok = false;
    }
    s->across = (int)json_int(desc, "across", 0);
    s->cells  = (int)json_int(desc, "cells", 0);
    if (ok && (s->across <= 0 || s->cells <= 0
               || s->across * CELL_SHEET_PART > s->w
               || (s->cells + s->across - 1) / s->across * CELL_SHEET_PART
                  > s->h)) {
        fprintf(stderr, "art: %s: its \"across\" and \"cells\" do not fit "
                        "its \"size\"\n", json);
        ok = false;
    }
    const JsonValue *cleared = json_get(desc, "cleared_entry");
    if (ok && cleared != NULL) {
        if (cleared->type != JSON_NUMBER || cleared->number < 1
            || cleared->number >= PAL_ENTRIES
            || cleared->number != (double)(int)cleared->number) {
            fprintf(stderr, "art: %s: its \"cleared_entry\" is not an entry "
                            "1-15\n", json);
            ok = false;
        } else {
            s->cleared_entry = (int)cleared->number;
        }
    }
    bool present = false;
    if (ok && !palette_colours(desc, json, "palette", s->palette, &present)) {
        ok = false;
    } else if (ok && !present) {
        fprintf(stderr, "art: %s has no \"palette\"\n", json);
        ok = false;
    }
    const JsonValue *f = json_get(json_get(desc, "frames"), "1");
    static const char *const PART[2] = { "file", "entries" };
    char path[2][256];
    if (ok && f == NULL) {
        fprintf(stderr, "art: %s has no frame \"1\"\n", json);
        ok = false;
    }
    const char *slash = strrchr(json, '/');
    int dir = (slash != NULL) ? (int)(slash - json) + 1 : 0;
    for (int i = 0; i < 2 && ok; i++) {
        const char *name = json_str(f, PART[i], NULL);
        if (!beside(name)) {
            fprintf(stderr, "art: %s: frame \"1\" has no \"%s\" beside it\n",
                    json, PART[i]);
            ok = false;
        } else if (snprintf(path[i], sizeof path[i], "%.*s%s", dir, json,
                            name) >= (int)sizeof path[i]) {
            fprintf(stderr, "art: %s: the frame's path is too long\n", json);
            ok = false;
        }
    }
    json_free(desc);
    if (ok) {
        s->rgba    = level_picture_load(json, path[0], s->w, s->h);
        s->entries = (s->rgba != NULL)
                   ? index_map_load(json, path[1], "entry map", s->w, s->h)
                   : NULL;
        ok = s->rgba != NULL && s->entries != NULL;
    }
    if (!ok) {
        cell_sheet_free(s);
        return false;
    }
    snprintf(s->thing, sizeof s->thing, "%s", thing);
    return true;
}

const CellSheet *art_window_sheet(const char *thing)
{
    if (!thing_name(thing)) {
        return NULL;
    }
    for (int i = 0; i < g_window_sheet_count; i++) {
        CellSheet *s = &g_window_sheets[i];
        if (strcmp(s->thing, thing) == 0) {
            return (s->rgba != NULL) ? s : NULL;
        }
    }
    if (g_window_sheet_count >= ART_WINDOW_SHEETS) {
        return NULL;
    }
    CellSheet *s = &g_window_sheets[g_window_sheet_count++];
    if (!cell_sheet_read(s, thing)) {
        /* A mod it refuses: the thing's folder set aside, the game's own
         * read in its place (picture_load_frame's way). */
        char folder[160];
        snprintf(folder, sizeof folder, "assets/art/windows/%s/", thing);
        if (assetfs_mods_refused_under(folder) == 0
            || !cell_sheet_read(s, thing)) {
            snprintf(s->thing, sizeof s->thing, "%s", thing);
            return NULL;                /* remembered: not read again */
        }
    }
    return s;
}
