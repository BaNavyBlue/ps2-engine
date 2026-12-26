#ifndef PS2_HOME_H
#define PS2_HOME_H

#include <stdbool.h>
#include <stddef.h>

/* (build 123) Where the game's own files are, and where its saves go, for
 * the game run as a program on its own (`make dist`) as well as from the
 * tree. main.c's; not the probe's, which is always run from the tree. */

/* The working folder to the program's own when the working folder has not
 * got the game's files (assets/manifest.txt): a shortcut or a double-click
 * that started it elsewhere. Nothing when it has them, or when the
 * program's folder cannot be found. */
void home_enter(void);

/* (build 193) A path named on the command line, as the folder the game
 * was started in reads it, into `out`: home_enter may have left that
 * folder for the game's own, so a relative path is joined to the one it
 * left. UTF-8 in and out (on Windows the folder is read by its wide
 * name). */
void home_given_path(const char *given, char *out, size_t n);

/* The folder every save goes under -- the player's slots, settings.json,
 * and COMPUTER PLAYS's own folder -- into `out`: PS2_SAVES when set; else
 * "saves" beside the game when that can be written; else the user's own
 * data folder (Windows: %LOCALAPPDATA%\PhantasyStarII\saves; elsewhere
 * $XDG_DATA_HOME, or ~/.local/share, then phantasy-star-ii/saves), made if
 * need be. Finding out leaves nothing behind: a file is made where the
 * saves would go (the folder itself if it is there, else the game's) and
 * removed. */
void home_saves(char *out, size_t n);

/* (build 138b) The mods folder (docs/mods.md) into `out`: PS2_MODS when
 * set; else "mods" beside the game when that can be written; else beside
 * the saves in the user's own data folder (Windows:
 * %LOCALAPPDATA%\PhantasyStarII\mods; elsewhere $XDG_DATA_HOME, or
 * ~/.local/share, then phantasy-star-ii/mods). Not made here. */
void home_mods(char *out, size_t n);

/* (build 219) The folder the files the game makes at its first start go in
 * and are read from (assetfs_set_made; docs/first_start.md, "A game folder
 * that cannot be written"): PS2_FILES when set; else "", the game's own
 * folder, when that can be written; else one in the user's own data folder
 * (Windows: %LOCALAPPDATA%\PhantasyStarII\made\ID; elsewhere
 * $XDG_DATA_HOME, or ~/.local/share, then phantasy-star-ii/made/ID). ID is
 * a hash of the list the files are held to (tools/assets.sha256; the map
 * they are made by, tools/rom_map.json, where there is no list), so a later
 * game whose files are others makes its own, and two games installed side by
 * side each keep theirs. Not made here; found out once, and said. For a game
 * with no files packed in, after home_enter. */
const char *home_files(void);

/* (build 138b) A packed game's own files under assets/, written out to
 * `mods`/originals/ for copying from -- the game never reads them there --
 * with `mods`/README.txt, unless originals/pack_id.txt says they are this
 * program's already. (build 218) Its pictures, assets/art/, are left to
 * home_write_pictures -- 7,334 of the 8,189 files, seconds of the first
 * start on Windows -- but written again too where an earlier program's are
 * there. (build 138c) A tree build, whose own files are its assets/:
 * README.txt alone, when it is missing. Nothing else under `mods` is
 * touched. */
void home_write_originals(const char *mods);

/* (build 216) `ps2 --originals`: the pictures of a game whose first start
 * made them one file (assets/art.pack), written out to `mods`/originals/art/
 * for copying from, each as a file; the rest of its files are under assets/
 * already. (build 218) A packed game's: every file it carries, the
 * pictures with the rest. Where the pictures are files already it says
 * where, and writes nothing. False when one cannot be written. */
bool home_write_pictures(const char *mods);

#endif /* PS2_HOME_H */
