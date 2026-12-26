#ifndef PS2_UI_H
#define PS2_UI_H

#include "../core/video.h"

/* Phantasy Star II's interface is almost entirely bordered boxes with text
 * and a cursor, so that is what this layer provides. It draws through the
 * video layer like anything else -- no special-case blitting. */

typedef struct {
    int first_tile;   /* the ROM's tile number for the font's part 0 */
    int glyph_base;   /* added to a CHARSET value to reach the glyph tile;
                       * zero, since a CHARSET code is already the tile's
                       * index within FontsIconsArt. loc_980A builds the
                       * cell as `move.w $FFFFF72C.w, d6; move.b (a1)+, d6`
                       * with $FFFFF72C holding $8500 -- priority 1,
                       * palette 0, tile $500 -- so the code is added to
                       * the sheet's base and nothing else. */
    int digit_base;   /* CHARSET codes 1..10 are the digits, and they do
                       * NOT sit with the letters: FontsIconsArt has
                       * icons where glyph_base would put them, so
                       * '0'..'9' are tiles 118..127 instead. Digits add
                       * this base; everything else adds glyph_base. */
    u8  pal;          /* palette line used for text */
} Font;

/* Window frame tiles, at their literal indices within FontsIconsArt.
 * $B8..$BF form a complete box: corners, edges and both verticals. */
#define TILE_WIN_FILL   0x26
#define TILE_WIN_TL     0xB8
#define TILE_WIN_TOP    0xB9
#define TILE_WIN_TR     0xBA
#define TILE_WIN_LEFT   0xBB
#define TILE_WIN_RIGHT  0xBC
#define TILE_WIN_BL     0xBD
#define TILE_WIN_BOTTOM 0xBE
#define TILE_WIN_BR     0xBF

void ui_set_font(const Font *font);

void ui_text(Video *v, LayerId layer, int col, int row, u8 pal,
             const char *text);

#endif /* PS2_UI_H */
