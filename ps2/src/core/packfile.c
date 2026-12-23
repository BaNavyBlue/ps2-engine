/* (build 216) Packs read and written (packfile.h). The reading is
 * assetfs.c's pack_open of builds 125-215, with a lookup by path beside
 * it: that one went through every file for each path asked for. */

#include "packfile.h"

#include <stdlib.h>
#include <string.h>

#define HEAD_BYTES 8            /* "PS2P" and the count */

static u32 get_u32(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16)
         | ((u32)p[3] << 24);
}

static void put_u32(u8 *p, u32 v)
{
    p[0] = (u8)v;
    p[1] = (u8)(v >> 8);
    p[2] = (u8)(v >> 16);
    p[3] = (u8)(v >> 24);
}

static unsigned hash_path(const char *path)
{
    unsigned h = 2166136261u;               /* FNV-1a */
    for (const char *p = path; *p != '\0'; p++) {
        h = (h ^ (unsigned char)*p) * 16777619u;
    }
    return h;
}

/* Where `path` is in the index, or the empty place it would take. */
static int *place(const PackFile *p, const char *path)
{
    unsigned mask = (unsigned)p->index_size - 1;
    unsigned at   = hash_path(path) & mask;
    while (p->index[at] != 0
           && strcmp(p->at[p->index[at] - 1].path, path) != 0) {
        at = (at + 1) & mask;
    }
    return &p->index[at];
}

bool packfile_open(PackFile *p, const u8 *bytes, size_t size)
{
    memset(p, 0, sizeof *p);
    if (size < HEAD_BYTES || memcmp(bytes, "PS2P", 4) != 0) {
        return false;
    }
    p->said = get_u32(bytes + 4);
    const u8 *at  = bytes + HEAD_BYTES;
    const u8 *end = bytes + size;

    /* As many entries as the pack says it has, but no more than could be
     * in it: a file takes 8 bytes at least. */
    u32 count = p->said;
    if (count > (u32)((size - HEAD_BYTES) / 8)) {
        count = (u32)((size - HEAD_BYTES) / 8);
    }
    int places = 16;
    while ((u32)places / 2 <= count) {
        places *= 2;
    }
    p->at         = calloc((count > 0) ? count : 1, sizeof *p->at);
    p->index      = calloc((size_t)places, sizeof *p->index);
    p->index_size = places;
    if (p->at == NULL || p->index == NULL) {
        packfile_close(p);
        return false;
    }
    u32 twice = 0;
    for (u32 i = 0; i < count; i++) {
        if (end - at < 2) {
            break;
        }
        size_t plen = (size_t)at[0] | ((size_t)at[1] << 8);
        at += 2;
        if (plen == 0 || (size_t)(end - at) < plen + 4
            || at[plen - 1] != '\0') {
            break;
        }
        PackEntry e;
        e.path = (const char *)at;
        at += plen;
        e.size = get_u32(at);
        at += 4;
        if ((size_t)(end - at) <= e.size) {
            break;
        }
        e.data = at;
        at += e.size + 1;

        int *where = place(p, e.path);
        if (*where != 0) {
            p->at[*where - 1] = e;
            twice++;
        } else {
            p->at[p->count++] = e;
            *where = p->count;
        }
    }
    p->said -= (twice < p->said) ? twice : p->said;
    return true;
}

const PackEntry *packfile_find(const PackFile *p, const char *path)
{
    if (p->count == 0) {
        return NULL;
    }
    int at = *place(p, path);
    return (at != 0) ? &p->at[at - 1] : NULL;
}

void packfile_close(PackFile *p)
{
    free(p->at);
    free(p->index);
    memset(p, 0, sizeof *p);
}

/* ---- writing ---- */

/* `more` bytes at the end, or NULL with o->failed. */
static u8 *room(PackOut *o, size_t more)
{
    if (o->len + more > o->cap) {
        size_t cap = (o->cap == 0) ? 1u << 20 : o->cap;
        while (cap < o->len + more) {
            cap *= 2;
        }
        u8 *grown = realloc(o->buf, cap);
        if (grown == NULL) {
            o->failed = true;
            return NULL;
        }
        o->buf = grown;
        o->cap = cap;
    }
    u8 *p = o->buf + o->len;
    o->len += more;
    return p;
}

void packout_add(PackOut *o, const char *path, const void *data, size_t size)
{
    size_t plen = strlen(path) + 1;
    if (plen > 0xFFFF || size > 0xFFFFFFFEu) {
        o->failed = true;
    }
    if (o->failed) {
        return;
    }
    if (o->len == 0) {
        u8 *head = room(o, HEAD_BYTES);
        if (head == NULL) {
            return;
        }
        memcpy(head, "PS2P", 4);
    }
    u8 *p = room(o, 2 + plen + 4 + size + 1);
    if (p == NULL) {
        return;
    }
    p[0] = (u8)plen;
    p[1] = (u8)(plen >> 8);
    memcpy(p + 2, path, plen);
    put_u32(p + 2 + plen, (u32)size);
    if (size > 0) {
        memcpy(p + 6 + plen, data, size);
    }
    p[6 + plen + size] = 0;
    o->count++;
    put_u32(o->buf + 4, o->count);
}

void packout_free(PackOut *o)
{
    free(o->buf);
    memset(o, 0, sizeof *o);
}
