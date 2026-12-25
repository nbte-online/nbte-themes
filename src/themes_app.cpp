// themes_app.cpp - libThemes.so: the "Themes" screen in iDrive for NBT Evo.
//
// The screen only drives the themes-qnx helper that lives next to this library (all file work, stock copies and
// verification happen there, see themes.c). It starts the helper in the background, waits for <state>/state.txt and
// shows <state>/ui.txt. The rows come from <state>/list.txt; the first row is always the stock look.
//
// ids shared with res/Themes.xml:
//   hmiState 100  the list (raListModel 49; a press on a row = raAction 28 { 1 -> row }, the focused
//                 row = raAction 30), the picture of the focused look 56, button How to (raAction 29)
//   hmiState 130  one look: title 51, result lines 52..54, preview picture 55, button 156 (raAction 26) applies it,
//                 button 158 (raAction 31) restarts the unit; it shows up once a look was changed;
//                 button 159 (raAction 32, text 58) turns the lights that blink on and off, for looks that have them
//   hmiState 110  how-to text
//   entryButton 1 the row in ConnectedDrive, only on a unit without the Apps app
// Log: /dev/shmem/Themes-app.log
#include "nbte_plugin.hpp"
#include "nbte_apps.hpp"
#include "nbte_text.hpp"
#include "blink.hpp"
#include "live.hpp"

namespace {

const unsigned kMainState = 100, kEntryButton = 1;
const unsigned kActApply = 26, kActPick = 28, kActHowTo = 29, kActFocusRow = 30, kActRestart = 31;
const unsigned kActBlink = 32, kBlinkModel = 58, kBlinkButton = 159;
const unsigned kListModel = 49, kNoteModel = 48;
const unsigned kTitleModel = 51, kLineModel = 52, kLineCount = 3, kPictureModel = 55;
const unsigned kListPictureModel = 56;
const unsigned kApplyButton = 156, kRestartButton = 158;
const unsigned kEventMain = 60, kEventLook = 61, kEventHowTo = 62;
const char* const kStateDir = "/var/opt/themes";
const unsigned kPollMs = 700, kMaxPolls = 260;       // about three minutes, then the screen stops waiting
const int kMaxRows = 40;
const int kMaxPicture = 512 * 1024;

struct Look { char id[64], variant[64], title[96], preview[256], blink[256]; bool used; };

Look g_looks[kMaxRows];
int g_count;
int g_picked;
int g_pictured = -1;                                 // the look whose picture the list shows now
bool g_busy, g_applying;
bool g_changed;                                      // the files differ from what the menus show until a restart
unsigned g_polls;
bool g_blinkOn;                                      // the owner's switch, blink.txt
char g_blinkFile[256];                               // the lights of the look the menus show, "" = none
nbte::Timer g_timer;
char g_helper[256];

// The file with a 0 after it into a buffer of CAPACITY bytes; -1 when there is none.
int readFile(const char* path, char* data, int capacity) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    int size = 0;
    while (size < capacity - 1) {
        int n = (int)read(fd, data + size, (size_t)(capacity - 1 - size));
        if (n <= 0) break;
        size += n;
    }
    close(fd);
    data[size] = 0;
    return size;
}

int readState(const char* name, char* data, int capacity) {
    char path[128];
    snprintf(path, sizeof path, "%s/%s", kStateDir, name);
    return readFile(path, data, capacity);
}

// Copies the text up to END (or the end of the line) and returns what follows it.
const char* take(char* out, size_t size, const char* text, char end) {
    size_t n = 0;
    for (; *text && *text != end && *text != '\n'; text++)
        if (n + 1 < size) out[n++] = *text;
    out[n] = 0;
    return *text == end && *text ? text + 1 : text;
}

void setText(unsigned model, const char* text) { nbte::updateText(nbte::app(), model, *text ? text : " "); }

void setEnabled(bool enabled) {
    bmw::Parcel value(enabled);
    nbte::app()->setProperty(kApplyButton, bmw::kPropEnabled, value);
}

void showBlink(const Look& look) {
    bmw::Parcel value(look.blink[0] != 0);
    nbte::app()->setProperty(kBlinkButton, bmw::kPropVisible, value);
    setText(kBlinkModel, g_blinkOn ? "Blinking lights: on" : "Blinking lights: off");
}

void showRestart(bool shown) {
    bmw::Parcel value(shown);
    nbte::app()->setProperty(kRestartButton, bmw::kPropVisible, value);
}

bool findHelper() {
    static const char* const folders[] = {"/var/opt/hmi/data/ID5/Plugins/Themes", "/opt/hmi/ID5/data/rw/Plugins/Themes",
                                          "/opt/hmi/ID5/data/ro/Plugins/Themes",
                                          "/fs/sda0/opt/hmi/ID5/data/rw/Plugins/Themes"};
    for (unsigned i = 0; i < sizeof folders / sizeof folders[0]; i++) {
        snprintf(g_helper, sizeof g_helper, "%s/themes-qnx", folders[i]);
        if (access(g_helper, F_OK) == 0) return true;
    }
    return false;
}

// ---- the list ---------------------------------------------------------------------------------------------------
void readLooks() {
    static char text[16384];
    bool any = false;
    memset(g_looks, 0, sizeof g_looks);
    snprintf(g_looks[0].title, sizeof g_looks[0].title, "Stock look");
    g_count = 1;
    if (readState("list.txt", text, sizeof text) > 0)
        for (const char* at = text; *at && g_count < kMaxRows;) {
            Look& look = g_looks[g_count++];
            char used[4];
            at = take(look.id, sizeof look.id, at, '\t');
            at = take(look.variant, sizeof look.variant, at, '\t');
            at = take(look.title, sizeof look.title, at, '\t');
            at = take(used, sizeof used, at, '\t');
            at = take(look.preview, sizeof look.preview, at, '\t');
            at = take(look.blink, sizeof look.blink, at, '\n');
            look.used = used[0] == '1';
            any = any || look.used;
            if (!look.id[0] || !look.variant[0]) g_count--;
            if (*at == '\n') at++;
        }
    g_looks[0].used = !any;
    if (findHelper()) {                              // the sketch of the stock look lies next to the helper
        snprintf(g_looks[0].preview, sizeof g_looks[0].preview, "%s", g_helper);
        char* name = strrchr(g_looks[0].preview, '/') + 1;
        snprintf(name, g_looks[0].preview + sizeof g_looks[0].preview - name, "stock-preview.png");
    }
}

void showLooks() {
    bmw::Map<unsigned, bmw::Variant> cells;
    bmw::DataTableBase table(&cells, 1);
    for (int row = 0; row < g_count; row++) {
        char text[120];
        snprintf(text, sizeof text, "%s%s", g_looks[row].title, g_looks[row].used ? "  (in use)" : "");
        bmw::Variant& cell = cells[(unsigned)row];
        delete cell.m_obj;
        unsigned short units[sizeof text];           // UTF-16: a plain string is shown as Latin-1, not Cyrillic
        nbte_utf16(text, units, sizeof text);
        cell.m_obj = new bmw::Variant::ObjectContainer<bmw::BasicString<unsigned short> >(units);
    }
    nbte::app()->updateModel(kListModel, table);
}

void showPicture(unsigned model, const Look& look) {
    char* data = look.preview[0] ? static_cast<char*>(malloc(kMaxPicture)) : 0;
    int size = data ? readFile(look.preview, data, kMaxPicture) : -1;
    nbte::showPng(nbte::app(), model, size > 0 ? reinterpret_cast<unsigned char*>(data) : 0,
                  size > 0 ? (unsigned)size : 0);
    free(data);
}

// The picture beside the list: the look of the focused row.
void showListPicture(int row) {
    if (row < 0 || row >= g_count || row == g_pictured) return;
    g_pictured = row;
    showPicture(kListPictureModel, g_looks[row]);
}

// Before any row has the focus the list shows the look in use.
void showPictureInUse() {
    for (int row = 0; row < g_count; row++)
        if (g_looks[row].used) return showListPicture(row);
}

void showLines(const char* text) {
    for (unsigned i = 0; i < kLineCount; i++) {
        char line[96];
        text = take(line, sizeof line, text, '\n');
        setText(kLineModel + i, line);
    }
}

void showLook() {
    const Look& look = g_looks[g_picked];
    setText(kTitleModel, look.title);
    showLines(g_busy ? "One moment..." : look.used ? "In use now" : "");
    showPicture(kPictureModel, look);
    setEnabled(!g_busy && !look.used);
    showRestart(g_changed && !g_busy);
    showBlink(look);
}

// ---- lights that blink ------------------------------------------------------------------------------------------
void readBlinkSwitch() {
    char text[8] = "";
    readState("blink.txt", text, sizeof text);
    g_blinkOn = !strncmp(text, "on", 2);
}

void writeBlinkSwitch() {
    char path[128];
    snprintf(path, sizeof path, "%s/blink.txt", kStateDir);
    mkdir(kStateDir, 0775);
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    const char* text = g_blinkOn ? "on\n" : "off\n";
    if (fd < 0 || write(fd, text, strlen(text)) < 0) nbte::log("blink.txt: errno %d", qm_errno);
    if (fd >= 0) close(fd);
}

// Blinks what the look on the screen has. After a change the menus show the look before it until the restart, so the
// lights of the new one have to wait.
void followBlink() {
    const char* file = "";
    for (int row = 0; row < g_count; row++)
        if (g_looks[row].used) file = g_looks[row].blink;
    if (!g_changed) snprintf(g_blinkFile, sizeof g_blinkFile, "%s", file);
    bool wanted = g_blinkOn && g_blinkFile[0] && !g_changed;
    if (wanted == blink::running()) return;
    if (wanted) blink::start(nbte::app(), g_blinkFile);
    else blink::stop();
}

// ---- the helper -------------------------------------------------------------------------------------------------
// In a process group of its own and with default signals, so that nothing the HMI does stops a write halfway.
bool spawnHelper(const char* command, const char* id, const char* variant) {
    char* argv[] = {g_helper, const_cast<char*>(command), const_cast<char*>(id), const_cast<char*>(variant), 0};
    if (!id) argv[2] = 0;
    char path[] = "PATH=/proc/boot:/bin:/usr/bin:/sbin:/usr/sbin";
    char libraries[] = "LD_LIBRARY_PATH=/proc/boot:/lib:/usr/lib";
    char* environment[] = {path, libraries, 0};
    struct qm_inheritance inherit;
    memset(&inherit, 0, sizeof inherit);
    inherit.flags = QM_SPAWN_SETGROUP | QM_SPAWN_SETSIGDEF | QM_SPAWN_SETSIGMASK;
    inherit.pgroup = QM_SPAWN_NEWPGROUP;
    inherit.sigdefault[0] = inherit.sigdefault[1] = ~0ul;
    int null = open("/dev/null", O_RDWR);
    if (null < 0) return false;
    int descriptors[3] = {null, null, null};
    int pid = spawn(g_helper, 3, descriptors, &inherit, argv, environment);
    close(null);
    nbte::log("%s %s %s: pid %d", command, id ? id : "", id ? variant : "", pid);
    return pid > 0;
}

void poll();

bool startHelper(const char* command, const char* id, const char* variant) {
    char path[128];
    if (g_busy || !findHelper()) return false;
    mkdir(kStateDir, 0775);
    snprintf(path, sizeof path, "%s/state.txt", kStateDir);
    unlink(path);                                    // no file yet = the helper has not started
    if (!spawnHelper(command, id, variant)) return false;
    g_busy = true;
    g_polls = 0;
    g_timer.start(nbte::app(), kPollMs, &poll);
    return true;
}

// Shows the look that was written without a restart when that works; LINES is what the page then says. Once a change
// has to wait for the restart, later ones do too: the menus no longer show what the files held before.
void showNow(char* lines, size_t size) {
    bool clock = false;
    blink::stop();
    if (!g_changed) g_changed = !live::change("/var/opt/themes/live.txt", &clock);
    if (!g_changed) snprintf(lines, size, "Done\n%s", clock ? "The clock follows after a restart" : "");
}

void poll() {
    char state[16] = "", lines[640] = "";
    readState("state.txt", state, sizeof state);
    bool done = !strncmp(state, "ok", 2) || !strncmp(state, "error", 5);
    if (!done && ++g_polls < kMaxPolls) {
        g_timer.start(nbte::app(), kPollMs, &poll);
        return;
    }
    g_busy = false;
    readState("ui.txt", lines, sizeof lines);
    if (g_applying) {
        g_applying = false;
        nbte::log("apply: %s", done ? state : "no answer");
        if (strstr(lines, "Restart the unit")) showNow(lines, sizeof lines);
        showLines(done ? lines : "No answer, see last.log");
        showRestart(g_changed);
        startHelper("list", 0, 0);                   // the "in use" mark moves
        return;
    }
    readLooks();
    followBlink();
    showLooks();
    if (g_pictured < 0 || g_pictured >= g_count) showPictureInUse();
    setText(kNoteModel, lines[0] ? lines : "Pick a look");
    if (g_picked >= g_count) g_picked = 0;
    setEnabled(!g_looks[g_picked].used);
}

// The int argument 1 of a list action, -1 when there is none.
int rowOf(const bmw::Variant* index) {
    if (!index || !index->m_obj || index->m_obj->type() != bmw::Variant::kTypeInt) return -1;
    int row;
    memcpy(&row, reinterpret_cast<const char*>(index->m_obj) + sizeof(void*), sizeof row);
    return row;
}

// ---- the screen -------------------------------------------------------------------------------------------------
bool onPick(void*, const bmw::Map<unsigned, bmw::Variant>& args) {
    int row = rowOf(args.find(1));
    if (row < 0 || row >= g_count) return false;
    g_picked = row;
    nbte::log("pick: row %d of %d", row, g_count);
    showLook();
    nbte::app()->triggerEvent(kEventLook);
    return true;
}

bool onFocusRow(void*, const bmw::Map<unsigned, bmw::Variant>& args) {
    showListPicture(rowOf(args.find(1)));
    return true;
}

bool onHowTo(const bmw::Parcel&) {
    nbte::app()->triggerEvent(kEventHowTo);
    return true;
}

bool onApply(const bmw::Parcel&) {
    const Look& look = g_looks[g_picked];
    if (g_busy) return true;
    bool started = g_picked ? startHelper("apply", look.id, look.variant) : startHelper("restore", 0, 0);
    g_applying = started;
    showLines(started ? "Working, keep the ignition on..." : "The helper did not start");
    if (started) setEnabled(false);
    return true;
}

// The helper outlives the HMI. An answer comes only when the unit did not restart.
bool onRestart(const bmw::Parcel&) {
    if (g_busy || !startHelper("restart", 0, 0)) return true;
    g_applying = true;
    showLines("Restarting...");
    return true;
}

bool onBlink(const bmw::Parcel&) {
    g_blinkOn = !g_blinkOn;
    writeBlinkSwitch();
    showBlink(g_looks[g_picked]);
    followBlink();
    return true;
}

void onMainScreen(bool shown) {
    if (shown && !g_busy) startHelper("list", 0, 0);
}

bool start(bmw::PluginApp* app) {
    bmw::MapDelegate pick;
    pick.object = app;
    pick.stub = &onPick;
    app->addHandlerWithMap(kActPick, pick);
    pick.stub = &onFocusRow;
    app->addHandlerWithMap(kActFocusRow, pick);
    nbte::onAction(app, kActHowTo, &onHowTo);
    nbte::onAction(app, kActApply, &onApply);
    nbte::onAction(app, kActRestart, &onRestart);
    nbte::onAction(app, kActBlink, &onBlink);
    nbte::onScreen(app, kMainState, bmw::kHandlerFocus, &onMainScreen);
    nbte::showEntryWithoutApps(app, kEntryButton);
    g_busy = g_applying = g_changed = false;
    g_pictured = -1;
    readLooks();
    readBlinkSwitch();
    followBlink();
    showLooks();
    showPictureInUse();
    return true;
}

void finalize(bmw::PluginApp*) {
    g_timer.stop();
    live::cancel();
    blink::stop();
}

} // namespace

NBTE_OPEN_SCREEN(nbte::app(), kEventMain)
NBTE_PLUGIN("Themes", &start, &finalize)
