#ifndef PS2_ART_H
#define PS2_ART_H

#include "ps2_types.h"
#include "palette.h"     /* (build 196) Rgb8 */

/* (build 142) The pictures: the art as the game draws it, one full-colour
 * picture a thing (docs/asset_format.md). For now the portraits and (146)
 * the library graph, assets/art/portraits/<thing>/<thing>.{json,png},
 * written by tools/extract_pictures.py from the portrait's tiles, its
 * window's map and its palette line.
 *
 * A picture stands in for the tiles it was made from: the compositor
 * (video.c) takes a pixel's colour from the picture wherever a binding says
 * those tiles are drawn (VideoPicture), and the index from the tiles as
 * before, so tools/colour_check.py proves the picture is the tiles through
 * the palette. */

typedef struct {
    char thing[32];     /* "nei", "rolf": the folder and file stem */
    int  w, h;          /* pixels: the JSON's "size", the PNG's size */
    int  at_col;        /* where its top left sits in its window, in cells */
    int  at_row;        /* from the frame's top-left corner: the JSON's "at" */
    u8  *rgba;          /* w * h * 4; alpha 0 is nothing drawn */
    u8  *slots;         /* (build 146) w * h palette entries 1-15 where an
                           effect recolours the pixel, 0 elsewhere; NULL
                           for a picture no effect touches */
    int  frame;         /* (build 149) its key in the description's
                           "frames": 1 for a thing of one picture */
    int  anchor_x;      /* (build 195) the pixel the game places: a */
    int  anchor_y;      /* sprite's origin ("anchor"; 0, 0 if none) */
    char kind[32];      /* (build 198) a sprite thing's kind folder
                           ("party", "battle_party", "monsters" ...): two
                           kinds may name a thing alike; "" for the rest */
    /* (build 199) A sprite frame's entry map (the frame's "entries", an
     * indexed PNG of its size beside it): w * h palette entries, each
     * pixel's (1-15, in the line the frame is drawn in), 0 where it draws
     * nothing; NULL for a frame without one. And the colours it was made
     * in: its thing's "palette" (or the frame's own), `palette_next` the
     * next line's (Mother Brain's pieces with $2000). A pixel shows its
     * own colour while its line holds the colour it was made in at its
     * entry, the line's colour otherwise (video.c's frame_pixel). */
    u8  *entries;
    bool coloured;
    Rgb8 palette[PAL_ENTRIES];
    bool has_next;
    Rgb8 palette_next[PAL_ENTRIES];
} Picture;

/* `json` is a picture's description (assets/art/<kind>/<thing>/<thing>.json);
 * its frame "1" is read from the PNG beside it. Refuses, naming the file
 * and saying why, a description without "size" or "at", a frame that is
 * missing or not a picture png_load_rgba reads, and a PNG whose size is not
 * the description's. (build 146) A frame's "slots" names its slot map, an
 * indexed PNG of the same size beside it (tools/extract_pictures.py,
 * SLOTS): each pixel's index the entry, in the line the picture is drawn
 * in, that an effect writes there -- the radar's DANGER under Gaira's
 * control panel, the library graph's hidden lines under its overlay.
 * Refused, naming it, when it does not load, is another size or holds an
 * index past 15. */
bool picture_load(Picture *p, const char *json);
void picture_free(Picture *p);

/* (build 149) The same for the description's frame `number` (its key in
 * "frames", the number the game gives the frame): a thing of several
 * pictures, Tyler's monitor's five. picture_load is frame 1. */
bool picture_load_frame(Picture *p, const char *json, int number);

/* assets/art/portraits/portraits.json: each portrait window's picture, by
 * window number (WinID_PortraitStart + n's n, 0 Rolf's), each thing loaded
 * once. False, said on stderr, when the index or a picture it names does
 * not load; the windows that did load keep theirs. */
#define ART_PORTRAIT_WINDOWS 31

bool art_portraits_load(void);
void art_portraits_free(void);

/* Window `n`'s picture; NULL when it has none (the windows the game never
 * shows, a picture that did not load). */
const Picture *art_portrait(int n);

/* (build 146) The library graph's picture (portraits.json's
 * "library_graph"): what WinID_LibraryGraphPortrait draws in the library.
 * NULL when it did not load. */
const Picture *art_library_graph(void);

/* (build 147) A cut-scene picture, assets/art/scenes/<thing>/<thing>.json
 * (tools/extract_pictures.py's SCENES: a nametable drawn whole), loaded
 * the first time it is asked for and kept; NULL, said on stderr, when it
 * does not load -- so ask once, at startup, and keep the pointer. */
const Picture *art_scene(const char *thing);
void art_scenes_free(void);

/* (build 149) Frame `frame` of a scene of several (tyler_monitor's 0-4),
 * the same way; art_scene is frame 1. */
const Picture *art_scene_frame(const char *thing, int frame);

/* (build 195) The sprites as pictures (docs/asset_format.md, step 3):
 * assets/art/sprites.json names each thing's folder -- the party's eight
 * by character, the Gaira ring, and the map's objects by ObjID_ -- and
 * each thing's description (assets/art/<kind>/<thing>/<thing>.json) its
 * frames by the game's numbers, one rectangle with its "anchor", the
 * pixel the object's place puts on the screen. A description needs
 * "anchor" in place of "at". art_sprites_load reads them all at startup;
 * false, said on stderr, when the index or a frame does not load (the
 * things that did load keep theirs, and a sprite with no frame is drawn
 * from its tiles). (build 201) The sprite art is no longer placed in the
 * tile pool: a sprite with no frame is not drawn, and a frame with no
 * entry map (a mod's; every frame of the game's has one) shows its own
 * colours always, at entry 0 of its line in the index plane. */
bool art_sprites_load(void);
void art_sprites_free(void);

/* (build 199) Each frame call below gives, through `made` when it is not
 * NULL, the sixteen colours the frame's pixels were made in for the line
 * they are drawn in (the frame's `palette`, or `palette_next` for a line
 * one on; NULL for a frame with none, whose pixels then show their own
 * colours always), for the Sprite's or VideoCellArt's `art_made`. Until
 * build 199 a frame whose line did not hold its colours was not given
 * (NULL, the tiles alone): now it always is, and is drawn through its
 * entry map in the line's colours. */

/* Character `member`'s (0 Rolf .. 7 Shir) walk frame `frame` (0-11:
 * up, down, left, right, three steps each); NULL when it has none. */
const Picture *art_party_frame(int member, int frame, const Rgb8 **made);

/* The Gaira ring in palette line `line` (0 or 1), flipped or not. */
const Picture *art_ring_frame(int line, bool flipped, const Rgb8 **made);

/* Frame `frame` of the map object ObjID_ `object` (a person, a chest --
 * its alt frames after its two -- or a scene object); NULL for an object
 * the index does not name. (build 196) `line` is the sixteen colours the
 * line the object is drawn in holds (video_line_colours): an object in
 * lines 2 and 3 has a thing for each palette it is drawn under, each
 * description giving the colours it was made in ("palette"), and the
 * frame is the thing's whose colours the line holds (entries 1-15).
 * (build 199) When none does (a palette mod, a line not loaded yet), the
 * first thing's, drawn through its entry map in the line's colours --
 * every colouring of an object has the same entries -- counted with
 * art_colour_misses; until 199, NULL and the tiles. */
const Picture *art_object_frame(int object, int frame, const Rgb8 *line,
                                const Rgb8 **made);

/* (build 197) The monsters (docs/asset_format.md, step 3): enemy `enemy`'s
 * (EnemyData's id, 1-126; sprites.json's "monsters") frame `frame` of its
 * map, each frame cut to its own rectangle -- the description's frames
 * give their own "size" and "anchor" -- whose pixels drawn in palette
 * line `line_step` past the enemy's own (0, or 1: Mother Brain's frames
 * with $2000) were made in the colours its description gives for it
 * ("palette", "palette_next"), `*made`. `line` is the colours that line
 * holds (video_line_colours); when they are not those (a palette mod; an
 * edit to the enemy's colours in battle.json) the frame is drawn in the
 * line's colours through its entry map (build 199; NULL and the tiles
 * until then), counted with art_colour_misses. NULL when the enemy has
 * no thing or its thing does not load. Each thing is loaded the first
 * time it is asked for, and kept. */
const Picture *art_monster_frame(int enemy, int frame, int line_step,
                                 const Rgb8 *line, const Rgb8 **made);

/* (build 198) The party's battle poses (docs/asset_format.md, step 3):
 * character `character`'s (0 Rolf .. 7 Shir; sprites.json's
 * "battle_party") frame `frame` of its battle map (Map_RolfBattle ...),
 * each frame cut to its own rectangle as a monster's, made in the
 * colours of the character's line of the battle palette ("palette"):
 * when `line` (the colours the line it is drawn in holds,
 * video_line_colours) is not those (a battle's first tick from the
 * field, a palette mod) drawn in the line's colours through its entry
 * map (build 199; NULL and the tiles until then), counted with
 * art_colour_misses. NULL when the character has no thing that loads.
 * Loaded the first time it is asked for, and kept. */
const Picture *art_battle_party_frame(int character, int frame,
                                      const Rgb8 *line, const Rgb8 **made);

/* (build 198) The weapons' and techniques' effects: frame `frame` of the
 * effect map `map` (its key in battle.json's "effect_maps",
 * Map_TechFoi ...; sprites.json's "effects" names its things, one a
 * palette line it is drawn in), each frame cut to its own rectangle: the
 * frame of the first of the map's things whose colours ("palette") the
 * line holds -- (build 199) the first thing's when none does, drawn in
 * the line's colours through its entry map (counted with
 * art_colour_misses; NULL and the tiles until then). NULL when the map
 * has no thing that loads. Each map's things are loaded the first time it
 * is asked for, and kept. */
const Picture *art_effect_frame(const char *map, int frame,
                                const Rgb8 *line, const Rgb8 **made);

/* (build 206) The world maps' block sheets (docs/asset_format.md, step 4;
 * build 205's extractor): assets/art/levels/<thing>/, one thing a level
 * palette, `levels.json` naming each level's thing by the level's number.
 * A sheet is every block of the level's tileset, `across` to a row, a
 * block LEVEL_SHEET_BLOCK pixels square with every flip and palette line
 * applied, so a cell's pixel (x, y) is the sheet's at the block's corner
 * plus the cell's 8 x 8 place in it plus (x, y). `low` holds the pixels of
 * the low-priority cells and `over` the high ones' (RGBA, transparent
 * where nothing is drawn; the two never overlap), `entries` each pixel's
 * palette line * 16 + entry (0 where nothing is drawn), and `palette` the
 * 64 colours the sheet was made in, as the level loads them: a pixel shows
 * its own colour while its line holds the colour it was made in at its
 * entry, the line's otherwise, and the glow where an effect has lit it --
 * the sprites' rule (video.c). `frame` is its key in the description's
 * "frames": 1, or the tile animation's frame on the two levels that have
 * one (Motavia's sea 0-1, the underwater passage's 0-2). */
#define LEVEL_SHEET_BLOCK 32

typedef struct {
    char  thing[32];
    int   frame;
    int   w, h;
    int   across;
    int   blocks;
    u8   *low;
    u8   *over;
    u8   *entries;
    Rgb8  palette[PAL_TOTAL];
} LevelSheet;

/* Level `level`'s sheet, frame `frame`: the description's key "<frame>"
 * of the thing levels.json names for the level. Loaded the first time it
 * is asked for and kept; NULL, said on stderr once, when the index or the
 * frame does not load -- the level was then drawn from its tiles, and
 * (build 208, its tiles no longer placed) is not drawn. A mod's
 * thing it refuses is set aside and the game's own read in its place
 * (docs/mods.md, "When a mod is refused"). */
const LevelSheet *art_level_sheet(int level, int frame);
void art_levels_free(void);

/* (build 211) The windows' sheets (docs/asset_format.md, step 5; build
 * 210's extractor): assets/art/windows/<thing>/ -- the font ("font") and
 * the ending's credits letters ("credits_letters"). A sheet of `cells`
 * 8 x 8 parts, `across` to a row, numbered as the game numbers them (part
 * n at column n % across, row n / across: a window map's byte, a text
 * code's cell), drawn as tiles were, never flipped in the sheet (a cell's
 * flip is the compositor's). `rgba` the pixels in the colours the sheet
 * was made in (`palette`, one palette line's sixteen), transparent where
 * nothing is drawn; `entries` each pixel's entry 0-15 (0 where nothing is
 * drawn): a pixel shows its own colour while the line it is drawn in
 * holds the colour it was made in at its entry, the line's otherwise, the
 * glow where an effect has lit it -- the sprites' rule (video.c).
 * `cleared_entry` is the entry drawn as nothing where the game places the
 * sheet with it cleared (the font's fill, 11, on the game over and the
 * ending: DrawArtTiles2), -1 for a sheet with none. */
#define CELL_SHEET_PART 8

typedef struct {
    char  thing[32];
    int   w, h;
    int   across;
    int   cells;
    u8   *rgba;
    u8   *entries;
    Rgb8  palette[PAL_ENTRIES];
    int   cleared_entry;
} CellSheet;

/* The windows' sheet `thing`: loaded the first time it is asked for and
 * kept (build 214: the game asks for both at startup, and does not start
 * without them); NULL, said on stderr once, when its description or a
 * picture does
 * not load or does not fit (a "size", a "cell" [8, 8], an "across" and
 * "cells" that fit the size, a "palette" of sixteen colours, a frame "1"
 * with its "file" and "entries" beside it, each of the size, the entries
 * 0-15). A mod's thing it refuses is set aside and the game's own read in
 * its place (docs/mods.md, "When a mod is refused"). */
const CellSheet *art_window_sheet(const char *thing);
void art_windows_free(void);

/* (build 211) Frame `frame` of the sprite thing at `path` ("<kind>/<thing>",
 * a thing no index names: the title's text, "objects/title_text"), by the
 * game's frame numbers, as art_object_frame gives an object's: `line` the
 * colours the line it is drawn in holds (video_line_colours), `*made` the
 * colours it was made in; a line not holding them (a palette mod) counted
 * with art_colour_misses and drawn through the entry map in the line's.
 * Loaded the first time it is asked for and kept; NULL when it does not
 * load (said once). */
const Picture *art_thing_frame(const char *path, int frame, const Rgb8 *line,
                               const Rgb8 **made);

/* (build 214) That thing read now, at startup (after art_sprites_load,
 * which forgets them): false when it does not load, said once. */
bool art_thing_load(const char *path);

/* (build 196) How many times art_object_frame found an object's things
 * and none in the colours its line held: the run's count, for the
 * colour check's report (route_probe). (build 197, 198) And the monsters',
 * the party's battle poses' and the effects' alike. (build 199) Each is
 * drawn from its frame now, in the line's colours through its entry map;
 * until 199 from its tiles. */
unsigned long long art_colour_misses(void);

#endif /* PS2_ART_H */
