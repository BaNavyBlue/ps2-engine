#ifndef PS2_TILESET_H
#define PS2_TILESET_H

#include "video.h"

/* A tileset is an indexed PNG: a grid of 8x8 tiles, row-major, in the
 * tileset's own order. The grid is padded to a full last row and the
 * padding tiles are blank, so the count comes out of the image
 * dimensions and nothing needs to record it.
 *
 * (build 214) The languages' faces (lang.c) are the only ones the game
 * reads: 256 glyphs a sheet. All its art was tilesets once, placed in a
 * pool that stood for the ROM's VRAM; it is pictures now
 * (docs/asset_format.md), and the pool and what filled it
 * (tileset_place, tileset_clear, DrawArtTiles2's tileset_place_clearing)
 * are gone. */

bool tileset_load(TileSet *ts, const char *path);
void tileset_free(TileSet *ts);

#endif /* PS2_TILESET_H */
