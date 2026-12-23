#ifndef PS2_PACKFILE_H
#define PS2_PACKFILE_H

#include "ps2_types.h"

#include <stddef.h>

/* (build 216) A pack: many files in one. The format is build 125's
 * (tools/make_pack.py; what `make dist` links into the program): "PS2P",
 * the count, then each file -- its path's length with the NUL (two bytes),
 * the path and its NUL, its size (four), its bytes and a NUL -- sizes
 * little-endian. Two packs are read: the one linked into the program, and
 * assets/art.pack, the pictures the first start makes (docs/first_start.md,
 * "The pictures in one file"). assetfs.c reads both; src/extract/ writes the
 * second. Standard C, no file touched here. */

typedef struct {
    const char *path;           /* in the pack's own bytes, as is data */
    const u8   *data;           /* a NUL after the last */
    size_t      size;
} PackEntry;

typedef struct {
    PackEntry *at;
    int        count;
    u32        said;            /* the files its header says it has: more
                                   than it holds when it was cut short */
    int       *index;           /* a path's place: at's number + 1, 0 an
                                   empty one; under half full */
    int        index_size;
} PackFile;

/* The index of the pack in bytes[0..size), which stay the caller's and must
 * outlive it. False when they are not a pack or there is no memory. One cut
 * short gives the files that are whole. A path that is there twice is one
 * file, the later one's bytes, as a file written twice is. */
bool packfile_open(PackFile *p, const u8 *bytes, size_t size);

/* The file at `path`, or NULL (also in a PackFile zeroed or not opened). */
const PackEntry *packfile_find(const PackFile *p, const char *path);

void packfile_close(PackFile *p);

/* A pack being written, in memory. */
typedef struct {
    u8    *buf;
    size_t len;
    size_t cap;
    u32    count;
    bool   failed;              /* a file did not fit: no memory, or a path
                                   or a size past the format's */
} PackOut;

/* One file more; the first makes the pack. */
void packout_add(PackOut *o, const char *path, const void *data, size_t size);
void packout_free(PackOut *o);

#endif /* PS2_PACKFILE_H */
