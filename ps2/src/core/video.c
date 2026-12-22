#include "video.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void video_init(Video *v)
{
    memset(v, 0, sizeof *v);
    v->sprite_cap = MAX_SPRITES;
    v->plane_rows = PLANE_ROWS;
    v->backdrop   = 0;
    palette_clear(&v->palette);
}

void video_set_tile(Video *v, LayerId layer, int col, int row, Cell cell)
{
    /* The plane wraps, as the hardware nametable does. Clamping instead
     * silently dropped anything a scrolled screen placed past the edge:
     * a window opened relative to the camera straddles the wrap as soon
     * as the camera is far enough along. */
    v->plane[layer][row & (v->plane_rows - 1)][col & (PLANE_COLS - 1)] =
        cell;
}

void video_fill(Video *v, LayerId layer, Cell cell)
{
    for (int row = 0; row < PLANE_ROWS_MAX; row++) {
        for (int col = 0; col < PLANE_COLS; col++) {
            v->plane[layer][row][col] = cell;
        }
    }
}

void video_scroll(Video *v, LayerId layer, int x, int y)
{
    v->scroll_x[layer] = (s16)x;
    v->scroll_y[layer] = (s16)y;
}

void video_set_plane_rows(Video *v, int rows)
{
    v->plane_rows = (rows == PLANE_ROWS_MAX) ? PLANE_ROWS_MAX : PLANE_ROWS;
}

void video_pictures_clear(Video *v)
{
    v->picture_count  = 0;
    v->cell_art_count = 0;      /* (build 197) */
    v->level_sheet    = NULL;   /* (build 206) */
    v->level_hidden   = 0;
    for (int i = 0; i < VIDEO_SHEETS; i++) {
        v->sheets[i]      = NULL;   /* (build 211) */
        v->sheet_clear[i] = 0;
    }
    v->sheet_hidden   = 0;
    v->text_count     = 0;      /* (build 213) */
}

void video_sheet_set(Video *v, VideoSheetId id, const CellSheet *sheet,
                     bool cleared)
{
    if (id <= VIDEO_SHEET_NONE || id >= VIDEO_SHEETS) {
        return;
    }
    v->sheets[id]      = sheet;
    v->sheet_clear[id] = (sheet != NULL && cleared && sheet->cleared_entry > 0)
                       ? (u16)(1u << sheet->cleared_entry) : 0;
}

u16 video_text_add(Video *v, const VideoText *t)
{
    if (v->text_count >= VIDEO_TEXTS || t->face == NULL
        || t->face->tiles == NULL) {
        return 0;
    }
    VideoText *k = &v->texts[v->text_count++];
    *k = *t;
    int n = 0;
    for (int c = 0; c < VIDEO_TEXT_CELLS; c++) {
        while (n < k->count && k->glyph[n].x < (c + 1) * TILE_W) {
            n++;
        }
        k->upto[c] = (u8)n;
    }
    return (u16)v->text_count;
}

bool video_text_ink(const VideoText *t, int x, int y)
{
    if (x < 0 || x >= VIDEO_TEXT_CELLS * TILE_W) {
        return false;
    }
    /* The glyphs' left edges never fall along the line, so from the last
     * that starts in x's cell back, the first that ends at or before x has
     * only such before it. */
    for (int i = t->upto[x / TILE_W] - 1; i >= 0; i--) {
        int gx = x - t->glyph[i].x;
        if (gx < 0) {
            continue;
        }
        if (gx >= TILE_W) {
            return false;
        }
        if (t->glyph[i].code < t->face->count
            && t->face->tiles[t->glyph[i].code].px[y * TILE_W + gx] != 0) {
            return true;
        }
    }
    return false;
}

u8 video_cell_art_add(Video *v, const VideoCellArt *a)
{
    if (v->cell_art_count >= VIDEO_CELL_ARTS || a->art == NULL
        || a->art->rgba == NULL) {
        return 0;
    }
    v->cell_art[v->cell_art_count++] = *a;
    return (u8)v->cell_art_count;
}

bool video_picture_bind(Video *v, const VideoPicture *b)
{
    if (v->picture_count >= VIDEO_PICTURES_MAX || b->picture == NULL
        || b->picture->rgba == NULL || b->count == 0
        || b->layer >= LAYER_COUNT) {
        return false;
    }
    VideoPicture k = *b;
    /* The cells the picture has: a binding never reads past it. */
    int cols = (k.picture->w + TILE_W - 1) / TILE_W;
    int rows = (k.picture->h + TILE_H - 1) / TILE_H;
    if (k.col_lo < 0) {
        k.col_lo = 0;
    }
    if (k.row_lo < 0) {
        k.row_lo = 0;
    }
    if (k.col_hi > cols - 1) {
        k.col_hi = (s16)(cols - 1);
    }
    if (k.row_hi > rows - 1) {
        k.row_hi = (s16)(rows - 1);
    }
    if (k.col_lo > k.col_hi || k.row_lo > k.row_hi) {
        return false;
    }
    v->pictures[v->picture_count++] = k;
    return true;
}

void video_sprites_begin(Video *v)
{
    v->sprite_count = 0;
}

bool video_sprite_push(Video *v, const Sprite *s)
{
    if (v->sprite_count >= v->sprite_cap) {
        return false;
    }
    v->sprite[v->sprite_count++] = *s;
    return true;
}

/* (build 140) A pixel of a palette entry's colour goes into both planes:
 * its index, and its colour from `lut`, the frame's palette through the DAC
 * ladder (video.h). (build 214) A language's ink alone now (text_pixel):
 * until then a tile's pixels too. */
static void put_pixel(Framebuffer *fb, const Rgb8 *lut, int at, u8 index)
{
    fb->px[at]  = index;
    fb->rgb[at] = lut[index];
    fb->pic[at] = 0;
}

#define ENTRY_BIT(e) ((u64)1 << (e))

/* (build 142) The binding a plane cell's pixels take their colour from:
 * the latest whose layer, tile range and cells hold the cell at plane
 * column `col`, row `row`; -1 for none. `*pc`, `*pr` are the cell's place
 * in the picture, in cells. */
static int binding_at(const Video *v, LayerId layer, const Cell *cell,
                      int col, int row, int *pc, int *pr)
{
    for (int i = v->picture_count - 1; i >= 0; i--) {
        const VideoPicture *b = &v->pictures[i];
        if (b->layer != (u8)layer || cell->tile < b->first_tile
            || cell->tile - b->first_tile >= b->count) {
            continue;
        }
        int rc = ((col - b->col) % PLANE_COLS + PLANE_COLS) % PLANE_COLS;
        int rr = ((row - b->row) % v->plane_rows + v->plane_rows)
                 % v->plane_rows;
        if (rc < b->col_lo || rc > b->col_hi || rr < b->row_lo
            || rr > b->row_hi) {
            continue;
        }
        *pc = rc;
        *pr = rr;
        return i;
    }
    return -1;
}

/* (build 142) One pixel from a picture: the colour its picture has at the
 * place (alpha 0: nothing drawn; part alpha over what is under), or the
 * glow's where an effect has lit the pixel's entry; the index the tile's,
 * the palette path's reference (until 146a). `line` is the cell's palette
 * line. (build 146) The pixel's
 * entry for the glow is its slot map's (art.h), in the cell's palette
 * line: a picture without one, or a pixel its map leaves 0, no effect
 * recolours. Until 146 it was
 * the tile's index, which nothing but the radar's slot 5 was ever lit at
 * (counted over every route). (build 146a) There is no tile under a
 * picture now: the index plane takes that entry -- the cell's line and
 * the slot, 0 where none -- so it says which line the pixel is in (the
 * dream's fade by line reads it) and what an effect would write there;
 * `pic` says the colour is the picture's. */
static void picture_pixel(const Video *v, Framebuffer *fb, const Rgb8 *lut,
                          int binding, int at, int line, int x, int y)
{
    const Picture *p = v->pictures[binding].picture;
    if (x >= p->w || y >= p->h) {
        return;
    }
    size_t    i = (size_t)y * (size_t)p->w + (size_t)x;
    const u8 *q = p->rgba + i * 4;
    if (q[3] == 0) {
        return;
    }
    u8 slot  = (p->slots != NULL) ? p->slots[i] : 0;
    u8 entry = (u8)(line * PAL_ENTRIES | slot);
    Rgb8 c;
    if (slot != 0 && (v->colours.lit & ENTRY_BIT(entry)) != 0) {
        c = lut[entry];
    } else if (q[3] == 255) {
        c.r = q[0];
        c.g = q[1];
        c.b = q[2];
    } else {
        Rgb8 under = fb->rgb[at];
        c.r = (u8)((q[0] * q[3] + under.r * (255 - q[3]) + 127) / 255);
        c.g = (u8)((q[1] * q[3] + under.g * (255 - q[3]) + 127) / 255);
        c.b = (u8)((q[2] * q[3] + under.b * (255 - q[3]) + 127) / 255);
    }
    fb->px[at]  = entry;
    fb->rgb[at] = c;
    fb->pic[at] = (u8)(binding + 1);
    fb->picture_pixels++;
}

/* (build 197) The frame's RGBA at (x, y), NULL outside it. */
static const u8 *frame_at(const Picture *p, int x, int y)
{
    if (x < 0 || y < 0 || x >= p->w || y >= p->h) {
        return NULL;
    }
    return p->rgba + ((size_t)y * (size_t)p->w + (size_t)x) * 4;
}

static bool rgb_same(Rgb8 a, Rgb8 b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

/* (build 195; a function of its own since 197) One pixel of a frame
 * drawn over its tile -- a sprite's (draw_sprite_art) or a cell's: `idx`
 * the tile's index there, `line` the palette line it is drawn in, (x, y)
 * the place in frame `p`, `made` the colours the frame was made in for
 * that line (NULL: none). The index plane takes the tile's index where
 * the tile draws -- the palette path's reference -- and the colour plane
 * the frame's colour where the frame draws, so where the two disagree on
 * drawing the planes disagree, and the colour check says so.
 *
 * (build 199) The pixel's entry is the frame's entry map's (the tile's
 * index for a frame without one, while the tiles are drawn): where an
 * effect has lit it, the glow; where the line does not hold the colour
 * the frame was made in there (as loaded: a palette mod, a line not
 * loaded yet), the line's; else the frame's own. An entry map that said
 * otherwise than the tile was counted (`entry_strays`, through build 200).
 *
 * (build 201) The loader out: no tile under a frame. The frame alone says
 * where it draws (alpha), the index plane takes the line and its entry
 * map's entry (every frame of the game's has one; a mod's without one
 * shows its own colours always, at entry 0), and
 * `pic` marks the pixel a frame's, so the palette path shows the colour
 * plane's colour (fb_palette_colour). Through build 200 the tile gave the
 * index and the colour check held every entry map to it (`entry_strays`,
 * 0 on every uncovered tick of every route and of
 * tools/sprite_things_check.py's), so the index plane is what it was
 * wherever the screen shows anything. */
static void frame_pixel(const Video *v, Framebuffer *fb, const Rgb8 *lut,
                        int at, int line, const Picture *p, int x, int y,
                        const Rgb8 *made)
{
    const u8 *q = frame_at(p, x, y);
    if (q == NULL || q[3] == 0) {
        return;
    }
    u8 e = (p->entries != NULL)
         ? p->entries[(size_t)y * (size_t)p->w + (size_t)x] : 0;
    Rgb8 under = fb->rgb[at];
    int own = line * PAL_ENTRIES + e;
    Rgb8 c;
    if (e != 0 && (v->colours.lit & ENTRY_BIT(own)) != 0) {
        c = lut[own];
    } else if (e != 0 && made != NULL
               && !rgb_same(v->colours.picture[own], made[e])) {
        c = v->colours.picture[own];
    } else if (q[3] == 255) {
        c.r = q[0];
        c.g = q[1];
        c.b = q[2];
    } else {
        c.r = (u8)((q[0] * q[3] + under.r * (255 - q[3]) + 127) / 255);
        c.g = (u8)((q[1] * q[3] + under.g * (255 - q[3]) + 127) / 255);
        c.b = (u8)((q[2] * q[3] + under.b * (255 - q[3]) + 127) / 255);
    }
    fb->px[at]  = (u8)own;
    fb->rgb[at] = c;
    fb->pic[at] = FB_PIC_FRAME;
    fb->sprite_pixels++;
}

/* (build 206) One pixel of a level block's cell: the sheet's pixel at the
 * block's corner plus the cell's place in it plus (x, y), from the low
 * picture or the over one by the cell's priority (docs/asset_format.md,
 * step 4). The colour is the sprites' rule with the entry from the entry
 * map: the glow where an effect has lit it, the line's colour where the
 * line does not hold the colour the sheet was made in there (a palette
 * mod, a line loaded over the level), the sheet's own otherwise. A pixel
 * the reveal mask hides (`level_hidden`: the game over's erase) draws
 * nothing, as its tile's place erased did.
 *
 * Builds 206-207 drew it over its tile, as a sprite's frame was drawn in
 * builds 195-200: the index plane took the tile's index, and the colour
 * check counted each pixel whose entry map was not the tile's line and
 * index (`level_strays`: 0 on every uncovered tick of every route, and of
 * tools/level_sheets_check.py's, every block of every sheet).
 *
 * (build 208) The loader out: no tile under a level's cell. The sheet
 * alone says where it draws (alpha), and the index plane takes its entry
 * map's entry, line * 16 + entry -- the tile's line and index wherever the
 * screen shows anything, by the check above -- so the palette path draws
 * the level as before: through the live palette, from the entry map, which
 * is the sheet in its palette's colours. Unlike a sprite frame's pixel
 * (FB_PIC_FRAME), it is not marked in the picture plane: the colour check
 * still holds the sheet's colours to its entry map through the palette on
 * every tick, and the route shots stay indexed. */
static void sheet_pixel(const Video *v, Framebuffer *fb, const Rgb8 *lut,
                        int at, const Cell *cell, int x, int y)
{
    const LevelSheet *s = v->level_sheet;
    int sx = (cell->block % s->across) * LEVEL_SHEET_BLOCK
           + (cell->block_cell % 4) * TILE_W + x;
    int sy = (cell->block / s->across) * LEVEL_SHEET_BLOCK
           + (cell->block_cell / 4) * TILE_H + y;
    int hx = cell->flip_h ? TILE_W - 1 - x : x;
    int hy = cell->flip_v ? TILE_H - 1 - y : y;
    if (((v->level_hidden >> (hy * TILE_W + hx)) & 1) != 0
        || sx >= s->w || sy >= s->h) {
        return;
    }
    size_t    i = (size_t)sy * (size_t)s->w + (size_t)sx;
    const u8 *q = ((cell->prio != 0) ? s->over : s->low) + i * 4;
    if (q[3] == 0) {
        return;
    }
    u8   e     = s->entries[i];
    Rgb8 under = fb->rgb[at];
    Rgb8 c;
    if (e != 0 && (v->colours.lit & ENTRY_BIT(e)) != 0) {
        c = lut[e];
    } else if (e != 0 && !rgb_same(v->colours.picture[e], s->palette[e])) {
        c = v->colours.picture[e];
    } else if (q[3] == 255) {
        c.r = q[0];
        c.g = q[1];
        c.b = q[2];
    } else {
        c.r = (u8)((q[0] * q[3] + under.r * (255 - q[3]) + 127) / 255);
        c.g = (u8)((q[1] * q[3] + under.g * (255 - q[3]) + 127) / 255);
        c.b = (u8)((q[2] * q[3] + under.b * (255 - q[3]) + 127) / 255);
    }
    fb->px[at]  = e;
    fb->rgb[at] = c;
    fb->pic[at] = 0;
    fb->level_pixels++;
}

/* (build 211; a function of its own since 214) A windows' sheet's pixel at
 * (x, y) of its part `part`, the place in the part as the sheet holds it:
 * its RGBA, and its entry in `*e`. NULL where the sheet draws nothing:
 * transparent, or no such part. */
static const u8 *part_at(const CellSheet *s, int part, int x, int y, u8 *e)
{
    if (part < 0 || part >= s->cells) {
        return NULL;
    }
    int sx = (part % s->across) * CELL_SHEET_PART + x;
    int sy = (part / s->across) * CELL_SHEET_PART + y;
    size_t i = (size_t)sy * (size_t)s->w + (size_t)sx;
    *e = s->entries[i];
    return (s->rgba[i * 4 + 3] != 0) ? s->rgba + i * 4 : NULL;
}

/* (build 214) A sheet's pixel `q` in the sheet's own colours over what is
 * under it, by its alpha. */
static Rgb8 part_over(const u8 *q, Rgb8 under)
{
    Rgb8 c;
    c.r = (u8)((q[0] * q[3] + under.r * (255 - q[3]) + 127) / 255);
    c.g = (u8)((q[1] * q[3] + under.g * (255 - q[3]) + 127) / 255);
    c.b = (u8)((q[2] * q[3] + under.b * (255 - q[3]) + 127) / 255);
    return c;
}

/* (build 211) One pixel of a windows' sheet's part (Cell's and Sprite's
 * `sheet`; docs/asset_format.md, step 5): (x, y) the pixel's place in the
 * part as the sheet holds it -- before the cell's or the sprite's flip, as
 * a tile's -- `line` the palette line it is drawn in, `hidden` the reveal
 * mask (bit y * 8 + x draws nothing: the game over's erase). A pixel of
 * the entry the sheet is placed with cleared (Video's `sheet_clear`) draws
 * nothing, as the cleared tile's did. The colour is the sprites' rule with
 * the entry from the sheet's entry map: the glow where an effect has lit
 * it, the line's colour where the line does not hold the colour the sheet
 * was made in there (the battle's line 0, whose entry 6 the field's is
 * not; the credits letters' lower case in line 1; a palette mod), the
 * sheet's own otherwise.
 *
 * Builds 211-213 drew it over its tile, the reference, as the level sheets
 * were drawn in builds 206-207: the index plane took the tile's index, and
 * a pixel where the two disagreed was counted (`sheet_strays`: 0 on every
 * tick of every route, and of tools/window_parts_check.py's, every part of
 * both sheets on every screen that shows windows).
 *
 * (build 214) The loader out: no tile under a window. The sheet alone says
 * where it draws, and the index plane takes its entry, line * 16 + entry
 * -- the tile's index, by the check above. As a level sheet's pixel (208),
 * it is not marked in the picture plane: the palette path draws the entry
 * map through the live palette, and the colour check still holds the
 * sheet's colours to it on every tick. A part of a sheet the frame does
 * not name draws nothing (counted). */
static void part_pixel(const Video *v, Framebuffer *fb, const Rgb8 *lut,
                       int at, int id, int part, int line, int x, int y,
                       u64 hidden)
{
    const CellSheet *s = (id < VIDEO_SHEETS) ? v->sheets[id] : NULL;
    if (s == NULL) {
        fb->part_no_sheet++;
        return;
    }
    u8 e = 0;
    const u8 *q = part_at(s, part, x, y, &e);
    if (q == NULL || ((hidden >> (y * TILE_W + x)) & 1) != 0
        || ((v->sheet_clear[id] >> e) & 1) != 0) {
        return;
    }
    int  own = line * PAL_ENTRIES + e;
    Rgb8 c   = part_over(q, fb->rgb[at]);
    if (e != 0 && (v->colours.lit & ENTRY_BIT(own)) != 0) {
        c = lut[own];
    } else if (e != 0 && !rgb_same(v->colours.picture[own], s->palette[e])) {
        c = v->colours.picture[own];
    }
    fb->px[at]  = (u8)own;
    fb->rgb[at] = c;
    fb->pic[at] = 0;
    fb->sheet_pixels[id]++;
}

void fb_overlay_part(Framebuffer *fb, const CellSheet *s, int part, int x0,
                     int y0)
{
    for (int i = 0; s != NULL && i < TILE_W * TILE_H; i++) {
        int px = x0 + i % TILE_W;
        int py = y0 + i / TILE_W;
        u8  e  = 0;
        const u8 *q = part_at(s, part, i % TILE_W, i / TILE_W, &e);
        if (q == NULL || px < 0 || px >= SCREEN_W || py < 0
            || py >= SCREEN_H) {
            continue;
        }
        int  at    = py * SCREEN_W + px;
        Rgb8 menus = cram_to_rgb8(fb->overlay[e]);
        fb->rgb[at] = (e != 0 && !rgb_same(menus, s->palette[e]))
                    ? menus : part_over(q, fb->rgb[at]);
        fb->px[at]  = (u8)(FB_OVERLAY_BASE + e);
        fb->pic[at] = 0;
    }
}

/* One pixel of a plane's cell, at column `col` and row `row` of the plane:
 * (x, y) the pixel's place in the cell as the screen shows it, `at` its
 * place in the frame. (build 214) A cell draws what it names -- a frame, a
 * level's block, a windows' sheet's part -- or the picture bound over it;
 * one with none of them draws nothing. Until then such a cell was drawn
 * from its tile, in a pool of the ROM's 2,048; nothing is placed there any
 * more, and the pool is gone. */
static void cell_pixel(const Video *v, Framebuffer *fb, const Rgb8 *lut,
                       LayerId layer, bool pictures, const Cell *cell,
                       int col, int row, int x, int y, int at)
{
    /* The pixel's place in the tile before the cell's flip: the reveal
     * masks', and a windows' sheet's part's. */
    int hx = cell->flip_h ? TILE_W - 1 - x : x;
    int hy = cell->flip_v ? TILE_H - 1 - y : y;

    /* (build 197) A cell that names its frame (VideoCellArt): the frame's
     * colour over the tile's index, as a sprite's; a pixel the reveal mask
     * hides draws nothing. (build 201) The frame alone: its tile is not
     * read. */
    if (cell->art != 0 && cell->art <= v->cell_art_count) {
        const VideoCellArt *a = &v->cell_art[cell->art - 1];
        if (((a->hidden >> (hy * TILE_W + hx)) & 1) != 0) {
            return;
        }
        int dc = ((col - a->col) % PLANE_COLS + PLANE_COLS) % PLANE_COLS;
        int dr = ((row - a->row) % v->plane_rows + v->plane_rows)
                 % v->plane_rows;
        frame_pixel(v, fb, lut, at, cell->pal, a->art,
                    a->art_x + dc * TILE_W + x, a->art_y + dr * TILE_H + y,
                    a->art_made);
        return;
    }
    /* (build 206) A level block's cell: from the level's sheet. (build 208)
     * The sheet alone: its tile is not read, and with no sheet named it
     * draws nothing (counted). */
    if (cell->from_block) {
        if (v->level_sheet != NULL) {
            sheet_pixel(v, fb, lut, at, cell, x, y);
        } else {
            fb->level_no_sheet++;
        }
        return;
    }
    /* (build 211) A windows' sheet's part. (build 214) The sheet alone:
     * its tile is not read. */
    if (cell->sheet != VIDEO_SHEET_NONE) {
        part_pixel(v, fb, lut, at, cell->sheet, cell->part, cell->pal, hx, hy,
                   v->sheet_hidden);
        return;
    }
    if (pictures) {
        int pc = 0;
        int pr = 0;
        int b  = binding_at(v, layer, cell, col, row, &pc, &pr);
        /* (build 151) A pixel the reveal mask hides draws nothing: its
         * place in the tile, before the flip. */
        if (b >= 0
            && ((v->pictures[b].hidden >> (hy * TILE_W + hx)) & 1) == 0) {
            picture_pixel(v, fb, lut, b, at, cell->pal, pc * TILE_W + x,
                          pr * TILE_H + y);
        }
    }
}

/* (build 213) The ink of the line of text a cell names (Cell's `text`),
 * over what the cell itself drew there: in the cell's palette line at the
 * ink's entry, its colour the line's (the glow's where an effect has lit
 * it), as the windows' own letters are coloured. The game over's erase
 * takes the places it takes from the letters' tiles: `sheet_hidden`, as a
 * part's (part_pixel). Until build 213 it took the paper alone, and a
 * language's names stood lit through the dissolve and faded with the
 * floor. */
static void text_pixel(const Video *v, Framebuffer *fb, const Rgb8 *lut,
                       const Cell *cell, int col, int x, int y, int at)
{
    if (((v->sheet_hidden >> (y * TILE_W + x)) & 1) != 0) {
        return;
    }
    const VideoText *t = &v->texts[cell->text - 1];
    int tc = ((col - t->col) % PLANE_COLS + PLANE_COLS) % PLANE_COLS;
    if (!video_text_ink(t, tc * TILE_W + x, y)) {
        return;
    }
    put_pixel(fb, lut, at, (u8)(cell->pal * PAL_ENTRIES + VIDEO_TEXT_INK));
    fb->text_pixels++;
}

static void draw_plane(const Video *v, Framebuffer *fb, const Rgb8 *lut,
                       LayerId layer, bool want_prio)
{
    /* Planes wrap, as the hardware nametable does. */
    const int plane_w = PLANE_COLS * TILE_W;
    const int plane_h = v->plane_rows * TILE_H;

    /* (build 142) Only a layer with a picture bound looks for one. */
    bool pictures = false;
    for (int i = 0; i < v->picture_count; i++) {
        if (v->pictures[i].layer == (u8)layer) {
            pictures = true;
        }
    }

    for (int py = 0; py < SCREEN_H; py++) {
        int wy = ((py + v->scroll_y[layer]) % plane_h + plane_h) % plane_h;
        int row = wy / TILE_H;

        for (int px = 0; px < SCREEN_W; px++) {
            int wx = ((px + v->scroll_x[layer]) % plane_w + plane_w) % plane_w;
            int col = wx / TILE_W;
            const Cell *cell = &v->plane[layer][row][col];

            if ((bool)cell->prio != want_prio) {
                continue;
            }
            int at = py * SCREEN_W + px;
            cell_pixel(v, fb, lut, layer, pictures, cell, col, row,
                       wx % TILE_W, wy % TILE_H, at);
            if (cell->text != 0 && cell->text <= v->text_count) {
                text_pixel(v, fb, lut, cell, col, wx % TILE_W, wy % TILE_H,
                           at);
            }
        }
    }
}

/* (build 195) A sprite that names its frame (Sprite's `art`): each pixel's
 * colour from the frame where the frame draws, its index from the tile
 * where the tile draws -- the palette path's reference -- so where the
 * two disagree on drawing the planes disagree, and the colour check says
 * so. A pixel whose entry an effect has lit shows the glow, as the
 * tile's would; one the reveal mask hides draws nothing. (build 201) The
 * frame alone, through its entry map (frame_pixel): its tiles are not
 * read. */
static void draw_sprite_art(const Video *v, Framebuffer *fb, const Rgb8 *lut,
                            const Sprite *s)
{
    const Picture *p = s->art;
    int w = s->w * TILE_W;
    int h = s->h * TILE_H;

    for (int dy = 0; dy < h; dy++) {
        int py = s->y + dy;
        if (py < 0 || py >= SCREEN_H) {
            continue;
        }
        for (int dx = 0; dx < w; dx++) {
            int px = s->x + dx;
            if (px < 0 || px >= SCREEN_W) {
                continue;
            }
            int sx = s->flip_h ? (w - 1 - dx) : dx;
            int sy = s->flip_v ? (h - 1 - dy) : dy;
            int bit = (sy % TILE_H) * TILE_W + sx % TILE_W;
            if (((s->hidden >> bit) & 1) != 0) {
                continue;
            }
            frame_pixel(v, fb, lut, py * SCREEN_W + px, s->pal, p,
                        s->art_x + dx, s->art_y + dy, s->art_made);
        }
    }
}

/* (build 211) A sprite of a windows' sheet's parts (Sprite's `sheet`). */
static void draw_sprite_parts(const Video *v, Framebuffer *fb,
                              const Rgb8 *lut, const Sprite *s)
{
    int w = s->w * TILE_W;
    int h = s->h * TILE_H;

    for (int dy = 0; dy < h; dy++) {
        int py = s->y + dy;
        if (py < 0 || py >= SCREEN_H) {
            continue;
        }

        for (int dx = 0; dx < w; dx++) {
            int px = s->x + dx;
            if (px < 0 || px >= SCREEN_W) {
                continue;
            }

            /* Source pixel within the sprite, before per-tile addressing. */
            int sx = s->flip_h ? (w - 1 - dx) : dx;
            int sy = s->flip_v ? (h - 1 - dy) : dy;

            /* The parts run down each column, as a sprite's tiles do. */
            int k = (sx / TILE_W) * s->h + (sy / TILE_H);
            part_pixel(v, fb, lut, py * SCREEN_W + px, s->sheet, s->part + k,
                       s->pal, sx % TILE_W, sy % TILE_H,
                       v->sheet_hidden | s->hidden);
        }
    }
}

/* A sprite draws its frame, or its sheet's parts; (build 214) one that
 * names neither draws nothing, as such a cell (cell_pixel). */
static void draw_sprite(const Video *v, Framebuffer *fb, const Rgb8 *lut,
                        const Sprite *s)
{
    if (s->art != NULL) {
        draw_sprite_art(v, fb, lut, s);
    } else if (s->sheet != VIDEO_SHEET_NONE) {
        draw_sprite_parts(v, fb, lut, s);
    }
}

static void draw_sprites(const Video *v, Framebuffer *fb, const Rgb8 *lut,
                         bool want_prio)
{
    /* Later entries draw over earlier ones, matching link-field order. */
    for (int i = v->sprite_count - 1; i >= 0; i--) {
        if ((bool)v->sprite[i].prio != want_prio) {
            continue;
        }
        draw_sprite(v, fb, lut, &v->sprite[i]);
    }
}

/* ------------------------------------------------------------------ */
/* (build 141) The colour path: the palette operations on both paths    */
/* ------------------------------------------------------------------ */

#define NOT_LOADED   0xFFFF     /* no Cram has bit 0 set */

static void picture_entry(Video *v, int e, Cram c)
{
    v->colours.picture[e] = cram_to_rgb8(c);
    v->colours.lit &= ~ENTRY_BIT(e);
}

void video_colours_clear(Video *v, Palette *dest)
{
    palette_clear(dest);
    for (int e = 0; e < PAL_TOTAL; e++) {
        v->colours.picture[e] = cram_to_rgb8(0);
    }
    v->colours.lit = 0;
}

/* palette_load_entry into a palette of NOT_LOADED words: the entries it
 * wrote are the ones that changed. */
static bool load_marked(Palette *tmp, int line, int index)
{
    for (int e = 0; e < PAL_TOTAL; e++) {
        tmp->entry[e] = NOT_LOADED;
    }
    return palette_load_entry(tmp, line, index);
}

bool video_colours_load(Video *v, Palette *dest, int line, int index)
{
    Palette tmp;
    if (!load_marked(&tmp, line, index)) {
        return false;
    }
    for (int e = 0; e < PAL_TOTAL; e++) {
        if (tmp.entry[e] != NOT_LOADED) {
            dest->entry[e] = tmp.entry[e];
            picture_entry(v, e, tmp.entry[e]);
        }
    }
    return true;
}

void video_colours_copy(Video *v, Palette *dest, const Palette *src,
                        int line, int lines)
{
    for (int e = line * PAL_ENTRIES;
         e < (line + lines) * PAL_ENTRIES && e < PAL_TOTAL; e++) {
        dest->entry[e] = src->entry[e];
        picture_entry(v, e, src->entry[e]);
    }
}

void video_colours_set(Video *v, Palette *dest, int entry, Cram c)
{
    if (entry < 0 || entry >= PAL_TOTAL) {
        return;
    }
    dest->entry[entry] = c;
    picture_entry(v, entry, c);
}

void video_glow(Video *v, int entry, Cram c)
{
    if (entry < 0 || entry >= PAL_TOTAL) {
        return;
    }
    v->palette.entry[entry] = c;
    v->colours.glow[entry]  = cram_to_rgb8(c);
    v->colours.lit         |= ENTRY_BIT(entry);
}

bool video_glow_load(Video *v, int line, int index)
{
    Palette tmp;
    if (!load_marked(&tmp, line, index)) {
        return false;
    }
    for (int e = 0; e < PAL_TOTAL; e++) {
        if (tmp.entry[e] != NOT_LOADED) {
            video_glow(v, e, tmp.entry[e]);
        }
    }
    return true;
}

void video_backdrop(Video *v, Cram c)
{
    video_glow(v, 0, c);
}

static Rgb8 entry_colour(const VideoColours *k, int e)
{
    return ((k->lit & ENTRY_BIT(e)) != 0) ? k->glow[e] : k->picture[e];
}

const Rgb8 *video_line_colours(const Video *v, int line)
{
    return (line >= 0 && line < PAL_LINES)
         ? &v->colours.picture[line * PAL_ENTRIES] : NULL;
}

bool video_backdrop_is(const Video *v, Cram c)
{
    Rgb8 a = entry_colour(&v->colours, 0);
    Rgb8 b = cram_to_rgb8(c);
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

void video_target_from_shown(Video *v, Palette *target)
{
    palette_copy(target, &v->palette);
    for (int e = 0; e < PAL_TOTAL; e++) {
        v->colours.picture[e] = entry_colour(&v->colours, e);
    }
    v->colours.lit = 0;
}

static void fade_clear(VideoColours *k)
{
    memset(&k->fade, 0, sizeof k->fade);
    memset(&k->under, 0, sizeof k->under);
    k->covered = false;
}

void video_shown_from_target(Video *v, const Palette *target)
{
    palette_copy(&v->palette, target);
    v->colours.lit = 0;
    fade_clear(&v->colours);
}

void video_fade_begin(Video *v, VideoFx kind, u8 lines)
{
    for (int e = 0; e < PAL_TOTAL; e++) {
        if ((lines & (1u << (e / PAL_ENTRIES))) == 0) {
            continue;
        }
        if (kind == VIDEO_FX_FROM_BLACK) {
            v->palette.entry[e] = 0;
        } else if (kind == VIDEO_FX_FROM_WHITE) {
            v->palette.entry[e] = 0xEEE;
        }
    }
    VideoColours *k = &v->colours;
    fade_clear(k);
    k->fade.kind  = kind;
    k->fade.step  = 0;
    k->fade.lines = lines;
}

/* What a whole-frame effect leaves the screen when it shows one colour
 * everywhere: a fade out finished, the white field, a fade in not yet
 * begun. */
static bool fade_cover(const VideoColours *k, Rgb8 *out)
{
    const VideoFade *f = &k->fade;
    if (f->lines != VIDEO_LINES_ALL) {
        return false;
    }
    bool black = (f->kind == VIDEO_FX_TO_BLACK && f->step >= VIDEO_FADE_STEPS)
              || (f->kind == VIDEO_FX_FROM_BLACK && f->step == 0);
    bool white = (f->kind == VIDEO_FX_TO_WHITE && f->step >= VIDEO_FADE_STEPS)
              || (f->kind == VIDEO_FX_FROM_WHITE && f->step == 0)
              || f->kind == VIDEO_FX_WHITE;
    if (!black && !white) {
        return false;
    }
    *out = cram_to_rgb8(black ? 0x000 : 0xEEE);
    return true;
}

/* A fade out starts from what is shown: the frame as composed, the screen
 * all one colour, or the frame under an effect not finished. */
static void fade_out_begin(VideoColours *k, VideoFx kind)
{
    Rgb8 cover;
    if (fade_cover(k, &cover)) {
        fade_clear(k);
        k->covered = true;
        k->cover   = cover;
    } else if (k->fade.kind == VIDEO_FX_NONE) {
        fade_clear(k);
    } else {
        static bool told;
        if (!told && (k->under.kind != VIDEO_FX_NONE || k->covered)) {
            told = true;
            fprintf(stderr, "video: a fade out over two unfinished effects; "
                            "the colour path keeps the later\n");
        }
        k->under   = k->fade;
        k->covered = false;
    }
    k->fade.kind  = kind;
    k->fade.step  = 0;
    k->fade.lines = VIDEO_LINES_ALL;
}

void video_fade_step(Video *v, VideoFx kind, const Palette *target)
{
    switch (kind) {
        case VIDEO_FX_TO_BLACK: {
            palette_fade_out_step(&v->palette);
            break;
        }
        case VIDEO_FX_FROM_BLACK: {
            palette_fade_in_step(&v->palette, target);
            break;
        }
        case VIDEO_FX_TO_WHITE: {
            palette_fade_to_white_step(&v->palette);
            break;
        }
        case VIDEO_FX_FROM_WHITE: {
            palette_fade_from_white_step(&v->palette, target);
            break;
        }
        default: {
            return;
        }
    }

    VideoColours *k = &v->colours;
    bool out = (kind == VIDEO_FX_TO_BLACK || kind == VIDEO_FX_TO_WHITE);
    if (out && (k->fade.kind != kind || k->fade.step >= VIDEO_FADE_STEPS)) {
        fade_out_begin(k, kind);
    } else if (!out && k->fade.kind != kind) {
        static bool told;
        if (!told) {
            told = true;
            fprintf(stderr, "video: a fade in stepped with no begin\n");
        }
        u8 lines = VIDEO_LINES_ALL;
        fade_clear(k);
        k->fade.kind  = kind;
        k->fade.lines = lines;
    }
    if (k->fade.step < VIDEO_FADE_STEPS) {
        k->fade.step++;
    }
    /* A fade in at its last step shows the pictures as they are. */
    if (!out && k->fade.step >= VIDEO_FADE_STEPS) {
        fade_clear(k);
    }
}

void video_flash_white(Video *v)
{
    for (int e = 0; e < PAL_TOTAL; e++) {
        v->palette.entry[e] = 0xEEE;
    }
    VideoColours *k = &v->colours;
    fade_clear(k);
    k->fade.kind  = VIDEO_FX_WHITE;
    k->fade.lines = VIDEO_LINES_ALL;
}

/* The fades as colour maths (docs/palette_effects.md section 2): each
 * channel's level on the DAC ladder (colour_level), stepped one level a
 * frame toward the far end, one channel after another in the ROM's order;
 * a channel takes as many frames as whole levels it has to go. `from` is
 * where the fade starts, `to` where it ends. */
static Rgb8 stepped(Rgb8 from, Rgb8 to, const int order[3], int step)
{
    float f[3] = { colour_level(from.r), colour_level(from.g),
                   colour_level(from.b) };
    float t[3] = { colour_level(to.r), colour_level(to.g),
                   colour_level(to.b) };
    float out[3];
    for (int n = 0; n < 3; n++) {
        int   ch   = order[n];
        float d    = t[ch] - f[ch];
        float dist = (d < 0.0f) ? -d : d;
        int   need = (int)ceilf(dist - 1e-4f);
        if (step >= need) {
            out[ch] = t[ch];
            step   -= need;
        } else {
            out[ch] = f[ch] + ((d < 0.0f) ? -(float)step : (float)step);
            step    = 0;
        }
    }
    Rgb8 c;
    c.r = level_colour(out[0]);
    c.g = level_colour(out[1]);
    c.b = level_colour(out[2]);
    return c;
}

static const int RED_FIRST[3]  = { 0, 1, 2 };
static const int BLUE_FIRST[3] = { 2, 1, 0 };

/* One effect on one pixel: `shown` is what the pixel shows before it (a
 * fade out starts from it), `own` its picture's colour (a fade in comes
 * up to it). */
static Rgb8 fx_apply(const VideoFade *f, Rgb8 shown, Rgb8 own)
{
    Rgb8 black = cram_to_rgb8(0x000);
    Rgb8 white = cram_to_rgb8(0xEEE);
    switch (f->kind) {
        case VIDEO_FX_TO_BLACK: {
            return stepped(shown, black, RED_FIRST, f->step);
        }
        case VIDEO_FX_FROM_BLACK: {
            return stepped(black, own, BLUE_FIRST, f->step);
        }
        case VIDEO_FX_TO_WHITE: {
            return stepped(shown, white, RED_FIRST, f->step);
        }
        case VIDEO_FX_FROM_WHITE: {
            return stepped(white, own, BLUE_FIRST, f->step);
        }
        case VIDEO_FX_WHITE: {
            return white;
        }
        default: {
            return shown;
        }
    }
}

/* The whole-frame effect on the colour plane, pixel by pixel, after the
 * pictures are composed and before the port's own overlay. Which picture
 * a pixel belongs to, for an effect on one picture (the dream's), is its
 * palette line while the art is indexed. */
static void frame_effect(const Video *v, Framebuffer *fb)
{
    const VideoColours *k = &v->colours;
    if (k->fade.kind == VIDEO_FX_NONE) {
        return;
    }
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        u8   bit  = (u8)(1u << ((fb->px[i] / PAL_ENTRIES) & 3));
        Rgb8 own  = fb->rgb[i];
        Rgb8 c    = own;
        if (k->under.kind != VIDEO_FX_NONE && (k->under.lines & bit) != 0) {
            c = fx_apply(&k->under, c, own);
        }
        if ((k->fade.lines & bit) != 0) {
            if (k->covered) {
                c = k->cover;
            }
            c = fx_apply(&k->fade, c, own);
        }
        fb->rgb[i] = c;
    }
}

void video_compose(const Video *v, Framebuffer *fb)
{
    /* (build 141) The colour path's colours: each entry's picture colour,
     * or its glow where an effect has lit it -- never the live palette. */
    Rgb8 lut[PAL_TOTAL];
    for (int i = 0; i < PAL_TOTAL; i++) {
        lut[i] = entry_colour(&v->colours, i);
    }

    memset(fb->px, v->backdrop, sizeof fb->px);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        fb->rgb[i] = lut[v->backdrop % PAL_TOTAL];
    }
    /* (build 142) Which pictures this frame's pixels came from. */
    memset(fb->pic, 0, sizeof fb->pic);
    for (int i = 0; i < VIDEO_PICTURES_MAX; i++) {
        fb->pictures[i] = (i < v->picture_count) ? v->pictures[i].picture
                                                 : NULL;
    }
    fb->picture_pixels = 0;
    fb->sprite_pixels  = 0;     /* (build 195) */
    fb->level_pixels   = 0;     /* (build 206) */
    fb->level_no_sheet = 0;     /* (build 208) */
    memset(fb->sheet_pixels, 0, sizeof fb->sheet_pixels);  /* (build 211) */
    fb->part_no_sheet  = 0;     /* (build 214) */
    fb->text_pixels    = 0;     /* (build 213) */

    draw_plane(v, fb, lut, LAYER_B, false);
    draw_plane(v, fb, lut, LAYER_A, false);
    draw_sprites(v, fb, lut, false);
    draw_plane(v, fb, lut, LAYER_B, true);
    draw_plane(v, fb, lut, LAYER_A, true);
    draw_sprites(v, fb, lut, true);

    frame_effect(v, fb);
}

FbDraw fb_draw_from_env(void)
{
    /* (build 141) The colour plane is the one shown; the palette path is
     * the reference, PS2_DRAW=palette. */
    const char *v = getenv("PS2_DRAW");
    if (v != NULL && strcmp(v, "palette") == 0) {
        return FB_DRAW_PALETTE;
    }
    return FB_DRAW_COLOUR;
}

Rgb8 fb_palette_colour(const Framebuffer *fb, const Palette *pal, int i)
{
    /* (build 146a) A picture's pixel has no tile and no palette entry
     * behind it: its colour is the colour plane's. (build 201) A sprite
     * frame's (FB_PIC_FRAME) the same. */
    if (fb->pic[i] != 0) {
        return fb->rgb[i];
    }
    int  idx  = fb->px[i];
    Cram cram = (idx < PAL_TOTAL)
              ? pal->entry[idx]
              : fb->overlay[(idx - FB_OVERLAY_BASE) % PAL_ENTRIES];
    return cram_to_rgb8(cram);
}

int fb_colour_differs(const Framebuffer *fb, const Palette *pal, int *first)
{
    /* The 80 colours once, as fb_palette_colour gives each. */
    Rgb8 lut[FB_INDICES];
    for (int i = 0; i < FB_INDICES; i++) {
        lut[i] = cram_to_rgb8((i < PAL_TOTAL) ? pal->entry[i]
                                              : fb->overlay[i - FB_OVERLAY_BASE]);
    }

    int n = 0;
    if (first != NULL) {
        *first = -1;
    }
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        if (fb->pic[i] != 0) {
            continue;       /* (build 146a) as fb_palette_colour */
        }
        Rgb8 want = lut[fb->px[i] % FB_INDICES];
        Rgb8 got  = fb->rgb[i];
        if (want.r != got.r || want.g != got.g || want.b != got.b) {
            if (n == 0 && first != NULL) {
                *first = i;
            }
            n++;
        }
    }
    return n;
}
