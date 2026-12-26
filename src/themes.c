/* themes - put a theme (HMI colours and pictures) on the head unit, change it, and put the stock look back.
 *
 *     themes-qnx list | apply ID VARIANT | restore   [--dry-run] [--root DIR] [--state DIR] [--themes DIR]
 *
 * A look is a file <id>--<variant>.theme written by `nbte theme flat` (the format is in nbte/theme_package.py), with
 * its pictures in one tar next to it: an app package has no folders and holds 128 files. Two places are read: the
 * folder of this program (themes shipped with the app) and /var/opt/themes/packages (the owner's own; a theme there
 * wins over a shipped one with the same id). Between the two come the themes installed one by one: the folders
 * Theme_<name> next to the folder of this program (nbte/theme_share.py packs them).
 *
 * What is written: the colour registries, the scenes of the focus marker and the pictures the theme names, in every
 * scope of the HMI data that has them (common, bmw/id6l, bmwm/id6l ...). A picture may also be the unit's own one in
 * the theme's colour (tint.h). Only files that exist are replaced, and only by a picture of the same size; the one
 * exception is the sky (SKY_PICTURE below).
 *
 * Every look is made from the stock files, never from the theme before it, so themes can follow each other in any
 * order. A stock copy is taken before the first write of a file and read back. A file that is neither its stock copy
 * nor anything we ever wrote (written.txt) came with a firmware update: the copy is taken again from it.
 *
 * Safety: the system partition is writable only for the writes; each file is written next to the target, read back,
 * renamed over it and read back again. When one write fails, every file goes back to stock.
 *
 * Files in the state folder (/var/opt/themes): stock/ with stock.txt ("crc path"), written.txt ("crc path"),
 * current.txt ("id variant title", absent = stock look), and for the screen state.txt (running | ok | error),
 * ui.txt (a few short lines) and list.txt ("id variant title in-use preview-path blink-path", tab
 * separated; the last one is the file of the lights that blink, read by the plugin, see blink.hpp) and live.txt (what
 * the last run changed, so that the plugin can show it without a restart, see live.hpp: "colour NAME RRGGBB",
 * "marker" with the bits of three old and three new floats, "file PATH", "incomplete").
 * Env (tests): THEMES_MOUNT_RW / THEMES_MOUNT_RO = shell commands for the remount, THEMES_RESTART = for the restart.
 */
#include "qnxmini.h"

#define THEMES_VERSION "0.3.4"
#define PATHN 512
#define MAX_FILE (4 * 1024 * 1024)
#define TAR_BLOCK 512
#define MAX_COLOURS 128
#define MAX_PICTURES 64
#define MAX_SCOPES 32
#define MAX_FILES 512
#define MAX_SPOTS 128
#define MAX_LIVE (32 * 1024)
#define MAX_LOOKS 64
#define MAX_UI 6
#define MAX_PACKS 48
#define MAX_ROWS_TEXT 24576
#define RESTART_WAIT_S 30
#define REGISTRY "widget/colorregistry.pbc"
#define LAYOUT "widget/generated/Spec_ID6L.pbw"
#define WARM_TENTHS 7                                   /* these two as in nbte/theme.py */
#define SCENE_ONE_BITS 18
#define TAG_BITS 5

/* The sky over the horizon. The stock shader paints it grey from one channel of a small picture, so a theme with a sky
 * also puts there copies of two shaders of the same unit that show a picture as it is, in the menus too, where the
 * stock one shifts it. Without them the sky stays stock. The floor under it needs another shape: the stock one shows a
 * sliver of its picture. The same names and sizes are in ROLES of nbte/theme_package.py. */
#define SKY_PICTURE "widgetasset/background/bitmaps/c0cfda1da407a286tex_sky_bitmap.png"
#define SKY_WIDTH 1440
#define SKY_HEIGHT 354
#define FLOOR_PICTURE "widgetasset/background/bitmaps/6617f57d6ac0b3a4wi_texture2d1_bitmap.png"
#define FLOOR_MESH "widgetasset/background/meshes/043744101AA6F4FBfloorShape.rsvi"
#define FLOOR_WIDTH 1440
#define FLOOR_HEIGHT 186

/* Our own shape, two rectangles with the whole picture on each: floor_mesh() of nbte/theme_package.py explains it. */
static const unsigned char floor_mesh[] = {
    0x52, 0x53, 0x56, 0x49, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x0C, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00,
    0x04, 0x00, 0x00, 0x00, 0xBC, 0x00, 0x00, 0x00, 0xB8, 0x01, 0xF0, 0xB7, 0x00, 0x00, 0x34, 0xC4, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x87, 0xC3, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x34, 0x44,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x87, 0xC3, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x34, 0x44, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA8, 0xC2, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x80, 0x3F,
    0x00, 0x00, 0x34, 0xC4, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA8, 0xC2, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x80, 0x3F, 0x00, 0x00, 0x34, 0x44, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x87, 0xC3, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x45, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x87, 0xC3, 0xCD, 0xCC,
    0x4C, 0x3E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x45, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA8, 0xC2,
    0xCD, 0xCC, 0x4C, 0x3E, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x34, 0x44, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xA8, 0xC2, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x01, 0x00, 0x03, 0x00, 0x01, 0x00,
    0x02, 0x00, 0x03, 0x00, 0x04, 0x00, 0x05, 0x00, 0x07, 0x00, 0x05, 0x00, 0x06, 0x00, 0x07, 0x00};

/* The shaders of the sky and what to copy over each. */
static const struct { const char *target, *source; } sky_shaders[] = {
    {"widgetasset/background/shaders/mat_sky.frag.shd", "widgetasset/pad/shaders/WI_HwShader22.frag.shd"},
    {"widgetasset/background/shaders/mat_sky.vert.shd", "widgetasset/pad/shaders/WI_HwShader22.vert.shd"}};
#define SKY_SHADERS (sizeof sky_shaders / sizeof *sky_shaders)

/* The scene files that colour the focus marker and the progress bars; nbte/theme_package.py has the same list. */
static const char *const marker_scenes[] = {
    "widgetasset/cursor/Cursor/scene.pbx", "widgetasset/cursor/CursorBG/scene.pbx", "widgetasset/pad/scene.pbx",
    "widgetasset/controller/scene.pbx", "widgetasset/progressbar_volume_asset/scene.pbx",
    "widgetasset/progressbar_player_asset/scene.pbx", "widgetasset/progressbar_pad_asset/scene.pbx",
    "widgetasset/progressbar_epg_asset/scene.pbx", "widgetasset/progressbar_timeshift_bar/scene.pbx"};

typedef struct { char name[64]; unsigned char stored[4]; } Colour; /* alpha, blue, green, red */
typedef struct { char tail[192], file[96]; unsigned char tint[3]; } Picture; /* no file: the stock one in the tint */
typedef struct {
    char id[64], variant[64], title[96], preview[96], pack[96], blink[96], dir[PATHN];
    Colour colours[MAX_COLOURS];
    Picture pictures[MAX_PICTURES];
    int colour_count, picture_count, has_marker, centred;
    unsigned char marker[3];                            /* red, green, blue */
} Theme;

/* One file of the HMI data we look after; path is relative to the data root. picture: index in the theme, or one of
 * the values below. */
enum { FROM_STOCK = -1, FROM_REGISTRY = -2, FROM_SCENE = -3, FROM_SHADER = -4, FROM_MESH = -5,
       FROM_LAYOUT = -6 };
typedef struct { char path[256]; int picture; } Planned;
typedef struct { char path[256]; uint32_t crc; } Stock;

static struct {
    const char *root_override, *state, *themes_override;
    char root[PATHN], shipped[PATHN], packs[MAX_PACKS][PATHN];
    int pack_count;
    char ui[MAX_UI][96];
    int ui_count, dry, log_fd, remounted, misfits, coloured, lost;
} g_run = {.state = "/var/opt/themes", .log_fd = -1};

static char scopes[MAX_SCOPES][96];
static int scope_count;
static Planned plan[MAX_FILES];
static int plan_count;
static Stock stock[MAX_FILES];
static int stock_count;

/* ---- text ------------------------------------------------------------------------------------------------- */
static void logf_(const char *format, ...) {
    char line[1024];
    va_list args;
    va_start(args, format);
    int n = vsnprintf(line, sizeof line - 1, format, args);
    va_end(args);
    if (n < 0) return;
    if (n > (int)sizeof line - 2) n = (int)sizeof line - 2;
    line[n++] = '\n';
    if (write(1, line, (size_t)n) < 0 || (g_run.log_fd >= 0 && write(g_run.log_fd, line, (size_t)n) < 0)) return;
}

static void ui(const char *format, ...) {
    if (g_run.ui_count >= MAX_UI) return;
    va_list args;
    va_start(args, format);
    vsnprintf(g_run.ui[g_run.ui_count], sizeof g_run.ui[0], format, args);
    va_end(args);
    logf_("UI: %s", g_run.ui[g_run.ui_count++]);
}

/* Copies up to an end character or the end of the text; returns what follows it. 0 in *fits when it was cut. */
static const char *take(char *out, size_t size, const char *text, char end, int *fits) {
    size_t n = 0;
    while (*text && *text != end) {
        if (n + 1 < size) out[n++] = *text;
        else *fits = 0;
        text++;
    }
    out[n] = 0;
    return *text ? text + 1 : text;
}

static uint32_t crc32(const unsigned char *data, long size) {
    uint32_t crc = 0xFFFFFFFFu;
    for (long i = 0; i < size; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

#include "tint.h"

/* Hex digits without strtol: a long is 32 bit on the head unit and strtol stops at 0x7fffffff. */
static int parse_hex(const char *text, int digits, uint32_t *value) {
    *value = 0;
    for (int i = 0; i < digits; i++) {
        char c = text[i];
        int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
                    : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (digit < 0) return 0;
        *value = (*value << 4) | (uint32_t)digit;
    }
    return 1;
}

/* ---- files ------------------------------------------------------------------------------------------------ */
/* The next length bytes of an open file with a 0 after them, to be freed; NULL when they cannot be read. */
static unsigned char *read_bytes(int fd, long length) {
    long got = 0;
    unsigned char *data = length < 0 || length > MAX_FILE ? 0 : malloc((size_t)length + 1);
    while (data && got < length) {
        ssize_t n = read(fd, data + got, (size_t)(length - got));
        if (n <= 0) break;
        got += n;
    }
    if (!data || got != length) { free(data); return 0; }
    data[length] = 0;
    return data;
}

/* The whole file with a 0 after it, to be freed; NULL when it cannot be read. */
static unsigned char *read_all(const char *path, long *size) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 0;
    long length = (long)lseek(fd, 0, SEEK_END);
    lseek(fd, 0, SEEK_SET);
    unsigned char *data = read_bytes(fd, length);
    close(fd);
    if (data) *size = length;
    return data;
}

/* One file out of a plain tar, to be freed; NULL when it is not there. */
static unsigned char *read_packed(const char *path, const char *name, long *size) {
    char header[TAR_BLOCK];
    unsigned char *data = 0;
    long next = 0;
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 0;
    while (!data && read(fd, header, sizeof header) == (ssize_t)sizeof header && header[0]) {
        long length = 0;
        for (const char *digit = header + 124; length <= MAX_FILE && *digit >= '0' && *digit <= '7'; digit++)
            length = length * 8 + (*digit - '0');
        if (length > MAX_FILE) break;
        if (!strncmp(header, name, 100)) {
            data = read_bytes(fd, length);
            *size = length;
            break;
        }
        next += TAR_BLOCK + (length + TAR_BLOCK - 1) / TAR_BLOCK * TAR_BLOCK;
        lseek(fd, next, SEEK_SET);
    }
    close(fd);
    return data;
}

static int same_content(const char *path, const unsigned char *data, long size) {
    long length = 0;
    unsigned char *there = read_all(path, &length);
    int same = there && length == size && !memcmp(there, data, (size_t)size);
    free(there);
    return same;
}

static int write_flags(const char *path, const void *data, long size, int flags) {
    int fd = open(path, O_WRONLY | O_CREAT | flags, 0644);
    if (fd < 0) return 0;
    lseek(fd, 0, SEEK_END);
    long put = 0;
    while (put < size) {
        ssize_t n = write(fd, (const char *)data + put, (size_t)(size - put));
        if (n <= 0) break;
        put += n;
    }
    int synced = fsync(fd) == 0;
    return close(fd) == 0 && synced && put == size;
}

/* Temporary file next to the target, read back, renamed over it, read back again. */
static int write_verified(const char *path, const unsigned char *data, long size) {
    char temporary[PATHN + 8];
    snprintf(temporary, sizeof temporary, "%s.new", path);
    if (!write_flags(temporary, data, size, O_TRUNC) || !same_content(temporary, data, size)) {
        unlink(temporary);
        logf_("write failed: %s", temporary);
        return 0;
    }
    if (rename(temporary, path) != 0) {
        unlink(path);                                   /* some file systems refuse to rename over a file */
        if (rename(temporary, path) != 0) { logf_("rename failed: %s", path); return 0; }
    }
    sync();
    if (same_content(path, data, size)) return 1;
    logf_("read-back differs: %s", path);
    return 0;
}

static void state_path(char *out, size_t size, const char *name) { snprintf(out, size, "%s/%s", g_run.state, name); }

static int write_state(const char *name, const char *text) {
    char path[PATHN];
    state_path(path, sizeof path, name);
    return write_flags(path, text, (long)strlen(text), O_TRUNC);
}

static void make_folders(const char *path) {
    char part[PATHN];
    snprintf(part, sizeof part, "%s", path);
    for (char *c = part + 1; *c; c++)
        if (*c == '/') { *c = 0; mkdir(part, 0775); *c = '/'; }
    mkdir(part, 0775);
}

/* ---- themes ----------------------------------------------------------------------------------------------- */
/* A relative path that stays inside its folder. */
static int is_inside(const char *path) { return path[0] && path[0] != '/' && !strstr(path, ".."); }

static int read_colour(Theme *theme, const char *values) {
    int fits = 1;
    uint32_t rgba;
    if (theme->colour_count >= MAX_COLOURS) return 0;
    Colour *colour = &theme->colours[theme->colour_count];
    const char *text = take(colour->name, sizeof colour->name, values, '\t', &fits);
    if (!fits || !colour->name[0] || strlen(text) != 9 || text[0] != '#' || !parse_hex(text + 1, 8, &rgba)) return 0;
    for (int i = 0; i < 4; i++) colour->stored[i] = (unsigned char)(rgba >> (8 * i));
    theme->colour_count++;
    return 1;
}

static int read_marker(Theme *theme, const char *text) {
    uint32_t rgba;
    if (strlen(text) != 9 || text[0] != '#' || !parse_hex(text + 1, 8, &rgba)) return 0;
    for (int i = 0; i < 3; i++) theme->marker[i] = (unsigned char)(rgba >> (24 - 8 * i));
    return theme->has_marker = 1;
}

/* picture TAIL FILE, or with TINTED: tint TAIL #RRGGBBAA. */
static int read_picture(Theme *theme, const char *values, int tinted) {
    int fits = 1;
    uint32_t rgba;
    if (theme->picture_count >= MAX_PICTURES) return 0;
    Picture *picture = &theme->pictures[theme->picture_count];
    const char *file = take(picture->tail, sizeof picture->tail, values, '\t', &fits);
    take(picture->file, sizeof picture->file, file, '\t', &fits);
    int known = !strncmp(picture->tail, "assetDB/", 8) || !strncmp(picture->tail, "widgetasset/", 12);
    size_t length = strlen(picture->tail);
    if (!fits || !known || !is_inside(picture->tail) || !is_inside(picture->file)) return 0;
    if (tinted) {
        if (strlen(picture->file) != 9 || picture->file[0] != '#' || !parse_hex(picture->file + 1, 8, &rgba)) return 0;
        if (!strcmp(picture->tail, SKY_PICTURE) || !strcmp(picture->tail, FLOOR_PICTURE)) return 0;
        for (int i = 0; i < 3; i++) picture->tint[i] = (unsigned char)(rgba >> (24 - 8 * i));
        picture->file[0] = 0;
    }
    if (length < 5 || strcmp(picture->tail + length - 4, ".png")) return 0;
    theme->picture_count++;
    return 1;
}

/* Reads DIR/ID--VARIANT.theme; 0 when it is missing or has a line we do not understand. */
static int read_theme(Theme *theme, const char *dir, const char *id, const char *variant) {
    char path[PATHN];
    long size;
    int good = 1, fits = 1;
    memset(theme, 0, sizeof *theme);
    snprintf(theme->id, sizeof theme->id, "%s", id);
    snprintf(theme->variant, sizeof theme->variant, "%s", variant);
    snprintf(theme->dir, sizeof theme->dir, "%s", dir);
    snprintf(path, sizeof path, "%s/%s--%s.theme", dir, id, variant);
    unsigned char *data = read_all(path, &size);
    if (!data) return 0;
    for (const char *line = (char *)data; good && *line;) {
        char text[400], word[16];
        line = take(text, sizeof text, line, '\n', &fits);
        const char *values = take(word, sizeof word, text, '\t', &fits);
        if (!strcmp(word, "title")) take(theme->title, sizeof theme->title, values, '\t', &fits);
        else if (!strcmp(word, "preview")) take(theme->preview, sizeof theme->preview, values, '\t', &fits);
        else if (!strcmp(word, "blink")) take(theme->blink, sizeof theme->blink, values, '\t', &fits);
        else if (!strcmp(word, "pack")) take(theme->pack, sizeof theme->pack, values, '\t', &fits);
        else if (!strcmp(word, "colour")) good = read_colour(theme, values);
        else if (!strcmp(word, "marker")) good = read_marker(theme, values);
        else if (!strcmp(word, "layout")) good = theme->centred = !strcmp(values, "notifications");
        else if (!strcmp(word, "picture")) good = read_picture(theme, values, 0);
        else if (!strcmp(word, "tint")) good = read_picture(theme, values, 1);
        else good = !strcmp(word, "about") || !word[0];
        good = good && fits;
        if (!good) logf_("%s: cannot use the line: %s", path, text);
    }
    free(data);
    return good && theme->title[0] && (!theme->preview[0] || is_inside(theme->preview))
           && (!theme->pack[0] || is_inside(theme->pack)) && (!theme->blink[0] || is_inside(theme->blink))
           && theme->colour_count + theme->picture_count + theme->has_marker > 0;
}

/* The themes folders, the owner's first; NULL after the last one. */
static const char *themes_dir(int index) {
    static char own[PATHN];
    if (g_run.themes_override) return index == 0 ? g_run.themes_override : 0;
    if (index == 0) { state_path(own, sizeof own, "packages"); return own; }
    if (index <= g_run.pack_count) return g_run.packs[index - 1];
    return index == g_run.pack_count + 1 ? g_run.shipped : 0;
}

/* Finds the folders of the themes installed one by one, by name. */
static void find_packs(void) {
    char above[PATHN + 4];
    snprintf(above, sizeof above, "%s/..", g_run.shipped);
    void *entry;
    DIR *dir = opendir(above);
    while (dir && (entry = readdir(dir)) && g_run.pack_count < MAX_PACKS) {
        const char *name = qm_dirent_name(entry);
        char path[PATHN];
        if (strncmp(name, "Theme_", 6)) continue;
        if (snprintf(path, sizeof path, "%s/%s", above, name) >= (int)sizeof path) continue;
        int at = g_run.pack_count++;
        for (; at > 0 && strcmp(path, g_run.packs[at - 1]) < 0; at--)
            memcpy(g_run.packs[at], g_run.packs[at - 1], PATHN);
        memcpy(g_run.packs[at], path, PATHN);
    }
    if (dir) closedir(dir);
}

static int find_theme(Theme *theme, const char *id, const char *variant) {
    if (!is_inside(id) || strchr(id, '/') || !is_inside(variant) || strchr(variant, '/')) return 0;
    for (int i = 0; themes_dir(i); i++)
        if (read_theme(theme, themes_dir(i), id, variant)) return 1;
    return 0;
}

/* ---- the colour registry (protocol buffers, layout in nbte/theme.py) ---------------------------------------- */
typedef struct { int number, wire; long start, end; } Field;

static int read_varint(const unsigned char *data, long end, long *at, uint32_t *value) {
    *value = 0;
    for (int shift = 0; *at < end && shift < 35; shift += 7) {
        unsigned char byte = data[(*at)++];
        *value |= (uint32_t)(byte & 0x7F) << shift;
        if (!(byte & 0x80)) return 1;
    }
    return 0;
}

/* The field at *at of a message that ends at END; 0 at the end or when the data is not a message. */
static int next_field(const unsigned char *data, long end, long *at, Field *field) {
    uint32_t tag, length = 0;
    if (*at >= end || !read_varint(data, end, at, &tag)) return 0;
    field->number = (int)(tag >> 3);
    field->wire = (int)(tag & 7);
    field->start = *at;
    if (field->wire == 0) { if (!read_varint(data, end, at, &length)) return 0; field->end = *at; return 1; }
    if (field->wire == 2) { if (!read_varint(data, end, at, &length)) return 0; field->start = *at; }
    else if (field->wire == 1) length = 8;
    else if (field->wire == 5) length = 4;
    else return 0;
    if (length > (uint32_t)(end - field->start)) return 0;
    *at = field->end = field->start + (long)length;
    return 1;
}

static const Colour *find_colour(const Theme *theme, const char *name) {
    for (int i = 0; i < theme->colour_count; i++)
        if (!strcmp(theme->colours[i].name, name)) return &theme->colours[i];
    return 0;
}

static void entry_name(const unsigned char *data, Field entry, char *name, size_t size) {
    Field key, part;
    name[0] = 0;
    for (long at = entry.start; next_field(data, entry.end, &at, &key);) {
        if (key.number != 1 || key.wire != 2) continue;
        for (long inner = key.start; next_field(data, key.end, &inner, &part);)
            if (part.number == 2 && part.wire == 2) {
                snprintf(name, size, "%.*s", (int)(part.end - part.start), (const char *)data + part.start);
                return;
            }
    }
}

typedef struct { char name[112]; long at; } Spot;

/* The colours of one entry: its own (field 3) or the constants of its rule (field 4) as Name/1, Name/2...; how many */
static int entry_colours(const unsigned char *data, Field entry, Spot *spots) {
    char name[96];
    Field field, own = {0, 0, 0, 0}, rule = {0, 0, 0, 0};
    int count = 0;
    entry_name(data, entry, name, sizeof name);
    for (long at = entry.start; next_field(data, entry.end, &at, &field);) {
        if (field.number == 3 && field.wire == 5) own = field;
        if (field.number == 4 && field.wire == 2) rule = field;
    }
    if (own.end) {
        snprintf(spots[0].name, sizeof spots[0].name, "%s", name);
        spots[0].at = own.start;
        return 1;
    }
    for (long at = rule.start; at + 7 <= rule.end && count < MAX_SPOTS; at++) {
        if (memcmp(data + at, "\x0a\x05\x25", 3)) continue;
        spots[count].at = at + 3;
        snprintf(spots[count].name, sizeof spots[count].name, "%s/%d", name, count + 1);
        count++;
        at += 6;
    }
    return count;
}

static int colour_entry(unsigned char *data, Field entry, const Theme *theme) {
    static Spot spots[MAX_SPOTS];
    int changed = 0, count = entry_colours(data, entry, spots);
    for (int i = 0; i < count; i++) {
        const Colour *colour = find_colour(theme, spots[i].name);
        if (colour) { memcpy(data + spots[i].at, colour->stored, 4); changed++; }
    }
    return changed;
}

/* Puts the theme's colours into a registry in place; the number of colours changed, -1 when it is not a registry. */
static int colour_registry(unsigned char *data, long size, const Theme *theme) {
    Field entry;
    long at = 0, done = 0;
    while (next_field(data, size, &at, &entry)) {
        if (entry.number != 1 || entry.wire != 2) return -1;
        done = at;
    }
    if (done != size) return -1;
    int changed = 0;
    for (at = 0; next_field(data, size, &at, &entry);) changed += colour_entry(data, entry, theme);
    return changed;
}

/* ---- the scene files (apply_marker in nbte/theme.py) -------------------------------------------------------- */
/* Where the colour of a named value CO_... starts when one begins at AT: "\x0d" red "\x15" green "\x1d" blue; or 0. */
static long scene_colour(const unsigned char *data, long size, long at) {
    if (data[at] != 0x0a || at + 2 + data[at + 1] + 19 > size || data[at + 1] < 2) return 0;
    if (memcmp(data + at + 2, "CO", 2)) return 0;
    int digit = data[at + 1] > 2 && data[at + 4] >= '0' && data[at + 4] <= '9';
    if (data[at + 1] > 2 + digit && data[at + 4 + digit] != '_') return 0;
    long value = at + 2 + data[at + 1];
    if (memcmp(data + value, "\x12\x11\x2a\x0f\x0d", 5)) return 0;
    if (data[value + 9] != 0x15 || data[value + 14] != 0x1d) return 0;
    return value + 4;
}

/* The bits of a float as a whole number of 1/2^18: this program has no floating point. -1: negative or 2048 and up. */
static long scene_number(const unsigned char *at) {
    uint32_t bits;
    memcpy(&bits, at, 4);
    int shift = 127 + 23 - SCENE_ONE_BITS - (int)(bits >> 23 & 0xFF);
    uint32_t digits = (bits & 0x7FFFFF) | 0x800000;
    if (!bits) return 0;
    if (bits >> 31 || shift < -7) return -1;
    return shift > 23 ? 0 : (long)(shift >= 0 ? digits >> shift : digits << -shift);
}

/* The way back: a number of 1/2^18 as the bits of a float, with TAG (0 to 31) in the bits below it. */
static void put_scene_number(unsigned char *at, long number, int tag) {
    unsigned long long digits = (unsigned long long)number << TAG_BITS | (unsigned)tag;
    int exponent = 127 + 23 - SCENE_ONE_BITS - TAG_BITS;
    while (digits && digits < 0x800000) { digits <<= 1; exponent--; }
    while (digits >= 0x1000000) { digits >>= 1; exponent++; }
    uint32_t bits = digits ? (uint32_t)exponent << 23 | ((uint32_t)digits & 0x7FFFFF) : 0;
    memcpy(at, &bits, 4);
}

/* A number that stands for the stock colour at AT: colours that look the same in a theme still differ in the bits no
 * eye sees, so the running HMI can be changed from any look to any other, the stock one too (live.hpp). */
static uint32_t scene_tag(const unsigned char *at) {
    uint32_t hash = 2166136261u;
    for (int part = 0; part < 3; part++)
        for (int i = 0; i < 4; i++) hash = (hash ^ at[5 * part + i]) * 16777619u;
    return hash;
}

/* Gives the warm colours of a scene the hue of the marker and keeps their brightness; how many. */
static int colour_scene(unsigned char *data, long size, const unsigned char *marker) {
    int changed = 0, top = 1;
    for (int i = 0; i < 3; i++) top = marker[i] > top ? marker[i] : top;
    for (long at = 0; at + 1 < size; at++) {
        long colour = scene_colour(data, size, at);
        if (!colour) continue;
        long red = scene_number(data + colour + 1), green = scene_number(data + colour + 6);
        long blue = scene_number(data + colour + 11), low = green < blue ? green : blue;
        if (red <= 0 || low < 0 || green > red || blue > red || (long long)low * 10 >= (long long)red * WARM_TENTHS)
            continue;
        uint32_t tag = scene_tag(data + colour + 1);
        for (int i = 0; i < 3; i++, tag /= 31)
            put_scene_number(data + colour + 1 + 5 * i, (long)((unsigned long long)red * marker[i] / (unsigned)top),
                             (int)(tag % 31) + 1);
        changed++;
    }
    return changed;
}

/* ---- the place of a number --------------------------------------------------------------------------------- */
/* The number of the Notifications tile. Its field (159 x 117 at 75, 49) sits 16.5 units left of the middle of the tile,
 * where the stock picture has its bubble; a theme with a picture of its own wants it in the middle. The values lie in
 * the layout file as four floats at fixed distances, this group exists there once. 1 = moved, 0 = not found, or not
 * the only one: another firmware, the file stays as it is. */
static int centre_number(unsigned char *data, long size) {
    static const struct { int at; unsigned char value[4]; } field[] = {
        {0, {0, 0, 0x1F, 0x43}}, {25, {0, 0, 0xEA, 0x42}}, {52, {0, 0, 0x96, 0x42}}, {78, {0, 0, 0x44, 0x42}}};
    static const unsigned char middle[4] = {0, 0, 0xB7, 0x42};              /* 91.5 */
    long found = -1;
    for (long at = 0; at + field[3].at + 4 <= size; at++) {
        int same = 0;
        while (same < 4 && !memcmp(data + at + field[same].at, field[same].value, 4)) same++;
        if (same < 4) continue;
        if (found >= 0) return 0;
        found = at;
    }
    if (found < 0) return 0;
    memcpy(data + found + field[2].at, middle, sizeof middle);
    return 1;
}

/* ---- what to write ---------------------------------------------------------------------------------------- */
static void full_path(char *out, size_t size, const char *path) { snprintf(out, size, "%s/%s", g_run.root, path); }

static int root_has(const char *folder, const char *name) {
    char path[PATHN];
    snprintf(path, sizeof path, "%s/%s/%s", g_run.root, folder, name);
    return access(path, F_OK) == 0;
}

/* Scopes are the folders one or two levels below the root that hold widget, widgetasset or assetDB. */
static void find_scopes(const char *parent, int depth) {
    char path[PATHN], scope[96];
    void *entry;
    full_path(path, sizeof path, parent);
    DIR *dir = opendir(path);
    while (dir && (entry = readdir(dir)) && scope_count < MAX_SCOPES) {
        const char *name = qm_dirent_name(entry);
        if (name[0] == '.' || strlen(parent) + strlen(name) + 2 > sizeof scope) continue;
        snprintf(scope, sizeof scope, "%s%s%s", parent, *parent ? "/" : "", name);
        if (root_has(scope, "widget") || root_has(scope, "widgetasset") || root_has(scope, "assetDB"))
            snprintf(scopes[scope_count++], sizeof scopes[0], "%s", scope);
        if (depth < 2) find_scopes(scope, depth + 1);
    }
    if (dir) closedir(dir);
}

static int find_root(void) {
    static const char *const roots[] = {"/opt/hmi/ID5/data/ro", "/fs/sda0/opt/hmi/ID5/data/ro"};
    for (int i = 0; i < (g_run.root_override ? 1 : 2); i++) {
        snprintf(g_run.root, sizeof g_run.root, "%s", g_run.root_override ? g_run.root_override : roots[i]);
        scope_count = 0;
        find_scopes("", 1);
        if (scope_count) return 1;
    }
    return 0;
}

static void add_file(const char *scope, const char *tail, int picture) {
    char path[256];
    if (snprintf(path, sizeof path, "%s/%s", scope, tail) >= (int)sizeof path || plan_count >= MAX_FILES) return;
    if (root_has(scope, tail)) {
        snprintf(plan[plan_count].path, sizeof plan[0].path, "%s", path);
        plan[plan_count++].picture = picture;
    }
}

static int is_planned(const char *path) {
    for (int i = 0; i < plan_count; i++)
        if (!strcmp(plan[i].path, path)) return 1;
    return 0;
}

static int has_sky_shaders(const char *scope) {
    for (size_t i = 0; i < SKY_SHADERS; i++)
        if (!root_has(scope, sky_shaders[i].target) || !root_has(scope, sky_shaders[i].source)) return 0;
    return 1;
}

static void add_picture(const char *scope, const Theme *theme, int picture) {
    const char *tail = theme->pictures[picture].tail;
    int is_sky = !strcmp(tail, SKY_PICTURE), is_floor = !strcmp(tail, FLOOR_PICTURE);
    if (is_floor && root_has(scope, tail) && !root_has(scope, FLOOR_MESH)) {
        logf_("kept the stock floor, no shape to replace: %s", scope);
        g_run.misfits++;
        return;
    }
    if (is_sky && root_has(scope, tail) && !has_sky_shaders(scope)) {
        logf_("kept the stock sky, no shader for pictures: %s", scope);
        g_run.misfits++;
        return;
    }
    add_file(scope, tail, picture);
    for (size_t i = 0; is_sky && root_has(scope, tail) && i < SKY_SHADERS; i++)
        add_file(scope, sky_shaders[i].target, FROM_SHADER);
    if (is_floor && root_has(scope, tail)) add_file(scope, FLOOR_MESH, FROM_MESH);
}

/* The files of the theme, then every file an earlier theme touched and this one does not (they go back to stock). */
static void make_plan(const Theme *theme) {
    plan_count = 0;
    for (int s = 0; theme && s < scope_count; s++) {
        if (theme->colour_count) add_file(scopes[s], REGISTRY, FROM_REGISTRY);
        if (theme->centred) add_file(scopes[s], LAYOUT, FROM_LAYOUT);
        for (size_t i = 0; theme->has_marker && i < sizeof marker_scenes / sizeof *marker_scenes; i++)
            add_file(scopes[s], marker_scenes[i], FROM_SCENE);
        for (int i = 0; i < theme->picture_count; i++) add_picture(scopes[s], theme, i);
    }
    for (int i = 0; i < stock_count && plan_count < MAX_FILES; i++)
        if (!is_planned(stock[i].path)) {
            snprintf(plan[plan_count].path, sizeof plan[0].path, "%s", stock[i].path);
            plan[plan_count++].picture = FROM_STOCK;
        }
}

/* ---- stock copies ----------------------------------------------------------------------------------------- */
static void stock_file(char *out, size_t size, const char *path) {
    int n = snprintf(out, size, "%s/stock/", g_run.state);
    for (; *path && n + 3 < (int)size; path++) {
        if (*path == '/') out[n++] = '_';
        out[n++] = *path == '/' ? '_' : *path;
    }
    out[n] = 0;
}

static void read_stock_list(void) {
    char path[PATHN], line[300];
    long size;
    int fits = 1;
    state_path(path, sizeof path, "stock/stock.txt");
    unsigned char *data = read_all(path, &size);
    for (const char *at = (char *)data; at && *at && stock_count < MAX_FILES;) {
        at = take(line, sizeof line, at, '\n', &fits);
        if (strlen(line) > 9 && is_inside(line + 9) && parse_hex(line, 8, &stock[stock_count].crc))
            snprintf(stock[stock_count++].path, sizeof stock[0].path, "%s", line + 9);
    }
    free(data);
}

static int save_stock_list(void) {
    char path[PATHN], line[300];
    size_t room = (size_t)stock_count * sizeof line + 1, n = 0;
    char *text = malloc(room);
    if (!text) return 0;
    for (int i = 0; i < stock_count; i++)
        n += (size_t)snprintf(text + n, room - n, "%08x %s\n", (unsigned)stock[i].crc, stock[i].path);
    state_path(path, sizeof path, "stock/stock.txt");
    int saved = write_verified(path, (unsigned char *)text, (long)n);
    free(text);
    return saved;
}

/* 1 when we once wrote this content to this file. */
static int is_ours(uint32_t crc, const char *path) {
    char file[PATHN], line[300];
    long size;
    state_path(file, sizeof file, "written.txt");
    char *data = (char *)read_all(file, &size);
    snprintf(line, sizeof line, "%08x %s\n", (unsigned)crc, path);
    int found = data && strstr(data, line) != 0;
    free(data);
    return found;
}

static int remember_written(uint32_t crc, const char *path) {
    char file[PATHN], line[300];
    if (is_ours(crc, path)) return 1;
    state_path(file, sizeof file, "written.txt");
    snprintf(line, sizeof line, "%08x %s\n", (unsigned)crc, path);
    return write_flags(file, line, (long)strlen(line), 0);
}

static Stock *find_stock(const char *path) {
    for (int i = 0; i < stock_count; i++)
        if (!strcmp(stock[i].path, path)) return &stock[i];
    return 0;
}

/* Makes sure the stock copy of one file is there and is the one of the firmware now installed. */
static int keep_stock(const char *path) {
    char file[PATHN], copy[PATHN];
    long size, copy_size = 0;
    full_path(file, sizeof file, path);
    stock_file(copy, sizeof copy, path);
    unsigned char *data = read_all(file, &size), *kept = read_all(copy, &copy_size);
    Stock *entry = find_stock(path);
    uint32_t crc = data ? crc32(data, size) : 0;
    int kept_good = entry && kept && crc32(kept, copy_size) == entry->crc, done = 0;
    free(kept);
    if (kept_good && (!data || crc == entry->crc || is_ours(crc, path))) done = 1;
    else if (!data) logf_("cannot read %s", file);
    else if (is_ours(crc, path)) logf_("the stock copy of %s is damaged", path);
    else if ((entry || stock_count < MAX_FILES) && write_verified(copy, data, size)) {
        if (entry) logf_("new firmware file: %s", path);
        else entry = &stock[stock_count++];
        snprintf(entry->path, sizeof entry->path, "%s", path);
        entry->crc = crc;
        done = 1;
    }
    free(data);
    return done;
}

/* A theme needs every copy. Restore goes on without the files that have none and counts them. */
static int keep_all_stock(int restoring) {
    char folder[PATHN];
    state_path(folder, sizeof folder, "stock");
    make_folders(folder);
    int kept = 0;
    for (int i = 0; i < plan_count; i++) {
        if (keep_stock(plan[i].path)) plan[kept++] = plan[i];
        else if (!restoring) return 0;
        else g_run.lost++;
    }
    plan_count = kept;
    return save_stock_list();
}

/* ---- the system partition --------------------------------------------------------------------------------- */
static int is_writable(const char *path) {
    int fd = open(path, O_WRONLY);                      /* without O_TRUNC: the file is not touched */
    if (fd >= 0) close(fd);
    return fd >= 0;
}

/* Runs the remount commands until PATH is (or is no longer) writable. */
static int remount(const char *path, int want) {
    static const char *const commands[2][3] = {
        {"mount -ur /fs/sda0", "mount -ur qnx6 /fs/sda0", "mount -o remount,ro /fs/sda0"},
        {"mount -uw /fs/sda0", "mount -uw qnx6 /fs/sda0", "mount -o remount,rw /fs/sda0"}};
    const char *test = getenv(want ? "THEMES_MOUNT_RW" : "THEMES_MOUNT_RO");
    for (int i = 0; i < (test ? 1 : 3); i++) {
        const char *command = test ? test : commands[want][i];
        int status = system(command);
        logf_("%s -> %d", command, status);
        if (is_writable(path) == want) return 1;
    }
    return 0;
}

/* ---- writing ---------------------------------------------------------------------------------------------- */
static int same_png_size(const unsigned char *a, long a_size, const unsigned char *b, long b_size) {
    static const unsigned char head[] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    return a_size > 45 && b_size > 45 && !memcmp(a, head, 8) && !memcmp(b, head, 8) && !memcmp(a + 16, b + 16, 8);
}

static int is_png_of(const unsigned char *data, long size, int width, int height) {
    const unsigned char want[] = {0, 0, (unsigned char)(width >> 8), (unsigned char)width,
                                  0, 0, (unsigned char)(height >> 8), (unsigned char)height};
    return size > 45 && !memcmp(data + 16, want, sizeof want);
}

/* The sky and the floor have a size of their own, every other picture the one of its stock file. */
static int picture_fits(const char *tail, const unsigned char *picture, long picture_size,
                        const unsigned char *stock_data, long stock_size) {
    if (!strcmp(tail, SKY_PICTURE)) return is_png_of(picture, picture_size, SKY_WIDTH, SKY_HEIGHT);
    if (!strcmp(tail, FLOOR_PICTURE)) return is_png_of(picture, picture_size, FLOOR_WIDTH, FLOOR_HEIGHT);
    return same_png_size(picture, picture_size, stock_data, stock_size);
}

static unsigned char *mesh_copy(long *size) {
    unsigned char *copy = malloc(sizeof floor_mesh);
    if (copy) memcpy(copy, floor_mesh, sizeof floor_mesh);
    *size = sizeof floor_mesh;
    return copy;
}

/* The shader that goes over the sky shader PATH, from the same scope. */
static unsigned char *picture_shader(const char *path, long *size) {
    char full[PATHN];
    for (size_t i = 0; i < SKY_SHADERS; i++) {
        size_t length = strlen(path), tail = strlen(sky_shaders[i].target);
        if (length < tail || strcmp(path + length - tail, sky_shaders[i].target)) continue;
        snprintf(full, sizeof full, "%s/%.*s%s", g_run.root, (int)(length - tail), path, sky_shaders[i].source);
        return read_all(full, size);
    }
    return 0;
}

/* The picture the theme names for a file, as it has to be written: of the theme, or the stock one in the tint. */
static unsigned char *theme_picture(const Theme *theme, const Picture *named, const unsigned char *data, long data_size,
                                    long *size) {
    char path[PATHN];
    if (!named->file[0]) return tint_png(data, data_size, named->tint, size);
    snprintf(path, sizeof path, "%s/%s", theme->dir, theme->pack[0] ? theme->pack : named->file);
    return theme->pack[0] ? read_packed(path, named->file, size) : read_all(path, size);
}

/* The content a file gets: its stock copy, that copy with the theme's colours or marker, or the theme's picture. */
static unsigned char *wanted_content(const Planned *file, const Theme *theme, long *size) {
    char path[PATHN];
    stock_file(path, sizeof path, file->path);
    unsigned char *data = read_all(path, size);
    const Stock *entry = find_stock(file->path);
    if (!data || !entry || crc32(data, *size) != entry->crc) { free(data); return 0; }
    if (file->picture == FROM_REGISTRY) {
        int changed = colour_registry(data, *size, theme);
        if (changed > 0) g_run.coloured += changed;
    }
    if (file->picture == FROM_SCENE) g_run.coloured += colour_scene(data, *size, theme->marker);
    if (file->picture == FROM_SHADER) { free(data); return picture_shader(file->path, size); }
    if (file->picture == FROM_MESH) { free(data); return mesh_copy(size); }
    if (file->picture == FROM_LAYOUT && !centre_number(data, *size)) {
        logf_("kept the stock layout, the number's field is not there: %s", file->path);
        g_run.misfits++;
    }
    if (file->picture < 0) return data;
    long picture_size = 0;
    const Picture *named = &theme->pictures[file->picture];
    unsigned char *picture = theme_picture(theme, named, data, *size, &picture_size);
    if (picture && picture_fits(named->tail, picture, picture_size, data, *size)) {
        free(data);
        *size = picture_size;
        return picture;
    }
    logf_("kept stock, the picture is %s: %s", picture ? "of another size" : "missing or unreadable", file->path);
    g_run.misfits++;
    free(picture);
    return data;
}

/* ---- what changed, for the running HMI (live.txt, read by live.hpp) ------------------------------------------ */
static char live[MAX_LIVE];
static size_t live_size;

static int ends_with(const char *text, const char *end) {
    size_t length = strlen(text), size = strlen(end);
    return length >= size && !strcmp(text + length - size, end);
}

/* Adds a line once. A list that does not fit is no list: the plugin then asks for a restart. */
static void live_line(const char *format, ...) {
    char line[320];
    va_list args;
    va_start(args, format);
    int n = vsnprintf(line, sizeof line, format, args);
    va_end(args);
    if (n <= 0 || n >= (int)sizeof line || strstr(live, line)) return;
    if (live_size + (size_t)n + 16 > sizeof live) snprintf(line, sizeof line, "incomplete\n");
    if (live_size + strlen(line) >= sizeof live) return;
    memcpy(live + live_size, line, strlen(line) + 1);
    live_size += strlen(line);
}

static void live_colours(const unsigned char *old, const unsigned char *data, long size) {
    static Spot spots[MAX_SPOTS];
    Field entry;
    for (long at = 0; next_field(data, size, &at, &entry);) {
        int count = entry_colours(data, entry, spots);
        for (int i = 0; i < count; i++) {
            const unsigned char *colour = data + spots[i].at;
            if (memcmp(old + spots[i].at, colour, 4))
                live_line("colour %s %02X%02X%02X\n", spots[i].name, colour[3], colour[2], colour[1]);
        }
    }
}

static void live_marker(const unsigned char *old, const unsigned char *data, long size) {
    for (long at = 0; at + 1 < size; at++) {
        long colour = scene_colour(data, size, at);
        if (!colour || !memcmp(old + colour, data + colour, 15)) continue;
        uint32_t bits[6];
        for (int i = 0; i < 6; i++) memcpy(&bits[i], (i < 3 ? old : data) + colour + 1 + 5 * (i % 3), 4);
        live_line("marker %08x %08x %08x %08x %08x %08x\n", bits[0], bits[1], bits[2], bits[3], bits[4], bits[5]);
    }
}

/* Notes how the file on the unit (OLD) differs from the content it gets; by its name, as the way back to stock too. */
static void note_change(const char *path, const unsigned char *old, long old_size, const unsigned char *data,
                        long size) {
    int colours = ends_with(path, REGISTRY), scene = ends_with(path, "/scene.pbx");
    if (ends_with(path, LAYOUT)) { live_line("incomplete\n"); return; }      /* read once, at the start of the HMI */
    if (!colours && !scene) { live_line("file %s\n", path); return; }
    if (!old || old_size != size) live_line("incomplete\n");
    else if (colours) live_colours(old, data, size);
    else live_marker(old, data, size);
}

/* Brings one file to its wanted content; 1 when it was changed, 0 when it already was so, -1 on an error. */
static int write_file(const Planned *file, const Theme *theme) {
    char path[PATHN];
    long size = 0;
    int result = -1;
    full_path(path, sizeof path, file->path);
    unsigned char *data = wanted_content(file, theme, &size);
    if (!data) logf_("no content for %s", file->path);
    else if (same_content(path, data, size)) result = 0;
    else if (g_run.dry) result = 1;
    else {
        uint32_t crc = crc32(data, size);
        long old_size = 0;
        unsigned char *old = read_all(path, &old_size);
        const Stock *entry = find_stock(file->path);
        /* Remembered before the write: after a power cut the file must not look like a new firmware file. */
        if ((entry && entry->crc == crc) || remember_written(crc, file->path))
            result = write_verified(path, data, size) ? 1 : -1;
        if (result == 1) note_change(file->path, old, old_size, data, size);
        free(old);
    }
    if (result == 1) logf_("%s %s", g_run.dry ? "would write" : "wrote", file->path);
    free(data);
    return result;
}

/* Writes every planned file; the number changed, or -1 with everything put back to stock as far as possible. */
static int write_plan(const Theme *theme) {
    int changed = 0;
    for (int i = 0; i < plan_count; i++) {
        int result = write_file(&plan[i], theme);
        if (result < 0) {
            ui("A write failed, going back to stock");
            for (int k = 0; k < plan_count; k++) {
                plan[k].picture = FROM_STOCK;
                if (write_file(&plan[k], 0) < 0) ui("Not restored: file %d, see last.log", k + 1);
            }
            write_state("current.txt", "");
            return -1;
        }
        changed += result;
    }
    return changed;
}

/* Puts THEME (NULL = the stock look) on the unit; the number of changed files or -1. */
static int install(const Theme *theme) {
    char probe[PATHN];
    make_plan(theme);
    if (plan_count && !keep_all_stock(!theme)) { ui("No stock copy, nothing changed"); return -1; }
    if (!plan_count) return 0;
    full_path(probe, sizeof probe, plan[0].path);
    if (!g_run.dry && !is_writable(probe)) {
        g_run.remounted = remount(probe, 1);
        if (!g_run.remounted) { ui("System partition is read-only"); return -1; }
    }
    int changed = write_plan(theme);
    sync();
    if (!g_run.dry) write_state("live.txt", live);
    if (g_run.remounted && !remount(probe, 0)) ui("Still writable: restart the unit");
    return changed;
}

/* ---- commands --------------------------------------------------------------------------------------------- */
static void after_change(int changed) {
    if (g_run.dry) ui("Test run: %d files would change", changed);
    else if (changed) ui("Restart the unit to see it");
    else ui("Already so, nothing to change");
}

static int apply(const char *id, const char *variant) {
    static Theme theme;
    char line[300];
    if (!find_theme(&theme, id, variant)) { ui("This theme cannot be read"); return 1; }
    int changed = install(&theme);
    if (changed < 0) return 1;
    int own_files = 0;
    for (int i = 0; i < plan_count; i++) own_files += plan[i].picture != FROM_STOCK;
    if (!own_files) { ui("Nothing in it fits this unit"); return 1; }
    if (!g_run.dry) {
        snprintf(line, sizeof line, "%s\t%s\t%s\n", theme.id, theme.variant, theme.title);
        write_state("current.txt", line);
    }
    ui("%s: %d files", theme.title, own_files);
    if (g_run.misfits) ui("%d pictures do not fit, kept stock", g_run.misfits);
    logf_("%d colours", g_run.coloured);
    after_change(changed);
    return 0;
}

/* How many files hold something we wrote while the list of stock copies does not know them (the stock folder is gone):
 * the plan of a restore has no line for them, and without this count it would report a stock look that is not there. */
static int unknown_leftovers(void) {
    char file[PATHN], line[300], path[PATHN];
    long size;
    int fits = 1, count = 0;
    uint32_t crc;
    state_path(file, sizeof file, "written.txt");
    unsigned char *list = read_all(file, &size);
    for (const char *at = (char *)list; at && *at;) {
        at = take(line, sizeof line, at, '\n', &fits);
        if (strlen(line) <= 9 || !is_inside(line + 9) || !parse_hex(line, 8, &crc) || find_stock(line + 9)) continue;
        full_path(path, sizeof path, line + 9);
        unsigned char *data = read_all(path, &size);
        if (data && crc32(data, size) == crc) count++;
        free(data);
    }
    free(list);
    return count;
}

static int restore(void) {
    int changed = install(0);
    if (changed < 0) return 1;
    g_run.lost += unknown_leftovers();
    if (g_run.lost) {
        ui("%d files have no good stock copy", g_run.lost);
        after_change(changed);
        return 1;
    }
    if (!g_run.dry) write_state("current.txt", "");
    ui("Stock look");
    after_change(changed);
    return 0;
}

/* 1 when a file on the unit still holds something we wrote. */
static int still_there(void) {
    char path[PATHN];
    long size;
    for (int i = 0; i < stock_count; i++) {
        full_path(path, sizeof path, stock[i].path);
        unsigned char *data = read_all(path, &size);
        uint32_t crc = data ? crc32(data, size) : 0;
        free(data);
        if (data && crc != stock[i].crc && is_ours(crc, stock[i].path)) return 1;
    }
    return 0;
}

typedef struct { char id[64], variant[64]; } Look;

/* Themes by name, the base of a theme before its variants. */
static int goes_before(const Look *look, const Look *other) {
    int order = strcmp(look->id, other->id);
    if (order || !strcmp(other->variant, "base")) return order < 0;
    return !strcmp(look->variant, "base") || strcmp(look->variant, other->variant) < 0;
}

/* The names of the looks in a folder, sorted; how many. */
static int find_looks(const char *folder, Look *looks) {
    int count = 0;
    void *entry;
    DIR *dir = opendir(folder);
    while (dir && (entry = readdir(dir)) && count < MAX_LOOKS) {
        const char *name = qm_dirent_name(entry), *dashes = strstr(name, "--");
        size_t length = strlen(name);
        Look look;
        if (length < 7 || strcmp(name + length - 6, ".theme") || !dashes || dashes == name) continue;
        size_t id = (size_t)(dashes - name), variant = length - 6 - id - 2;
        if (id >= sizeof look.id || !variant || variant >= sizeof look.variant || id + 2 > length - 6) continue;
        snprintf(look.id, sizeof look.id, "%.*s", (int)id, name);
        snprintf(look.variant, sizeof look.variant, "%.*s", (int)variant, dashes + 2);
        int at = count++;
        for (; at > 0 && goes_before(&look, &looks[at - 1]); at--) looks[at] = looks[at - 1];
        looks[at] = look;
    }
    if (dir) closedir(dir);
    return count;
}

/* Adds the row of one look; 0 when there is no room for it. */
static int add_row(char *rows, size_t size, const char *dir, const Look *look, const char *current) {
    static Theme theme;
    char mark[140];
    size_t used = strlen(rows);
    if (!read_theme(&theme, dir, look->id, look->variant)) return 1;
    snprintf(mark, sizeof mark, "%s\t%s\t", look->id, look->variant);
    int n = snprintf(rows + used, size - used, "%s%s\t%d\t%s%s%s\t%s%s%s\n", mark, theme.title,
                     !strncmp(current, mark, strlen(mark)), theme.preview[0] ? dir : "",
                     theme.preview[0] ? "/" : "", theme.preview, theme.blink[0] ? dir : "",
                     theme.blink[0] ? "/" : "", theme.blink);
    if (n > 0 && (size_t)n < size - used) return 1;
    rows[used] = 0;
    return 0;
}

/* The rows of every theme on the unit; one that lies in two folders is taken from the first. */
static void list_looks(char *rows, size_t size, const char *current) {
    static Look looks[MAX_LOOKS];
    static char seen[MAX_LOOKS][sizeof looks[0].id];
    int seen_count = 0;
    for (int d = 0; themes_dir(d); d++) {
        int count = find_looks(themes_dir(d), looks), before = seen_count;
        for (int i = 0; i < count; i++) {
            int known = 0;
            for (int k = 0; k < before; k++) known = known || !strcmp(seen[k], looks[i].id);
            if (known) continue;
            if (!add_row(rows, size, themes_dir(d), &looks[i], current)) return;
            if (seen_count < MAX_LOOKS) memcpy(seen[seen_count++], looks[i].id, sizeof seen[0]);
        }
    }
}

/* A look in use whose files were removed keeps a row: without it the screen would say the stock look is in use. */
static void keep_current(char *rows, size_t size, const char *current) {
    size_t used = strlen(rows), length = strcspn(current, "\r\n");
    if (!length || strstr(rows, "\t1\t")) return;
    int n = snprintf(rows + used, size - used, "%.*s\t1\t\t\n", (int)length, current);
    if (n < 0 || (size_t)n >= size - used) rows[used] = 0;
}

static int list(void) {
    static char rows[MAX_ROWS_TEXT];
    char path[PATHN];
    long size;
    state_path(path, sizeof path, "current.txt");
    char *current = (char *)read_all(path, &size);
    if (current && current[0] && !still_there()) {
        ui("An update removed the theme");
        write_state("current.txt", "");
        current[0] = 0;
    }
    list_looks(rows, sizeof rows, current ? current : "");
    keep_current(rows, sizeof rows, current ? current : "");
    free(current);
    return write_state("list.txt", rows) ? 0 : 1;
}

/* Restarts the head unit the way App Installer does; the menus read a theme only at their start. The emulator keeps a
 * script that restarts the HMI alone. This program is normally gone before the wait ends. */
static int restart_unit(void) {
    static const char hook[] = "/var/opt/nbtdeck/restart.sh";
    static const char unit[] = "PATH=$PATH:/opt/os/bin:/opt/sys/bin:/opt/core/bin LD_LIBRARY_PATH=$LD_LIBRARY_PATH:"
        "/opt/os/lib:/opt/sys/lib:/opt/core/lib:/opt/car/lib:/opt/conn/lib /opt/core/bin/OnOffDSICommander appreset";
    char command[PATHN];
    const char *test = getenv("THEMES_RESTART");
    int fd = test ? -1 : open(hook, O_RDONLY);
    if (fd >= 0) close(fd);
    if (fd >= 0) snprintf(command, sizeof command, "sh %s", hook);
    else snprintf(command, sizeof command, "%s", test ? test : unit);
    sync();
    int status = system(command);
    logf_("%s -> %d", command, status);
    if (status == 0 && !test) sleep(RESTART_WAIT_S);
    ui("No restart: hold the volume knob");
    ui("for 30 seconds");
    return 1;
}

/* ---- main ------------------------------------------------------------------------------------------------- */
/* Takes run.lock; 0 when another run holds it. A lock whose process is gone is taken over. */
static int take_lock(char *lock, size_t size) {
    char pid[16];
    long length;
    state_path(lock, size, "run.lock");
    unsigned char *data = read_all(lock, &length);
    int holder = data ? (int)strtol((char *)data, 0, 10) : 0;
    free(data);
    if (holder > 0 && kill(holder, 0) == 0) return 0;
    unlink(lock);
    int fd = open(lock, O_WRONLY | O_CREAT | O_EXCL, 0644);
    if (fd < 0) return 0;
    close(fd);
    snprintf(pid, sizeof pid, "%d\n", (int)getpid());
    return write_flags(lock, pid, (long)strlen(pid), O_TRUNC);
}

static void finish(int failed) {
    char text[MAX_UI * 100];
    size_t n = 0;
    text[0] = 0;
    for (int i = 0; i < g_run.ui_count; i++) n += (size_t)snprintf(text + n, sizeof text - n, "%s\n", g_run.ui[i]);
    write_state("ui.txt", text);
    write_state("state.txt", failed ? "error\n" : "ok\n");
}

static int usage(void) {
    logf_("themes " THEMES_VERSION "\nusage: themes-qnx list | apply ID VARIANT | restore | restart "
          "[--dry-run] [--root DIR] [--state DIR] [--themes DIR]");
    return 2;
}

int main(int argc, char **argv) {
    const char *words[3] = {"", "", ""};
    char path[PATHN], lock[PATHN];
    int count = 0, failed;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--dry-run")) g_run.dry = 1;
        else if (!strcmp(argv[i], "--root") && i + 1 < argc) g_run.root_override = argv[++i];
        else if (!strcmp(argv[i], "--state") && i + 1 < argc) g_run.state = argv[++i];
        else if (!strcmp(argv[i], "--themes") && i + 1 < argc) g_run.themes_override = argv[++i];
        else if (count < 3 && argv[i][0] != '-') words[count++] = argv[i];
        else return usage();
    }
    int listing = !strcmp(words[0], "list"), applying = !strcmp(words[0], "apply");
    int restarting = !strcmp(words[0], "restart");
    if (count != (applying ? 3 : 1)) return usage();
    if (!listing && !applying && !restarting && strcmp(words[0], "restore")) return usage();
    const char *slash = strrchr(argv[0], '/');
    snprintf(g_run.shipped, sizeof g_run.shipped, "%.*s", slash ? (int)(slash - argv[0]) : 1, slash ? argv[0] : ".");
    find_packs();

    make_folders(g_run.state);
    if (!take_lock(lock, sizeof lock)) { logf_("another run is active"); return 3; }
    write_state("state.txt", "running\n");
    state_path(path, sizeof path, listing ? "list.log" : restarting ? "restart.log" : "last.log");
    g_run.log_fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    logf_("themes " THEMES_VERSION " %s %s %s%s", words[0], words[1], words[2], g_run.dry ? " (test run)" : "");
    if (restarting) failed = restart_unit();
    else if (!find_root()) { ui("No HMI data on this unit"); failed = 1; }
    else {
        read_stock_list();
        failed = listing ? list() : applying ? apply(words[1], words[2]) : restore();
    }
    finish(failed);
    unlink(lock);
    return failed;
}
