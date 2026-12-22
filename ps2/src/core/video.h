#ifndef PS2_VIDEO_H
#define PS2_VIDEO_H

#include "art.h"
#include "palette.h"
#include "ps2_types.h"

/* This is a semantic layer, not a VDP emulation. There are no VRAM
 * addresses, no control-port write pairs and no DMA queue: ported game code
 * says what it wants drawn and the compositor works out the pixels.
 *
 * What is kept from the hardware model is the palette: four lines of
 * sixteen entries, entry 0 transparent. The original implements every
 * fade, flash and colour cycle as arithmetic on palette entries, so every
 * pixel keeps its entry beside its colour (Framebuffer's `px` and `rgb`)
 * and those routines port directly.
 *
 * (build 214) There is no tile art here: everything drawn is a picture
 * (docs/asset_format.md) -- a scene's or a portrait's bound over a plane's
 * cells (VideoPicture), a sprite's or a monster's frame, a level's block, a
 * windows' sheet's part, a language's glyph. Until then what no picture
 * covered was drawn from a pool of 8x8 tiles, the ROM's 2,048, which build
 * by build held less. */

#define TILE_W       8
#define TILE_H       8
#define PLANE_COLS      64
#define PLANE_ROWS      32  /* the scroll size register as VDPSetupArray
                               leaves it ($9001): 64x32, every screen but
                               one */
#define PLANE_ROWS_MAX  64  /* $9011: 64x64, which the ending screen sets
                               for its credits (EndingScreen, ps2.asm:10795)
                               and puts back at its last button */
#define MAX_SPRITES  80   /* the original's own software cap (sprite_count) */

/* An 8x8 tile of 4-bit indices, one byte per pixel for straightforward
 * addressing: (build 214) a language's face's glyphs, alone
 * (VideoText). */
typedef struct {
    u8 px[TILE_W * TILE_H];
} Tile;

typedef struct {
    Tile *tiles;
    int   count;
} TileSet;

typedef enum {
    LAYER_B = 0,   /* background plane */
    LAYER_A = 1,   /* foreground plane */
    LAYER_COUNT
} LayerId;

/* (build 211) The windows' sheets a cell or a sprite can name its part of
 * (art.h's CellSheet; docs/asset_format.md, step 5): the font, and the
 * ending's credits letters. */
typedef enum {
    VIDEO_SHEET_NONE = 0,
    VIDEO_SHEET_FONT,       /* assets/art/windows/font */
    VIDEO_SHEET_CREDITS,    /* assets/art/windows/credits_letters */
    VIDEO_SHEETS
} VideoSheetId;

typedef struct {
    u16  tile;       /* the ROM's tile number: what a picture bound over
                        the cell finds it by (VideoPicture), and which the
                        game over's erase reaches. (build 214) No tile is
                        drawn from it. */
    u8   pal    : 2; /* palette line */
    u8   prio   : 1; /* draws above sprites that lack priority */
    u8   flip_h : 1;
    u8   flip_v : 1;
    /* (build 211) The windows' sheet (VideoSheetId) the cell is a part of,
     * and the part, `part` -- the font's as the window maps and the text
     * number it, the credits letters' by letter -- as a level cell names
     * its block. The compositor takes its pixels' colours from the sheet
     * (Video's `sheets`) at the part, through the cell's flip, and (builds
     * 211-213) the index from the tile, the palette path the reference
     * (docs/asset_format.md, step 5). (build 214) The sheet alone: the
     * index its entry map's. VIDEO_SHEET_NONE: anything else. */
    u8   sheet  : 2;
    /* (build 206) A level block's cell (core/level.c's level_draw_plane):
     * `block` the block it is a cell of, `block_cell` its place in it (row
     * * 4 + column). The compositor takes its pixels' colours from the
     * level's sheet (Video's `level_sheet`) at the block's corner plus the
     * cell's place -- the sheet has the flips and the lines already -- and
     * (builds 206-207) the index from the tile, the palette path the
     * reference (docs/asset_format.md, step 4). (build 208) The sheet
     * alone: the index its entry map's, the tile not read -- `tile`, the
     * block's word, is kept as the game's. 0: a cell of anything else (a
     * window's, a picture's). */
    u8   from_block : 1;
    /* (build 197) The frame the cell shows, as a sprite's `art`: the
     * number + 1 of this frame's VideoCellArt (below) that names the
     * picture and where the cell is in it; 0, none. */
    u8   art;
    u16  block;
    u8   block_cell;
    u16  part;       /* (build 211) the sheet's part, above */
    /* (build 213) A line of a proportional language's text over the cell:
     * the number + 1 of this frame's VideoText (below), whose glyphs' ink
     * is drawn over whatever the cell itself draws -- the paper: the
     * font's part under it. 0: none. */
    u16  text;
} Cell;

typedef struct {
    s16 x, y;        /* pixel position, top-left */
    u16 tile;        /* the ROM's first tile number, a Cell's `tile` */
    u8  w, h;        /* size in tiles */
    u8  pal    : 2;
    u8  prio   : 1;
    u8  flip_h : 1;
    u8  flip_v : 1;
    /* (build 195) The frame the sprite shows (docs/asset_format.md, step
     * 3): the thing's picture as the screen shows it, `art_x`, `art_y`
     * the place in it of the sprite's top-left pixel -- the frame's anchor
     * plus the piece's offset from the object's place. The compositor
     * takes each pixel's colour from it, unflipped (the picture is drawn
     * as seen), and (until build 201, below) its index from the tile: the
     * palette path was the reference, and tools/colour_check.py held the
     * frame to the tiles. NULL: none. `hidden` is the reveal mask, as a
     * VideoPicture's: bit y * 8 + x a tile's pixel [x, y] before the
     * flip, which draws nothing (the game over's erase).
     *
     * (build 199) Each pixel's entry is the frame's entry map's (art.h),
     * and `art_made` the sixteen colours the frame was made in for the
     * line the sprite is drawn in (art.h's frame calls give it): the pixel
     * shows its own colour while the line holds the colour it was made in
     * at its entry, the line's colour otherwise (a palette mod, a line not
     * loaded yet, a battle's first tick from the field), and an effect's
     * glow where one has lit its entry. NULL: its own colour always. The
     * colour check counted each pixel whose entry map was not its tile's
     * (Framebuffer's `entry_strays`, through build 200).
     *
     * (build 201) The loader out: a sprite that names its frame is its
     * frame alone. Its tiles are not read -- the sprite art is no longer
     * placed in the tile pool -- so the frame says where the sprite draws
     * (alpha) and its entry map each pixel's entry: the index plane takes
     * line * 16 + entry, `pic` marks the pixel a frame's (FB_PIC_FRAME),
     * and the palette path shows its colour plane's colour, as a
     * picture's since 146a. `tile`, `w` and `h` still say the piece's size
     * and its place in the frame; the tile number is the game's word,
     * kept for the reveal mask's test (game over's erase). */
    const Picture *art;
    s16 art_x, art_y;
    u64 hidden;
    const Rgb8 *art_made;
    /* (build 211) A sprite made of a windows' sheet's parts (the menus'
     * lamp, the "more" triangle, the name entry's cursors: the font's), as
     * a plane cell names its part (Cell's `sheet`): `part` the first, a
     * W x H sprite taking W * H parts in the order it takes tiles, down
     * each column. (build 214) A sprite that names neither a frame nor a
     * sheet draws nothing. */
    u8  sheet;
    u16 part;
} Sprite;

/* Indices FB_OVERLAY_BASE and up are the port's own overlay (the Escape
 * menu): drawn after video_compose, looked up in `overlay` rather than the
 * game's palette. The game's palette is never touched for it, so nothing
 * the game drew changes colour while the menu is up. video_compose only
 * ever writes indices below PAL_TOTAL. */
#define FB_OVERLAY_BASE PAL_TOTAL
#define FB_INDICES      (PAL_TOTAL + PAL_ENTRIES)

/* (build 140) The colour plane, `rgb`: each pixel's colour, written beside
 * its index by everything that writes `px` (video_compose, the Escape
 * menu's overlay), so a frame exists as colour as well as indices (full
 * colour's step 2, docs/palette_effects.md). While the art is indexed, a
 * pixel's colour is its index's colour in the palette the frame is
 * composed with -- the game's live palette, or `overlay` -- through the DAC
 * ladder (cram_to_rgb8): what the palette path shows, decided when the
 * frame is composed instead of at the platform. The platforms and the
 * route shots draw from either (PS2_DRAW=colour); the palette path is the
 * one shown. (build 141, said here in 145) Since 141 the colour plane is
 * made from the colour path (VideoColours, below), never read from the
 * live palette, and it is the one the platforms show (fb_draw_from_env);
 * PS2_DRAW=palette shows the palette path. The route shots stay the
 * palette path's unless PS2_DRAW=colour. */
#define VIDEO_PICTURES_MAX 8

/* (build 142) Each pixel's picture, `pic`: 0 when its colour came from a
 * tile through the colour path's palette (or the backdrop, or the
 * overlay), else the number + 1 of the binding (VideoPicture, below) whose
 * picture gave it -- `pictures` says which picture each was this frame.
 * `picture_pixels` counts them: route_probe's colour check reports it, so
 * a route shows its pictures were drawn and not left to their tiles.
 * (build 201) FB_PIC_FRAME: the pixel is a sprite frame's (a Sprite's or
 * a VideoCellArt's `art`), with no tile behind it; `sprite_pixels` counts
 * them. Any `pic` but 0 has its colour in the colour plane alone. */
#define FB_PIC_FRAME 0xFF

typedef struct {
    u8   px[SCREEN_W * SCREEN_H];   /* 0..PAL_TOTAL-1 the game's, then the
                                       overlay's 16 */
    Rgb8 rgb[SCREEN_W * SCREEN_H];  /* (build 140) the colour plane */
    Cram overlay[PAL_ENTRIES];      /* set by whoever draws overlay pixels */
    u8   pic[SCREEN_W * SCREEN_H];  /* (build 142) the picture, by binding;
                                       (201) FB_PIC_FRAME a frame's */
    const Picture *pictures[VIDEO_PICTURES_MAX];
    u32  picture_pixels;
    u32  sprite_pixels;             /* (build 195) colours from frames */
    /* (build 206) The level blocks' cells: `level_pixels` the pixels drawn
     * from the level's sheet. (Builds 206-207 counted `level_strays`, those
     * whose entry map was not the index of the tile under them, and
     * `level_tile_pixels`, a block's pixels drawn from its tile for want of
     * a sheet.) (build 208) `level_no_sheet`: a block's pixels on screen
     * while no sheet was named, which draw nothing -- there are no tiles
     * under a level now. */
    u32  level_pixels;
    u32  level_no_sheet;
    /* (build 211) The cells and sprites drawn from a windows' sheet
     * (Cell's and Sprite's `sheet`): `sheet_pixels` the pixels drawn from
     * each, by VideoSheetId (0 unused). (Builds 211-213 counted
     * `sheet_strays`, those where the sheet and the tile under it
     * disagreed.) (build 214) `part_no_sheet`: a part's pixels on screen
     * while its sheet was not named, which draw nothing -- there are no
     * tiles under a window now. */
    u32  sheet_pixels[VIDEO_SHEETS];
    u32  part_no_sheet;
    /* (build 213) The pixels a proportional language's glyphs inked
     * (Cell's `text`). */
    u32  text_pixels;
} Framebuffer;

/* (build 140) Which plane a platform or a shot draws the frame from:
 * FB_DRAW_PALETTE, the index plane through the palette (the way every
 * build to 140 drew), or FB_DRAW_COLOUR, the colour plane as it is.
 * fb_draw_from_env reads PS2_DRAW ("colour" or "palette"); (build 141)
 * unset is the colour plane, the one shown, and the platforms say on
 * stderr when it is the palette path. The route probe keeps the palette
 * path's indexed PNGs for its shots unless PS2_DRAW=colour. */
typedef enum {
    FB_DRAW_PALETTE = 0,
    FB_DRAW_COLOUR  = 1
} FbDraw;

FbDraw fb_draw_from_env(void);

/* (build 140) The colour the palette path gives pixel `i`: the index's
 * entry in `pal` (or the overlay's), through cram_to_rgb8. What the
 * colour plane must hold; fb_colour_differs counts the pixels where it
 * does not (and gives the first through `first`, -1 when none). (build
 * 146a) A pixel a picture drew (`pic`) has no entry behind it: the palette
 * path gives the colour plane's colour there, and fb_colour_differs
 * passes it by -- the pictures have no tiles to be held to any more; the
 * frames' colours hash (route_probe) held them to the tiles' last. (build
 * 201) A sprite frame's pixel (FB_PIC_FRAME) the same. */
Rgb8 fb_palette_colour(const Framebuffer *fb, const Palette *pal, int i);
int  fb_colour_differs(const Framebuffer *fb, const Palette *pal,
                       int *first);

/* (build 214) Part `part` of a windows' sheet into the finished frame as
 * the port's own overlay (the Escape menu), its top left at (x0, y0): the
 * index plane its entries in the overlay's line, the colour plane the
 * sheet's own colours while `overlay` (set by the caller first) holds the
 * colours the sheet was made in, `overlay`'s otherwise -- a window's rule
 * (part_pixel), so a painted font is the menu's too. A NULL sheet draws
 * nothing. Until build 214 the menu drew the font's tiles itself. */
void fb_overlay_part(Framebuffer *fb, const CellSheet *s, int part, int x0,
                     int y0);

/* (build 141) The whole-frame effects (docs/palette_effects.md section 2),
 * worked out on the colour plane from each pixel's colour and the step:
 * the four 21-frame fades, one channel of a colour a frame in the ROM's
 * order, and the damage floor's white field. */
typedef enum {
    VIDEO_FX_NONE = 0,
    VIDEO_FX_TO_BLACK,      /* PaletteFadeFrom: red down, then green, blue */
    VIDEO_FX_FROM_BLACK,    /* PaletteFadeTo: blue up, then green, red */
    VIDEO_FX_TO_WHITE,      /* loc_634E: red up, then green, blue */
    VIDEO_FX_FROM_WHITE,    /* loc_62CC: blue down, then green, red */
    VIDEO_FX_WHITE          /* the damage floor's field (loc_7108) */
} VideoFx;

#define VIDEO_FADE_STEPS 21     /* $14 + 1 frames, any colour all the way */
#define VIDEO_LINES_ALL  0x0F   /* the whole frame */

typedef struct {
    VideoFx kind;
    int     step;       /* frames done, 0..VIDEO_FADE_STEPS */
    u8      lines;      /* which pictures it applies to, by palette line:
                           VIDEO_LINES_ALL, or the dream's second picture
                           (line 3) alone */
} VideoFade;

/* (build 141) The colour path (full colour, step 3; docs/palette_effects.md):
 * what the colour plane is made of, kept beside the palette path's live
 * palette and never read from it. Every palette operation in the game
 * goes through the video_* calls below, which make the palette path's
 * write as before (the reference, compared every frame by
 * tools/colour_check.py) and the colour path's.
 *
 *   picture -- the pictures' own colours. While the art is indexed, a
 *              colour for each palette entry, written by every load
 *              (into the live palette or a fade target alike): the
 *              palette as loaded. With full-colour art, each pixel's own.
 *   glow    -- the colours the index-dependent effects write: the colour
 *              cycles and sweeps, Mother Brain's lights, the library's
 *              overlay, and (entry 0) the backdrop's flashes. `lit` says
 *              which entries an effect has written since their picture
 *              last loaded; a pixel drawn with a lit entry shows its glow
 *              colour (the slot plane: with glow masks, the composed mask;
 *              while the art is indexed, the index plane where lit).
 *              Entry 0 is the backdrop: the frame's own colour where
 *              nothing is drawn, its picture colour the screen's as
 *              loaded.
 *   fade    -- the whole-frame effect and its step. `under` is the effect
 *              a fade to black or white began over when that was not
 *              finished (a fade starts from what is shown); `cover` is set
 *              when it began over a screen already all one colour, which
 *              it then starts from. */
typedef struct {
    Rgb8      picture[PAL_TOTAL];
    Rgb8      glow[PAL_TOTAL];
    u64       lit;
    VideoFade fade;
    VideoFade under;
    bool      covered;
    Rgb8      cover;
} VideoColours;

/* (build 142) A picture bound to the tiles it was made from (full colour,
 * docs/asset_format.md; the portraits first). Where a plane cell on
 * `layer` draws a tile in [first_tile, first_tile + count) inside the cells
 * the binding names, the compositor takes the pixel's colour from the
 * picture at that place -- alpha 0 draws nothing -- and its index from the
 * tile as before: the palette path stays the reference, and
 * tools/colour_check.py proves the picture is the tiles through the
 * palette. A pixel whose palette entry an effect has lit (the glow) shows
 * the glow's colour, as a tile's would.
 *
 * `col`, `row` are the plane cell the picture's top-left pixel is in;
 * `col_lo`..`col_hi` and `row_lo`..`row_hi` the picture's cells (from its
 * top left, inclusive) that the drawing put there this frame -- a window
 * opening a column at a time names only the columns it has drawn, so what
 * is under the rest is never taken for the picture. Bound by whoever draws
 * the cells (window.c's draw_entry for a portrait window), for the frame:
 * game_render clears them with the planes. A later binding over an
 * earlier one wins.
 *
 * (build 151) `hidden` is the reveal mask: the pixels a dissolve has not
 * put in yet, or has taken out, which draw nothing (as alpha 0). Bit
 * y * 8 + x is a tile's pixel [x, y] as the tile holds it, before the
 * cell's flip -- the place FadeArtFill and loc_6CA4 write in every tile of
 * their range at once (dissolve_order.json) -- so a flipped cell hides
 * its mirrored pixel, as its tile would. 0 shows the whole picture. */
typedef struct {
    const Picture *picture;
    u16  first_tile;
    u16  count;
    u8   layer;
    s16  col, row;
    s16  col_lo, col_hi;
    s16  row_lo, row_hi;
    u64  hidden;
} VideoPicture;

/* (build 197) A frame drawn as plane cells (docs/asset_format.md, step 3:
 * a monster's nametable block, loc_572): the cells that name it (Cell's
 * `art`) take each pixel's colour from `art` and its index from the tile,
 * as a sprite drawn from its frame does (draw_sprite_art) -- the palette
 * path the reference, held to the frame by tools/colour_check.py. (build
 * 201) Its frame alone now, as a sprite's: the cell's tile is not read,
 * the index plane takes the frame's entry map. `col`,
 * `row` are a plane cell and `art_x`, `art_y` the place in the picture of
 * its top-left pixel: a cell `dc` columns and `dr` rows on is at
 * (art_x + 8 dc, art_y + 8 dr). `hidden` is the reveal mask, as a
 * sprite's (bit y * 8 + x of a tile's pixel before the cell's flip draws
 * nothing). Added for the frame by whoever draws the cells; cleared with
 * the planes. */
#define VIDEO_CELL_ARTS 255   /* (build 201; 64 before) Cell's `art` is a
                                 u8: a cell past the cap would have no
                                 frame, and no tiles under it */

typedef struct {
    const Picture *art;
    s16  col, row;
    s16  art_x, art_y;
    u64  hidden;
    const Rgb8 *art_made;   /* (build 199) as a Sprite's */
} VideoCellArt;

/* (build 213) A line of a proportional language's text (docs/languages.md,
 * "How the face is drawn"; docs/asset_format.md, step 5): glyphs of `face`
 * -- the language's own sheet, 256 glyphs of 8 x 8, a script byte's glyph
 * its number -- each with its left edge at its own pixel `x` from the left
 * of plane column `col`, in the order written, x never falling. The cells
 * that name it (Cell's `text`) draw their own part first, the paper, and
 * the glyphs' ink over it, in the cell's palette line at entry
 * VIDEO_TEXT_INK, the colour the windows' own letters are in: the face
 * says where the ink is, the line its colour. One row of cells high; a
 * two-row face's marks are a line of their own, over the row above. A
 * pixel the reveal mask takes from the windows' parts (Video's
 * `sheet_hidden`: the game over's erase) is taken from the ink too.
 *
 * Until build 213 each line was drawn every frame into tiles of a pool
 * past the VDP's 2048 (build 163), its paper copied from the font's. */
#define VIDEO_TEXT_GLYPHS 64
#define VIDEO_TEXT_CELLS  PLANE_COLS
#define VIDEO_TEXT_INK    1
#define VIDEO_TEXTS       1408  /* every window open and painted, each with
                                   every line it can hold, and the marks
                                   (window.c asserts it) */

typedef struct {
    s16 x;
    u8  code;
} VideoGlyph;

typedef struct {
    const TileSet *face;
    s16            col;
    int            count;
    VideoGlyph     glyph[VIDEO_TEXT_GLYPHS];
    /* By cell of the line, how many glyphs start before its right edge:
     * where the search for a pixel's glyph begins. video_text_add's. */
    u8             upto[VIDEO_TEXT_CELLS];
} VideoText;

typedef struct {
    Cell  plane[LAYER_COUNT][PLANE_ROWS_MAX][PLANE_COLS];
    int   plane_rows;       /* PLANE_ROWS or PLANE_ROWS_MAX: where both
                               planes wrap, as the VDP's scroll size
                               register decides for both at once */
    s16   scroll_x[LAYER_COUNT];
    s16   scroll_y[LAYER_COUNT];

    Sprite sprite[MAX_SPRITES];
    int    sprite_count;
    int    sprite_cap;      /* runtime-adjustable; MAX_SPRITES by default */

    Palette        palette;   /* the palette path's live palette ($FB00) */
    u8             backdrop;  /* palette index drawn where nothing else is */
    VideoColours   colours;   /* (build 141) the colour path */

    VideoPicture   pictures[VIDEO_PICTURES_MAX];   /* (build 142) */
    int            picture_count;

    VideoCellArt   cell_art[VIDEO_CELL_ARTS];      /* (build 197) */
    int            cell_art_count;

    /* (build 206) The sheet the level blocks' cells (Cell's `from_block`)
     * are drawn from this frame: the level's, in its tile animation's
     * frame; set by whoever draws the level's planes, cleared by
     * video_pictures_clear. NULL: (builds 206-207) those cells drawn from
     * their tiles; (build 208) not drawn, there being no tiles under them.
     * `level_hidden` is their reveal mask, as a sprite's `hidden` (bit
     * y * 8 + x a tile's pixel [x, y] before the cell's flip draws
     * nothing): the game over's erase, which takes the same places from
     * every tile below $5C0 (render_gameover); cleared with the sheet. */
    const LevelSheet *level_sheet;
    u64               level_hidden;

    /* (build 211) The windows' sheets the cells and sprites naming one
     * (Cell's and Sprite's `sheet`) are drawn from this frame, by
     * VideoSheetId, set by whoever draws the screen (video_sheet_set),
     * cleared by video_pictures_clear: NULL, (builds 211-213) those drawn
     * from their tiles; (build 214) not drawn, there being none.
     * `sheet_clear` the entries each draws as nothing (bit e: the font
     * placed with its fill cleared, on the game over and the ending), and
     * `sheet_hidden` their reveal mask, as a sprite's `hidden` (the game
     * over's erase, which takes the same places from every tile below
     * $5C0, the font's among them). */
    const CellSheet  *sheets[VIDEO_SHEETS];
    u16               sheet_clear[VIDEO_SHEETS];
    u64               sheet_hidden;

    /* (build 213) The lines of text this frame's cells name (Cell's
     * `text`), cleared by video_pictures_clear. */
    VideoText         texts[VIDEO_TEXTS];
    int               text_count;
} Video;

void video_init(Video *v);

void video_set_tile(Video *v, LayerId layer, int col, int row, Cell cell);
void video_fill(Video *v, LayerId layer, Cell cell);
void video_scroll(Video *v, LayerId layer, int x, int y);

/* The scroll size register's height: PLANE_ROWS or PLANE_ROWS_MAX. The
 * rows past the height are kept but neither drawn nor written. */
void video_set_plane_rows(Video *v, int rows);

/* (build 142) The pictures bound to tiles (VideoPicture): cleared every
 * frame with the planes, bound as their cells are drawn. Binding returns
 * false, the cells then drawing nothing, past VIDEO_PICTURES_MAX or for
 * a binding that names no picture or no cells. (build 206) The level's
 * sheet is cleared with them, (build 211) and the windows' sheets, (build
 * 213) and the lines of text. */
void video_pictures_clear(Video *v);
bool video_picture_bind(Video *v, const VideoPicture *b);

/* (build 197) A frame drawn as cells (VideoCellArt), for this frame: the
 * number to put in each of its cells' `art`, 0 (its cells then not drawn)
 * past VIDEO_CELL_ARTS or with no picture. Cleared by
 * video_pictures_clear. */
u8 video_cell_art_add(Video *v, const VideoCellArt *a);

/* (build 211) Windows' sheet `id`, for this frame: `sheet` (NULL: none),
 * with its `cleared_entry` drawn as nothing when `cleared` (the font as
 * the game over and the ending place it). Cleared by
 * video_pictures_clear. */
void video_sheet_set(Video *v, VideoSheetId id, const CellSheet *sheet,
                     bool cleared);

/* (build 213) A line of text (VideoText), for this frame: the number to put
 * in each of its cells' `text`; 0, the line then not drawn, with no face or
 * past VIDEO_TEXTS. Cleared by video_pictures_clear. */
u16 video_text_add(Video *v, const VideoText *t);

/* (build 213) Whether a glyph of `t`, a line video_text_add keeps (Video's
 * `texts`), has ink at pixel (x, y) of the line. */
bool video_text_ink(const VideoText *t, int x, int y);

/* Cleared every frame; game code repopulates it, exactly as BuildSprites
 * did. Returns false once the cap is reached. */
void video_sprites_begin(Video *v);
bool video_sprite_push(Video *v, const Sprite *s);

/* (build 141) The palette operations, each made on both paths. `dest` is
 * the palette path's buffer the ROM writes: &v->palette (the live
 * palette, PaletteLoad2) or a fade target (PaletteLoad1, the battle's
 * loaded palette, the dream's). The colour path has one set of picture
 * colours for both: a load into a target is made while the screen is
 * covered (black or white), and the fade in brings it up. */

/* Every entry of `dest` black; the pictures' colours black and nothing lit
 * (a screen's palette wiped before its loads). */
void video_colours_clear(Video *v, Palette *dest);

/* PalettePtrs entry `index` (PALETTE_*) to `line` of `dest`, as
 * palette_load_entry; the entries it writes are the pictures' colours
 * and unlit. */
bool video_colours_load(Video *v, Palette *dest, int line, int index);

/* `lines` palette lines of `src` from `line` on into `dest` and the
 * pictures' colours (the ending's preloaded palettes). */
void video_colours_copy(Video *v, Palette *dest, const Palette *src,
                        int line, int lines);

/* One entry of `dest`: a colour the ROM patches over a load. */
void video_colours_set(Video *v, Palette *dest, int entry, Cram c);

/* An index-dependent effect writes entry `entry`: the live palette's
 * entry and the glow colour, lit. */
void video_glow(Video *v, int entry, Cram c);

/* PalettePtrs entry `index` into the live `line` as an effect (the
 * library's overlay, loc_C4B2): every entry it writes glows. */
bool video_glow_load(Video *v, int line, int index);

/* The backdrop's colour as an effect sets it (the hit flash, the Nei
 * Sword's light, Gaira's alarm): entry 0's glow. */
void video_backdrop(Video *v, Cram c);

/* True when the backdrop shows colour `c` (the colour path's own). */
bool video_backdrop_is(const Video *v, Cram c);

/* (build 196) The sixteen colours palette line `line` holds as loaded --
 * the pictures' colours, not a fade's step or an effect's glow: what a
 * sprite in that line is drawn in, so the frames made in those colours
 * can be found (art.h's art_object_frame). */
const Rgb8 *video_line_colours(const Video *v, int line);

/* `*target = live`: the colours as shown become the colours a fade comes
 * back to -- the glow kept as the pictures' colours, nothing lit. */
void video_target_from_shown(Video *v, Palette *target);

/* `live = *target`: the pictures as loaded shown again, no glow (the
 * damage floor's restore, the battle's fade's end), no effect. */
void video_shown_from_target(Video *v, const Palette *target);

/* A fade in begins: from black (`lines` of the live palette zeroed, as
 * PaletteFadeTo and the dream do) or from white (every live entry $EEE,
 * as loc_62CC does). */
void video_fade_begin(Video *v, VideoFx kind, u8 lines);

/* One frame of a fade: the palette path's step on the live palette (toward
 * `target` for the fades in; NULL for the fades out), the colour path's
 * step. A fade out begins at its first step, from what is shown. */
void video_fade_step(Video *v, VideoFx kind, const Palette *target);

/* The damage floor's field: every live entry $EEE, the frame white. */
void video_flash_white(Video *v);

/* Composites planes and sprites into an indexed framebuffer.
 * Order, back to front: B low, A low, sprites low, B high, A high,
 * sprites high. */
void video_compose(const Video *v, Framebuffer *fb);

#endif /* PS2_VIDEO_H */
