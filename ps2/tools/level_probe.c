/* Diagnostic: draw one level frame at a given camera position.
 *
 * The crawl is 2000-odd frames into the attract loop, which is a poor
 * place to check pixels from. This puts the level renderer on its own so
 * a frame can be produced at any camera position and diffed against an
 * independently computed reference.
 *
 *     make level_probe
 *     ./level_probe 00_MotaviaOutside 0x5B0 0x520 out
 *
 * Writes out.ppm and out.idx, the latter being one byte of palette index
 * per pixel, which is what the comparison actually uses -- the RGB in
 * the PPM has been through the DAC ladder and is a preview.
 */

#include "../src/core/art.h"
#include "../src/core/json.h"
#include "../src/core/level.h"
#include "../src/core/palette.h"
#include "../src/core/video.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc < 5) {
        fprintf(stderr, "usage: %s <level-stem> <cam_x> <cam_y> <outstem>\n",
                argv[0]);
        return 2;
    }

    int cam_x = (int)strtol(argv[2], NULL, 0);
    int cam_y = (int)strtol(argv[3], NULL, 0);

    Level level;
    if (!level_load(&level, "assets/levels", argv[1])) {
        return 1;
    }

    /* (build 97b) The tileset's blocks by the name the level's own record
     * gives them, and its palettes through the PalettePtrs table. (build
     * 208) The planes are drawn from the level's sheet alone -- the
     * tileset's tiles are not read -- in the frame the level shows when it
     * is loaded: 0 on a level with a tile animation (level_anims.json;
     * Motavia's frame 0 is the tileset's own art), else 1. */
    char path[256];
    snprintf(path, sizeof path, "assets/levels/%s.json", argv[1]);
    JsonValue *rec = json_parse_file(path);
    const JsonValue *files = json_get(rec, "files");
    char blocks_file[64];
    snprintf(blocks_file, sizeof blocks_file, "%s",
             json_str(files, "blocks", ""));
    json_free(rec);
    BlockSet blocks;
    snprintf(path, sizeof path, "assets/levels/%s", blocks_file);
    if (!level_blocks_load(&blocks, path)) {
        return 1;
    }

    int frame = 1;
    JsonValue *anims = json_parse_file("assets/data/level_anims.json");
    const JsonValue *list = json_get(anims, "anims");
    for (const JsonValue *a = (list != NULL) ? list->child : NULL; a != NULL;
         a = a->next) {
        if (json_int(a, "level", -1) == level.index) {
            frame = 0;
        }
    }
    json_free(anims);

    static Video video;     /* (build 213) too large for a stack */
    video_init(&video);
    palette_load_entry(&video.palette, 0, 0x02);   /* PALETTE_FIELD_COMMON */
    palette_load_entry(&video.palette, 2, level.palette);
    video.level_sheet = art_level_sheet(level.index, frame);
    if (video.level_sheet == NULL) {
        return 1;
    }

    video_sprites_begin(&video);
    level_draw_plane(&video, LAYER_B, &level, &blocks, cam_x, cam_y);
    level_draw_plane(&video, LAYER_A, &level, &blocks, cam_x, cam_y);
    video_scroll(&video, LAYER_B, cam_x, cam_y);
    video_scroll(&video, LAYER_A, cam_x, cam_y);

    static Framebuffer fb;
    video_compose(&video, &fb);

    snprintf(path, sizeof path, "%s.idx", argv[4]);
    FILE *fh = fopen(path, "wb");
    if (fh != NULL) {
        fwrite(fb.px, 1, sizeof fb.px, fh);
        fclose(fh);
    }

    snprintf(path, sizeof path, "%s.ppm", argv[4]);
    fh = fopen(path, "wb");
    if (fh != NULL) {
        fprintf(fh, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
        for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
            Rgb8 c = cram_to_rgb8(video.palette.entry[fb.px[i]]);
            fputc(c.r, fh);
            fputc(c.g, fh);
            fputc(c.b, fh);
        }
        fclose(fh);
    }

    fprintf(stderr, "level %d: %dx%d blocks, tileset %d, %d blocks,"
            " palette %d, sheet %s frame %d, camera %d,%d\n",
            level.index, level.cols, level.rows, level.tileset,
            blocks.count, level.palette, video.level_sheet->thing, frame,
            cam_x, cam_y);
    return 0;
}
