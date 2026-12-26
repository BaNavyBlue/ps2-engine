/* (build 123) The game's own folder and its saves' (home.h). */
#define _POSIX_C_SOURCE 200809L

#include "home.h"

#include "../core/assetfs.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
#define make_one_dir(path) _mkdir(path)
#define process_id()       ((unsigned long)GetCurrentProcessId())
#else
#include <unistd.h>
#define make_one_dir(path) mkdir(path, 0755)
#define process_id()       ((unsigned long)getpid())
#endif
#ifdef __APPLE__
#include <limits.h>
#include <mach-o/dyld.h>
#endif

#define SAVES_HERE  "saves"
#define MODS_HERE   "mods"
#define MADE_THERE  "made"              /* (build 219) in the user's folder */
#define PROBE_NAME  ".ps2_write_test"

/* (build 193) The folder home_enter left for the game's own, in UTF-8;
 * "" when it left none. */
static char g_left[1024];

static bool readable(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return false;
    }
    fclose(f);
    return true;
}

static bool is_dir(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

#ifdef _WIN32
/* (build 220) A wide name in UTF-8 into `out`; "" when it does not fit. */
static void to_utf8(const wchar_t *name, char *out, size_t n)
{
    if (WideCharToMultiByte(CP_UTF8, 0, name, -1, out, (int)n, NULL, NULL)
        <= 0) {
        out[0] = '\0';
    }
}
#endif

/* Every folder of `path` made, as mkdir -p. */
static void make_dirs(const char *path)
{
    char buf[1024];
    snprintf(buf, sizeof buf, "%s", path);
    for (char *p = buf + 1; *p != '\0'; p++) {
        if (*p == '/' || *p == '\\') {
            char c = *p;
            *p = '\0';
            if (!(p == buf + 2 && buf[1] == ':')) {     /* not "C:" */
                make_one_dir(buf);
            }
            *p = c;
        }
    }
    make_one_dir(buf);
}

/* Whether a file can be made in `dir`: one made and removed. (build 219)
 * Named for the process: of two games started at once, one could find the
 * other's half removed, and take the folder for one it cannot write. */
static bool can_write(const char *dir)
{
    char probe[1024];
    snprintf(probe, sizeof probe, "%s/%s_%lu", dir, PROBE_NAME,
             process_id());
    FILE *f = fopen(probe, "wb");
    if (f == NULL) {
        return false;
    }
    fclose(f);
    remove(probe);
    return true;
}

/* (build 138b, from home_saves) `leaf` in the user's own data folder:
 * Windows %LOCALAPPDATA%\PhantasyStarII\<leaf>; (macOS) ~/Library/
 * Application Support/PhantasyStarII/<leaf>; elsewhere $XDG_DATA_HOME, or
 * ~/.local/share, then phantasy-star-ii/<leaf>; `leaf` itself, beside the
 * game, when there is no such folder. (build 220) In UTF-8 on Windows too,
 * where getenv gives the program's code page: src/platform/utf8.rc's. */
static void user_folder(char *out, size_t n, const char *leaf)
{
#ifdef _WIN32
    const char *base = getenv("LOCALAPPDATA");
    if (base != NULL && base[0] != '\0') {
        snprintf(out, n, "%s/PhantasyStarII/%s", base, leaf);
    } else {
        snprintf(out, n, "%s", leaf);
    }
#elif defined(__APPLE__)
    const char *home = getenv("HOME");
    if (home != NULL && home[0] != '\0') {
        snprintf(out, n, "%s/Library/Application Support/PhantasyStarII/%s",
                 home, leaf);
    } else {
        snprintf(out, n, "%s", leaf);
    }
#else
    const char *xdg  = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    if (xdg != NULL && xdg[0] != '\0') {
        snprintf(out, n, "%s/phantasy-star-ii/%s", xdg, leaf);
    } else if (home != NULL && home[0] != '\0') {
        snprintf(out, n, "%s/.local/share/phantasy-star-ii/%s", home, leaf);
    } else {
        snprintf(out, n, "%s", leaf);
    }
#endif
}

void home_enter(void)
{
    if (readable("assets/manifest.txt")) {
        return;
    }
#ifdef _WIN32
    wchar_t exe[MAX_PATH];
    DWORD   len = GetModuleFileNameW(NULL, exe, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) {
        return;
    }
    wchar_t *slash = wcsrchr(exe, L'\\');
    if (slash == NULL) {
        return;
    }
    *slash = L'\0';
    wchar_t here[MAX_PATH];
    bool    known = _wgetcwd(here, MAX_PATH) != NULL;
    if (_wchdir(exe) == 0) {
        /* (build 220) %ls stops at a letter the C locale has not got, the
         * line's end with it. */
        char said[MAX_PATH * 3];
        to_utf8(exe, said, sizeof said);
        fprintf(stderr, "home: the game's folder, %s\n", said);
        to_utf8(known ? here : L"", g_left, sizeof g_left);
    }
#elif defined(__APPLE__)
    /* (macOS) No /proc: dyld's path to the program, resolved through any
     * links and "..". */
    char     given[PATH_MAX];
    char     exe[PATH_MAX];
    uint32_t size = sizeof given;
    if (_NSGetExecutablePath(given, &size) != 0
        || realpath(given, exe) == NULL) {
        return;
    }
    char *slash = strrchr(exe, '/');
    if (slash == NULL) {
        return;
    }
    *slash = '\0';
    char here[PATH_MAX];
    bool known = getcwd(here, sizeof here) != NULL;
    if (chdir(exe) == 0) {
        fprintf(stderr, "home: the game's folder, %s\n", exe);
        snprintf(g_left, sizeof g_left, "%s", known ? here : "");
    }
#else
    char    exe[1024];
    ssize_t len = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (len <= 0) {
        return;
    }
    exe[len] = '\0';
    char *slash = strrchr(exe, '/');
    if (slash == NULL) {
        return;
    }
    *slash = '\0';
    char here[1024];
    bool known = getcwd(here, sizeof here) != NULL;
    if (chdir(exe) == 0) {
        fprintf(stderr, "home: the game's folder, %s\n", exe);
        snprintf(g_left, sizeof g_left, "%s", known ? here : "");
    }
#endif
}

void home_given_path(const char *given, char *out, size_t n)
{
#ifdef _WIN32
    bool absolute = given[0] == '/' || given[0] == '\\'
                 || (given[0] != '\0' && given[1] == ':');
#else
    bool absolute = given[0] == '/';
#endif
    if (absolute || given[0] == '\0' || g_left[0] == '\0') {
        snprintf(out, n, "%s", given);
    } else {
        snprintf(out, n, "%s/%s", g_left, given);
    }
}

void home_saves(char *out, size_t n)
{
    const char *forced = getenv("PS2_SAVES");
    if (forced != NULL && forced[0] != '\0') {
        snprintf(out, n, "%s", forced);
        make_dirs(out);
        fprintf(stderr, "saves: %s (PS2_SAVES)\n", out);
        return;
    }
    if (can_write(is_dir(SAVES_HERE) ? SAVES_HERE : ".")) {
        snprintf(out, n, "%s", SAVES_HERE);
        return;
    }
    user_folder(out, n, SAVES_HERE);
    make_dirs(out);
    fprintf(stderr, "saves: %s (the game's own folder cannot be written)\n",
            out);
}

void home_mods(char *out, size_t n)
{
    const char *forced = getenv("PS2_MODS");
    if (forced != NULL && forced[0] != '\0') {
        snprintf(out, n, "%s", forced);
        fprintf(stderr, "mods: %s (PS2_MODS)\n", out);
        return;
    }
    if (can_write(is_dir(MODS_HERE) ? MODS_HERE : ".")) {
        snprintf(out, n, "%s", MODS_HERE);
        return;
    }
    user_folder(out, n, MODS_HERE);
}

/* (build 219) FNV-1a, 64 bits, of the file's bytes into `out` as 16 hex
 * digits; false when it cannot be read. */
static bool file_hash(const char *path, char out[17])
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return false;
    }
    unsigned long long h = 14695981039346656037ull;
    unsigned char      buf[4096];
    size_t             k;
    while ((k = fread(buf, 1, sizeof buf, f)) > 0) {
        for (size_t i = 0; i < k; i++) {
            h = (h ^ buf[i]) * 1099511628211ull;
        }
    }
    fclose(f);
    snprintf(out, 17, "%016llx", h & 0xFFFFFFFFFFFFFFFFull);
    return true;
}

const char *home_files(void)
{
    static char where[700];
    static bool known;
    if (known) {
        return where;
    }
    known = true;
    const char *forced = getenv("PS2_FILES");
    if (forced != NULL && forced[0] != '\0') {
        snprintf(where, sizeof where, "%s", forced);
        fprintf(stderr, "files: %s (PS2_FILES)\n", where);
        return where;
    }
    if (can_write(".") && (!is_dir("assets") || can_write("assets"))) {
        return where;
    }
    char id[17];
    if (!file_hash("tools/assets.sha256", id)
        && !file_hash("tools/rom_map.json", id)) {
        return where;                   /* nothing to make them by either */
    }
    char leaf[32];
    snprintf(leaf, sizeof leaf, MADE_THERE "/%s", id);
    user_folder(where, sizeof where, leaf);
    fprintf(stderr, "files: %s (the game's own folder cannot be written)\n",
            where);
    return where;
}

/* Every folder above the file `path`, made. */
static void make_parents(const char *path)
{
    char buf[2048];
    snprintf(buf, sizeof buf, "%s", path);
    char *slash = strrchr(buf, '/');
    char *back  = strrchr(buf, '\\');
    if (back != NULL && (slash == NULL || back > slash)) {
        slash = back;
    }
    if (slash == NULL || slash == buf) {
        return;
    }
    *slash = '\0';
    make_dirs(buf);
}

static bool write_whole(const char *path, const void *data, size_t size)
{
    make_parents(path);
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        return false;
    }
    bool ok = fwrite(data, 1, size, f) == size;
    return (fclose(f) == 0) && ok;
}

static const char MODS_README[] =
    "Phantasy Star II -- the mods folder\n"
    "\n"
    "The game reads a file here in place of its own. Its own files are in\n"
    "originals/ beside this file (the game as one program: it writes them\n"
    "there on its first start, and again when the game itself changes) or,\n"
    "for a game built from its source tree or made from your cartridge, in\n"
    "assets/ beside the game -- or in your own data folder, beside this one,\n"
    "under made/, when the game's folder cannot be written. The game never\n"
    "reads them from originals/.\n"
    "\n"
    "Its pictures are thousands of small files, so they are not written until\n"
    "you ask for them: neither the game as one program nor one made from your\n"
    "cartridge, which keeps them in one file, assets/art.pack, has them as\n"
    "files. To have them here, start the game once from a terminal as\n"
    "\n"
    "    ps2 --originals\n"
    "\n"
    "which writes them to originals/art/ and ends.\n"
    "\n"
    "To change something, copy its file to the same place here and edit the\n"
    "copy. To change the title's song:\n"
    "\n"
    "    originals/music/songs/phantasy.txt  ->  music/songs/phantasy.txt\n"
    "    (from the tree: assets/music/songs/phantasy.txt)\n"
    "\n"
    "then start the game again. A song file's opening lines say how to read\n"
    "it: notes by name (C#6), lengths in ticks, `instrument` by name. To undo\n"
    "a change, delete the copy.\n"
    "\n"
    "If the game cannot read the music here (a word it does not know, a note\n"
    "out of range, a label missing), it says which file and line on its\n"
    "console and plays its own music instead. Pictures (PNG), maps (Tiled\n"
    ".tmx) and data (JSON) are read the same way.\n";

/* An entry of a pack (assetfs.h's assetfs_pack_entry and its like). */
typedef bool (*EntryFn)(int i, const char **path, const u8 **data,
                        size_t *size);

/* The game's pictures, among its files. */
#define PICTURES_ROOT "assets/art/"

/* The pack's files under assets/ into `mods`/originals/, (build 218) the
 * pictures among them only when `pictures`: how many, or -1 when one
 * cannot be written (said). */
static int write_out(const char *mods, int count, EntryFn entry,
                     bool pictures)
{
    int written = 0;
    for (int i = 0; i < count; i++) {
        const char *path;
        const u8   *data;
        size_t      size;
        if (!entry(i, &path, &data, &size)) {
            break;
        }
        if (strncmp(path, "assets/", 7) != 0) {
            continue;
        }
        if (!pictures
            && strncmp(path, PICTURES_ROOT, sizeof PICTURES_ROOT - 1) == 0) {
            continue;
        }
        char dest[1600];
        snprintf(dest, sizeof dest, "%s/originals/%s", mods, path + 7);
        if (!write_whole(dest, data, size)) {
            fprintf(stderr, "mods: cannot write %s; the originals are not "
                            "all there\n", dest);
            return -1;
        }
        written++;
    }
    return written;
}

/* Where the program whose files are in `mods`/originals/ is named
 * (assetfs_pack_id's hash). */
static void stamp_path(const char *mods, char *out, size_t n)
{
    snprintf(out, n, "%s/originals/pack_id.txt", mods);
}

/* (build 218) A packed game's own files out to `mods`/originals/, the
 * pictures too when `pictures`, with README.txt and the program's stamp.
 * False when one cannot be written (said; no stamp then). */
static bool write_packed(const char *mods, bool pictures)
{
    int written = write_out(mods, assetfs_pack_count(), assetfs_pack_entry,
                            pictures);
    if (written < 0) {
        return false;
    }
    char path[1100];
    char id[16];
    snprintf(path, sizeof path, "%s/README.txt", mods);
    write_whole(path, MODS_README, sizeof MODS_README - 1);
    stamp_path(mods, path, sizeof path);
    snprintf(id, sizeof id, "%08X", (unsigned)assetfs_pack_id());
    write_whole(path, id, strlen(id));
    fprintf(stderr, "mods: %d of the game's files written out to "
                    "%s/originals%s\n", written, mods,
            pictures ? "" : " (its pictures too: ps2 --originals)");
    return true;
}

bool home_write_pictures(const char *mods)
{
    if (assetfs_pack_count() > 0) {
        return write_packed(mods, true);
    }
    int count = assetfs_pictures_count();
    if (count == 0) {
        const char *made = assetfs_made();
        fprintf(stderr, "originals: this game's pictures are files already, "
                        "in %s%sassets/art\n", made,
                (made[0] != '\0') ? "/" : "");
        return true;
    }
    int written = write_out(mods, count, assetfs_pictures_entry, true);
    if (written >= 0) {
        fprintf(stderr, "originals: %d of the game's pictures written out to "
                        "%s/originals/art\n", written, mods);
    }
    return written >= 0;
}

void home_write_originals(const char *mods)
{
    if (mods == NULL || mods[0] == '\0') {
        return;
    }
    if (assetfs_pack_count() <= 0) {
        /* (build 138c) A tree build: its own files are its assets/. */
        char readme[1100];
        snprintf(readme, sizeof readme, "%s/README.txt", mods);
        FILE *have_readme = fopen(readme, "rb");
        if (have_readme != NULL) {
            fclose(have_readme);
        } else if (!write_whole(readme, MODS_README,
                                sizeof MODS_README - 1)) {
            fprintf(stderr, "mods: cannot write %s\n", readme);
        }
        return;
    }
    char stamp[1100];
    char want[16];
    char have[16] = "";
    stamp_path(mods, stamp, sizeof stamp);
    snprintf(want, sizeof want, "%08X", (unsigned)assetfs_pack_id());
    FILE *f = fopen(stamp, "rb");
    if (f != NULL) {
        size_t k = fread(have, 1, sizeof have - 1, f);
        have[k] = '\0';
        fclose(f);
    }
    if (strcmp(have, want) == 0) {
        return;
    }
    /* (build 218) The pictures there are an earlier program's (every start
     * wrote them until 218, --originals since): this one's in their place. */
    char art[1100];
    snprintf(art, sizeof art, "%s/originals/art", mods);
    write_packed(mods, is_dir(art));
}
