#include "assetfs.h"
#include "packfile.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Open addressing, linear probing. (build 197) Grown -- doubled and
 * filled again -- before it is half full: the tables here had fixed
 * sizes (8192 slots, 4096 pack files, 4096 mods looked for), and build
 * 197's monsters took the tree past 4,000 files, past the mods' table:
 * the files listed after the 4096th were never looked for in the mods
 * folder. None of the three has a size now. */
#define SLOTS_FIRST 8192

typedef struct {
    char  *path;
    u8    *data;
    size_t size;
} Entry;

/* (build 125) The pack (assetfs.h), linked in by `make dist`; its format
 * is packfile.h's (build 216). */
#ifdef PS2_PACKED
extern const u8 ps2_pack[];
extern const u8 ps2_pack_end[];
#endif

static PackFile g_pack;                 /* the one linked in */
static bool     g_pack_read;
static u32      g_pack_id;

/* (build 216) The picture pack, a file beside the others (assetfs.h):
 * looked for once, its bytes kept. */
static PackFile g_pictures;
static bool     g_pictures_read;

/* (build 138b) The mods folder (assetfs_set_mods). (build 138c) Every
 * build's, not only a packed one's: each asset path asked for is looked
 * for there once, and the answer kept -- the mod's bytes, or none (data
 * NULL, also once set aside). */
#define MODS_DIR_MAX 1024

typedef struct {
    char  *path;        /* "assets/..." */
    u8    *data;        /* the mod's bytes; NULL: no mod, or set aside */
    size_t size;
} Mod;

static char  g_mods_dir[MODS_DIR_MAX];
static Mod  *g_mods;                    /* (build 197) grown as asked */
static int   g_mod_count;
static int   g_mod_cap;
/* (build 197) Each path asked for to its answer: g_mods' index + 1, 0 an
 * empty place; open addressing, grown before it is half full. */
static int  *g_mod_index;
static int   g_mod_index_size;

static Entry *g_slot;                   /* (build 197) grown, SLOTS_FIRST */
static int    g_slot_count;             /* to start */
static int    g_files;
static size_t g_bytes;
static int    g_late;
static bool   g_preloaded;

static unsigned hash_path(const char *path)
{
    unsigned h = 2166136261u;               /* FNV-1a */
    for (const char *p = path; *p != '\0'; p++) {
        h = (h ^ (unsigned char)*p) * 16777619u;
    }
    return h;
}

/* The slot holding `path`, or the empty one where it would go; NULL with
 * no table yet (nothing stored). */
static Entry *find_slot(const char *path)
{
    if (g_slot == NULL) {
        return NULL;
    }
    unsigned mask = (unsigned)g_slot_count - 1;
    unsigned at   = hash_path(path) & mask;

    for (int probe = 0; probe < g_slot_count; probe++) {
        Entry *e = &g_slot[at];
        if (e->path == NULL || strcmp(e->path, path) == 0) {
            return e;
        }
        at = (at + 1) & mask;
    }
    return NULL;
}

/* (build 197) Room for one file more: the table made (SLOTS_FIRST), or
 * doubled and its files placed again once it would be half full. False
 * when the memory is not there (the table as it was). */
static bool slots_room(void)
{
    if (g_slot != NULL && (g_files + 1) * 2 <= g_slot_count) {
        return true;
    }
    int    count = (g_slot == NULL) ? SLOTS_FIRST : g_slot_count * 2;
    Entry *grown = calloc((size_t)count, sizeof *grown);
    if (grown == NULL) {
        return g_slot != NULL && g_files < g_slot_count - 1;
    }
    Entry *old       = g_slot;
    int    old_count = g_slot_count;
    g_slot       = grown;
    g_slot_count = count;
    for (int i = 0; i < old_count; i++) {
        if (old[i].path != NULL) {
            *find_slot(old[i].path) = old[i];
        }
    }
    free(old);
    return true;
}

/* The linked pack's index, read once. */
static void pack_open(void)
{
    if (g_pack_read) {
        return;
    }
    g_pack_read = true;
#ifdef PS2_PACKED
    size_t size = (size_t)(ps2_pack_end - ps2_pack);
    if (!packfile_open(&g_pack, ps2_pack, size)) {
        fprintf(stderr, "assetfs: the pack linked in is not one, or there "
                        "is no memory for its index\n");
        return;
    }
    u32 h = 2166136261u;
    for (const u8 *q = ps2_pack; q < ps2_pack_end; q++) {
        h = (h ^ *q) * 16777619u;
    }
    g_pack_id = h;
#endif
}

static bool read_file(const char *path, u8 **data, size_t *size);
static bool read_own(const char *path, u8 **data, size_t *size);
static Entry *store(const char *path);

/* (build 138b) "assets/" -- the part of a pack path the mods folder
 * stands for. */
#define MODS_ROOT     "assets/"
#define MODS_ROOT_LEN 7

/* (build 219) The folder the first start's files are in when it is not the
 * game's own (assetfs_set_made); "" when it is. */
#define MADE_DIR_MAX 1024

static char g_made_dir[MADE_DIR_MAX];

void assetfs_set_made(const char *dir)
{
    snprintf(g_made_dir, sizeof g_made_dir, "%s", (dir != NULL) ? dir : "");
}

const char *assetfs_made(void)
{
    return g_made_dir;
}

static bool there(const char *path)
{
    FILE *fh = fopen(path, "rb");
    if (fh == NULL) {
        return false;
    }
    fclose(fh);
    return true;
}

/* `path` in the made folder, into `out`: whether it is there. */
static bool in_made(const char *path, char *out, size_t n)
{
    if (g_made_dir[0] == '\0'
        || strncmp(path, MODS_ROOT, MODS_ROOT_LEN) != 0) {
        return false;
    }
    snprintf(out, n, "%s/%s", g_made_dir, path);
    return there(out);
}

bool assetfs_where(const char *path, char *out, size_t n)
{
    if (in_made(path, out, n)) {
        return true;
    }
    snprintf(out, n, "%s", path);
    return there(path);
}

void assetfs_set_mods(const char *dir)
{
    snprintf(g_mods_dir, sizeof g_mods_dir, "%s", (dir != NULL) ? dir : "");
}

/* (build 197) Where `path` is in the mods' index: its place, holding its
 * answer's number + 1, or the empty place (0) it would take. The index is
 * made, or doubled and filled again, before it would be half full with
 * one more; NULL when the memory is not there. */
static int *mod_place(const char *path)
{
    if (g_mod_index == NULL || (g_mod_count + 1) * 2 > g_mod_index_size) {
        int  size  = (g_mod_index == NULL) ? 2048 : g_mod_index_size * 2;
        int *grown = calloc((size_t)size, sizeof *grown);
        if (grown == NULL) {
            return NULL;
        }
        free(g_mod_index);
        g_mod_index      = grown;
        g_mod_index_size = size;
        unsigned mask = (unsigned)size - 1;
        for (int i = 0; i < g_mod_count; i++) {
            unsigned at = hash_path(g_mods[i].path) & mask;
            while (g_mod_index[at] != 0) {
                at = (at + 1) & mask;
            }
            g_mod_index[at] = i + 1;
        }
    }
    unsigned mask = (unsigned)g_mod_index_size - 1;
    unsigned at   = hash_path(path) & mask;
    while (g_mod_index[at] != 0
           && strcmp(g_mods[g_mod_index[at] - 1].path, path) != 0) {
        at = (at + 1) & mask;
    }
    return &g_mod_index[at];
}

/* (build 138c) The mod for an asset path: the file at the same place under
 * the mods folder, read the first time the path is asked for. NULL when
 * there is none, it was set aside, or there is no mods folder. */
static const Mod *mod_find(const char *path)
{
    if (g_mods_dir[0] == '\0'
        || strncmp(path, MODS_ROOT, MODS_ROOT_LEN) != 0) {
        return NULL;
    }
    int *place = mod_place(path);
    if (place == NULL) {
        return NULL;
    }
    if (*place != 0) {
        const Mod *known = &g_mods[*place - 1];
        return (known->data != NULL) ? known : NULL;
    }
    if (g_mod_count == g_mod_cap) {
        int  cap   = (g_mod_cap == 0) ? 1024 : g_mod_cap * 2;
        Mod *grown = realloc(g_mods, sizeof *grown * (size_t)cap);
        if (grown == NULL) {
            return NULL;
        }
        g_mods    = grown;
        g_mod_cap = cap;
    }
    size_t len  = strlen(path) + 1;
    char  *copy = malloc(len);
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, path, len);
    *place  = g_mod_count + 1;
    Mod *m  = &g_mods[g_mod_count++];
    m->path = copy;
    m->data = NULL;
    m->size = 0;
    char file[MODS_DIR_MAX + 512];
    snprintf(file, sizeof file, "%s/%s", g_mods_dir, path + MODS_ROOT_LEN);
    if (!read_file(file, &m->data, &m->size)) {
        m->data = NULL;
        m->size = 0;
    }
    return (m->data != NULL) ? m : NULL;
}

int assetfs_mods_count(void)
{
    int n = 0;
    for (int i = 0; i < g_mod_count; i++) {
        if (g_mods[i].data != NULL) {
            n++;
        }
    }
    return n;
}

const char *assetfs_mods_path(int i)
{
    for (int k = 0; k < g_mod_count; k++) {
        if (g_mods[k].data == NULL) {
            continue;
        }
        if (i == 0) {
            return g_mods[k].path;
        }
        i--;
    }
    return NULL;
}

/* (build 216) The picture pack's index, read once -- with none linked in,
 * whose files are whole. One that cannot be read is said and left: its
 * files are then looked for on disk, and named as they are missed. */
static void pictures_open(void)
{
    pack_open();
    if (g_pictures_read || g_pack.count > 0) {
        return;
    }
    g_pictures_read = true;
    u8    *bytes = NULL;
    size_t size  = 0;
    if (!read_own(ASSETFS_PICTURES, &bytes, &size)) {
        return;
    }
    if (!packfile_open(&g_pictures, bytes, size)) {
        fprintf(stderr, "assetfs: " ASSETFS_PICTURES " is not a pack of "
                        "pictures, or there is no memory for its index\n");
        free(bytes);
        return;
    }
    if ((u32)g_pictures.count != g_pictures.said) {
        fprintf(stderr, "assetfs: " ASSETFS_PICTURES " is cut short: %d of "
                        "its %u files are there (delete %s%sassets/"
                        "manifest.txt and start the game to make them "
                        "again)\n",
                g_pictures.count, (unsigned)g_pictures.said, g_made_dir,
                (g_made_dir[0] != '\0') ? "/" : "");
    }
}

/* The game's own bytes for `path` in the linked pack or the picture pack;
 * NULL when it is in neither. */
static const PackEntry *pack_entry_for(const char *path)
{
    pictures_open();
    const PackEntry *pe = packfile_find(&g_pack, path);
    return (pe != NULL) ? pe : packfile_find(&g_pictures, path);
}

const u8 *assetfs_pack_find(const char *path, size_t *size)
{
    /* (build 138c) A mod first, in every build: this is the reader the
     * song text, the instruments, the drums and the tables ask before
     * they read the disk themselves. */
    const Mod *m = mod_find(path);
    if (m != NULL) {
        if (size != NULL) {
            *size = m->size;
        }
        return m->data;
    }
    const PackEntry *pe = pack_entry_for(path);
    if (pe != NULL) {
        if (size != NULL) {
            *size = pe->size;
        }
        return pe->data;
    }
    /* (build 219) A file of the made folder's, which the reader asking
     * would not find where it looks next: held as the preloaded ones are.
     * As a rule it is one of them, and then the table is only read here:
     * COMPUTER PLAYS asks from a thread of its own. */
    if (g_made_dir[0] == '\0') {
        return NULL;
    }
    const Entry *e = find_slot(path);
    if (e == NULL || e->path == NULL) {
        char made[MADE_DIR_MAX + 512];
        e = in_made(path, made, sizeof made) ? store(path) : NULL;
    }
    if (e == NULL) {
        return NULL;
    }
    if (size != NULL) {
        *size = e->size;
    }
    return e->data;
}

static bool entry_of(const PackFile *p, int i, const char **path,
                     const u8 **data, size_t *size)
{
    if (i < 0 || i >= p->count) {
        return false;
    }
    *path = p->at[i].path;
    *data = p->at[i].data;
    *size = p->at[i].size;
    return true;
}

int assetfs_pack_count(void)
{
    pack_open();
    return g_pack.count;
}

bool assetfs_pack_entry(int i, const char **path, const u8 **data,
                        size_t *size)
{
    pack_open();
    return entry_of(&g_pack, i, path, data, size);
}

u32 assetfs_pack_id(void)
{
    pack_open();
    return g_pack_id;
}

int assetfs_pictures_count(void)
{
    pictures_open();
    return g_pictures.count;
}

bool assetfs_pictures_entry(int i, const char **path, const u8 **data,
                            size_t *size)
{
    pictures_open();
    return entry_of(&g_pictures, i, path, data, size);
}

static bool read_file(const char *path, u8 **data, size_t *size)
{
    FILE *fh = fopen(path, "rb");
    if (fh == NULL) {
        return false;
    }

    fseek(fh, 0, SEEK_END);
    long length = ftell(fh);
    fseek(fh, 0, SEEK_SET);

    u8 *buf = (length >= 0) ? malloc((size_t)length + 1) : NULL;
    bool ok = buf != NULL
           && fread(buf, 1, (size_t)length, fh) == (size_t)length;
    fclose(fh);

    if (!ok) {
        free(buf);
        return false;
    }
    buf[length] = '\0';
    *data = buf;
    *size = (size_t)length;
    return true;
}

/* (build 219) The game's own file at `path`: the made folder's, else the
 * game's. */
static bool read_own(const char *path, u8 **data, size_t *size)
{
    char at[MADE_DIR_MAX + 512];
    return read_file(in_made(path, at, sizeof at) ? at : path, data, size);
}

static Entry *store(const char *path)
{
    Entry *e = slots_room() ? find_slot(path) : NULL;
    if (e == NULL) {
        fprintf(stderr, "assetfs: no memory for the table at %s\n", path);
        return NULL;
    }
    if (e->path != NULL) {
        return e;
    }

    u8    *data = NULL;
    size_t size = 0;
    bool   read = false;                    /* read here: ours to free */
    const Mod *m = mod_find(path);          /* (build 138c) a mod first */
    const PackEntry *pe = (m == NULL) ? pack_entry_for(path) : NULL;
    if (m != NULL) {
        data = m->data;
        size = m->size;
    } else if (pe != NULL) {                /* (build 216) a picture */
        data = (u8 *)pe->data;
        size = pe->size;
    } else if (read_own(path, &data, &size)) {
        read = true;
    } else {
        return NULL;
    }

    size_t len = strlen(path) + 1;
    e->path = malloc(len);
    if (e->path == NULL) {
        if (read) {
            free(data);
        }
        return NULL;
    }
    memcpy(e->path, path, len);
    e->data = data;
    e->size = size;

    g_files++;
    g_bytes += size;
    return e;
}

/* (build 125) A pack file into the cache: its bytes where they are --
 * (build 138b) or its mod's. Neither is written or freed through the
 * cache. */
static void store_packed(int i)
{
    const PackEntry *pe = &g_pack.at[i];
    Entry *e = slots_room() ? find_slot(pe->path) : NULL;
    if (e == NULL || e->path != NULL) {
        return;
    }
    const Mod *m = mod_find(pe->path);
    e->path = (char *)pe->path;
    e->data = (m != NULL) ? m->data : (u8 *)pe->data;
    e->size = (m != NULL) ? m->size : pe->size;
    g_files++;
    g_bytes += e->size;
}

/* One mod set aside: the cache's copy back to the game's own -- the
 * pack's, or (a tree build, 138c) the file under assets/ -- said, and the
 * mod's bytes let go. */
static void set_aside(Mod *m)
{
    Entry *e = find_slot(m->path);
    if (e != NULL && e->path != NULL && e->data == m->data) {
        const PackEntry *pe = pack_entry_for(m->path);
        u8    *own  = NULL;
        size_t size = 0;
        if (pe != NULL) {
            own  = (u8 *)pe->data;
            size = pe->size;
        } else if (!read_own(m->path, &own, &size)) {
            own  = NULL;
            size = 0;
        }
        g_bytes = g_bytes - e->size + size;
        e->data = own;
        e->size = size;
    }
    fprintf(stderr, "mods: %s/%s set aside\n", g_mods_dir,
            m->path + MODS_ROOT_LEN);
    free(m->data);
    m->data = NULL;
    m->size = 0;
}

int assetfs_mods_drop(const char *prefix)
{
    int    dropped = 0;
    size_t len     = strlen(prefix);
    for (int i = 0; i < g_mod_count; i++) {
        Mod *m = &g_mods[i];
        if (m->data == NULL || strncmp(m->path, prefix, len) != 0) {
            continue;
        }
        set_aside(m);
        dropped++;
    }
    return dropped;
}

bool assetfs_mod_refused(const char *path)
{
    for (int i = 0; i < g_mod_count; i++) {
        Mod *m = &g_mods[i];
        if (m->data != NULL && strcmp(m->path, path) == 0) {
            set_aside(m);
            fprintf(stderr, "mods: it was refused (above); the game's own "
                            "%s is read in its place\n", path);
            return true;
        }
    }
    return false;
}

bool assetfs_is_mod(const char *path)
{
    return mod_find(path) != NULL;
}

int assetfs_mods_refused_under(const char *folder)
{
    int dropped = assetfs_mods_drop(folder);
    if (dropped > 0) {
        fprintf(stderr, "mods: refused (above); the game's own files in %s "
                        "are read in their place\n", folder);
    }
    return dropped;
}

bool assetfs_preload(const char *manifest_path)
{
    u8    *text = NULL;
    size_t size = 0;

    /* (build 125) The pack's files, the manifest's place: nothing read --
     * (build 138b) but the mods folder's, in place of theirs. */
    pack_open();
    if (g_pack.count > 0) {
        for (int i = 0; i < g_pack.count; i++) {
            store_packed(i);
        }
        g_preloaded = true;
        return true;
    }

    /* (build 216) The first start has made the picture pack since it was
     * looked for. */
    if (g_pictures.count == 0) {
        g_pictures_read = false;
    }

    if (!read_own(manifest_path, &text, &size)) {
        fprintf(stderr, "assetfs: no %s; assets will be read from disk as "
                        "they are first used (run `make manifest`)\n",
                manifest_path);
        return false;
    }

    const char *cursor = (const char *)text;
    char line[512];
    int  missing = 0;

    while (assetfs_next_line(&cursor, line, sizeof line)) {
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }
        if (store(line) == NULL) {
            missing++;
        }
    }
    free(text);

    if (missing != 0) {
        fprintf(stderr, "assetfs: %d files in %s could not be read; the "
                        "manifest is out of date\n", missing, manifest_path);
    }
    g_preloaded = true;
    return true;
}

const u8 *assetfs_get(const char *path, size_t *size)
{
    Entry *e = find_slot(path);

    if (e == NULL || e->path == NULL) {
        e = store(path);
        if (e == NULL) {
            return NULL;
        }
        g_late++;
        if (g_preloaded) {
            fprintf(stderr, "assetfs: %s was not preloaded; read from disk "
                            "now (run `make manifest`)\n", path);
        }
    }

    if (size != NULL) {
        *size = e->size;
    }
    return e->data;
}

bool assetfs_exists(const char *path)
{
    Entry *e = find_slot(path);
    if (e != NULL && e->path != NULL) {
        return true;
    }
    if (assetfs_pack_find(path, NULL) != NULL) {
        return true;
    }
    return there(path);
}

char *assetfs_copy_text(const char *path)
{
    size_t size = 0;
    const u8 *data = assetfs_get(path, &size);
    if (data == NULL) {
        return NULL;
    }

    char *copy = malloc(size + 1);
    if (copy != NULL) {
        memcpy(copy, data, size + 1);
    }
    return copy;
}

bool assetfs_next_line(const char **cursor, char *out, size_t cap)
{
    const char *p = *cursor;
    if (p == NULL || *p == '\0') {
        return false;
    }

    size_t n = 0;
    while (*p != '\0' && *p != '\n') {
        if (*p != '\r' && n + 1 < cap) {
            out[n++] = *p;
        }
        p++;
    }
    out[n] = '\0';

    if (*p == '\n') {
        p++;
    }
    *cursor = p;
    return true;
}

void assetfs_stats(int *files, size_t *bytes, int *late)
{
    if (files != NULL) {
        *files = g_files;
    }
    if (bytes != NULL) {
        *bytes = g_bytes;
    }
    if (late != NULL) {
        *late = g_late;
    }
}
