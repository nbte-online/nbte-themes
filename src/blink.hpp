/* blink.hpp - lights of a look that blink while the menus stand still.
 *
 * Why: the HMI reads its pictures once, and draws only when something on the screen changes. A garland that blinks
 * needs both: new pixels in a texture that is loaded, and a reason to draw.
 *
 * How: the HMI's render thread waits for events in CHmiEventQueue::pop. A timer of the plugin says which mix of the
 * two frames is wanted and wakes that wait (controllerWake); before the next wait the hook of nbte_controller.hpp runs
 * on the render thread, writes the parts that differ (glTexSubImage2D) and marks the scene as changed, so the render
 * loop draws it. The lights fade from one frame to the other in kFadeSteps steps. One picture goes in per pass of that
 * loop, and none for a moment after a key: an upload takes time a moving menu needs for its own frames.
 *
 * Textures are found by the size of their picture: the image objects of the HMI are searched by vtable, off the render
 * thread. Before every upload the object is read again through /proc/self/as, which fails instead of crashing when it
 * is gone; then the search starts over. A picture whose size fits two textures is left alone.
 *
 * Only on the firmware the addresses come from (checked before the first call); elsewhere nothing blinks.
 *
 *   blink::start(app, "/path/look--base.blink");   // false: no such file, damaged, or other firmware
 *   blink::stop();                                 // puts frame one back; in finalize too
 */
#ifndef THEMES_BLINK_HPP
#define THEMES_BLINK_HPP

#include "nbte_controller.hpp"
#include "nbte_firmware.hpp"
#include "nbte_hmiscan.hpp"
#include "nbte_plugin.hpp"
#include "blink_file.hpp"

namespace blink {
namespace {

const unsigned kHoldMs = 500, kFadeMs = 70, kMaxFile = 4 * 1024 * 1024;
const unsigned kFirstSearch = 7, kLastSearch = 230;            // fades between two searches: 5 s, later 160 s
const unsigned kImageVtable = 0x382ded0, kBitmapVtable = 0x378b3f8;
const unsigned kDisplayHolder = 0x227640;                      // returns the holder of the display service
const unsigned kFormatRgba = 0xe, kFormatRgb = 0xc;            // of a bitmap
const unsigned kTexture2d = 0x0de1, kTextureBinding = 0x8069, kUnpackAlignment = 0x0cf5, kUnsignedByte = 0x1401;
const unsigned kGlRgba = 0x1908, kGlRgb = 0x1907;

const nbte::FirmwareWord kFirmware[] = {
    {0x227640, 0xe92d4df0u}, {0x227644, 0xe28db01cu}, {0x227648, 0xe24dd030u}, {0x227650, 0xebff9661u},
    {0x382ded0, 0x0288af54u}, {0x382ded8, 0x018be148u},
};

struct Gl {
    void* (*context)();
    void (*integer)(unsigned name, int* value);
    void (*bind)(unsigned target, unsigned texture);
    void (*store)(unsigned name, int value);
    void (*part)(unsigned target, int level, int x, int y, int width, int height, unsigned format, unsigned type,
                 const void* pixels);
    unsigned (*error)();
};

/* The timer's thread writes `wanted` and the image addresses, the render thread `shown`, `queue` and lost images. */
struct State {
    Gl gl;
    unsigned char *data, *mixed;                // the file; room for one run between the two frames
    Picture pictures[kMaxPictures];
    volatile unsigned images[kMaxPictures];     // the image object of each picture, 0 = not found yet
    bool proven[kMaxPictures];                  // an upload into it gave no GL error
    volatile bool refused[kMaxPictures];        // an upload gave one: never again
    unsigned painted[kMaxPictures];             // the step each texture holds
    unsigned count;
    volatile unsigned wanted, shown;            // steps: 0 = the first frame, kFadeSteps = the second
    volatile bool moving;                       // a key came: no uploads until the timer sees a quiet hold
    bool rising;
    void* volatile queue;                       // the render thread's
    volatile bool lost, ticking;
    bool running, patched;
    int renderFile, searchFile;                 // /proc/self/as, one per thread: they share no file position
    unsigned untilSearch, searchPause;
    nbte::Timer timer;
};

State& state() {
    static State the;
    return the;
}

bool peek(int file, unsigned address, void* out, unsigned size) {
    return address > 0x10000 && !(address & 3) && lseek(file, (off_t)address, SEEK_SET) == (off_t)address &&
           read(file, out, size) == (ssize_t)size;
}

/* The texture of the image object, 0 when the object is gone or its picture is not `picture`. */
unsigned textureOf(int file, unsigned image, const Picture& picture) {
    unsigned object[16], bitmap[9];
    if (!peek(file, image, object, sizeof object) || object[0] != kImageVtable || !object[5]) return 0;
    if (!peek(file, object[15], bitmap, sizeof bitmap) || bitmap[0] != kBitmapVtable) return 0;
    bool fits = bitmap[6] == picture.width && bitmap[7] == picture.height &&
                bitmap[8] == (picture.channels == 4 ? kFormatRgba : kFormatRgb);
    return fits ? object[5] : 0;
}

/* ---- on the render thread ------------------------------------------------------------------------------------- */

void upload(const Picture& picture, unsigned texture, unsigned step) {
    const Gl& gl = state().gl;
    const unsigned char* at = picture.data;
    gl.bind(kTexture2d, texture);
    for (unsigned i = 0; i < picture.runs; i++) {
        Run run;
        at = readRun(picture, at, kMaxFile, &run);               // the whole file was checked when it was read
        const unsigned char* pixels = mix(run, run.width * run.height * picture.channels, step, state().mixed);
        gl.part(kTexture2d, 0, (int)run.x, (int)run.y, (int)run.width, (int)run.height,
                picture.channels == 4 ? kGlRgba : kGlRgb, kUnsignedByte, pixels);
    }
}

/* Marks the scene as changed, as the HMI does after an animation step: its loop then draws one frame. */
void askForDrawing() {
    unsigned holder = reinterpret_cast<unsigned (*)()>(kDisplayHolder)();
    unsigned service = holder ? *reinterpret_cast<unsigned*>(holder + 8) : 0;
    if (service) *reinterpret_cast<volatile unsigned*>(service + 8) |= 2u;
}

/* Writes step `step` into the texture of picture `i`; false when it is not there. */
bool paint(unsigned i, unsigned step) {
    State& s = state();
    unsigned image = s.images[i];
    if (!image || s.refused[i]) return false;
    unsigned texture = textureOf(s.renderFile, image, s.pictures[i]);
    if (!texture) {
        s.images[i] = 0;
        s.lost = true;
        return false;
    }
    int bound = -1, alignment = -1;
    s.gl.integer(kTextureBinding, &bound);
    s.gl.integer(kUnpackAlignment, &alignment);
    if (bound < 0 || alignment < 1) return false;                // what cannot be put back is not touched
    if (!s.proven[i]) s.gl.error();                              // an error from before is not ours
    s.gl.store(kUnpackAlignment, 1);
    upload(s.pictures[i], texture, step);
    if (!s.proven[i]) s.refused[i] = s.gl.error() != 0;
    s.proven[i] = true;
    s.gl.bind(kTexture2d, (unsigned)bound);
    s.gl.store(kUnpackAlignment, alignment);
    return true;
}

/* Paints one picture that holds another step and comes back for the next; the last one asks for the drawing. */
void beforeWait(void* queue) {
    State& s = state();
    if (s.queue ? s.queue != queue : !s.gl.context()) return;    // another thread's queue
    s.queue = queue;
    unsigned wanted = s.wanted;
    if (s.shown == wanted || (s.moving && s.running)) return;    // stop() does not wait for a quiet menu
    for (unsigned i = 0; i < s.count; i++) {
        if (s.painted[i] == wanted) continue;
        s.painted[i] = wanted;
        if (paint(i, wanted)) return nbte::controllerWake(queue);
    }
    askForDrawing();
    s.shown = wanted;
}

void onKey(unsigned, unsigned) { state().moving = true; }

/* ---- on the timer's thread ------------------------------------------------------------------------------------ */

/* The one image object with the size of `picture`; 0 when there is none, or two with different textures. */
unsigned onlyImage(const unsigned* found, unsigned n, const Picture& picture) {
    unsigned image = 0, texture = 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned other = textureOf(state().searchFile, found[i], picture);
        if (!other || other == texture) continue;
        if (texture) return 0;
        image = found[i], texture = other;
    }
    return image;
}

void search() {
    State& s = state();
    static unsigned found[1024];
    bool missing = false;
    for (unsigned i = 0; i < s.count; i++) missing = missing || (!s.images[i] && !s.refused[i]);
    if (s.lost) s.lost = false, s.searchPause = kFirstSearch, s.untilSearch = kFirstSearch;
    if (!missing || (s.untilSearch && --s.untilSearch)) return;
    unsigned n = nbte::findObjects(&kImageVtable, 1, found, sizeof found / sizeof found[0]), there = 0;
    for (unsigned i = 0; i < s.count; i++) {
        if (!s.images[i]) s.images[i] = onlyImage(found, n, s.pictures[i]);
        there += s.images[i] != 0;
    }
    nbte::log("blink: %u of %u pictures found among %u images", there, s.count, n);
    s.untilSearch = s.searchPause;
    s.searchPause = s.searchPause * 2 < kLastSearch ? s.searchPause * 2 : kLastSearch;
}

void tick() {
    State& s = state();
    if (!s.running) return;
    s.ticking = true;
    if (!s.patched && nbte::controllerReady()) {
        s.patched = nbte::controllerPatch(&onKey, 0, &beforeWait) == 0;
        nbte::log("blink: hook %s", s.patched ? "set" : "refused");
        if (!s.patched) s.running = false;
    }
    bool end = !s.wanted || s.wanted == kFadeSteps;
    if (s.patched && end) search();
    if (s.moving) {
        s.moving = false;                                        // set again by every key: then one more hold
        end = true;
    } else if (s.patched && s.shown == s.wanted) {               // a slow unit takes longer, it does not skip
        if (end) s.rising = !s.wanted;
        s.wanted += s.rising ? 1 : -1;
        nbte::controllerWake(s.queue);
        end = !s.wanted || s.wanted == kFadeSteps;
    }
    s.ticking = false;
    if (s.running) s.timer.start(nbte::app(), end ? kHoldMs : kFadeMs, &tick);
}

bool loadGl(Gl* gl) {
    void* egl = dlopen("libEGL.so.1", QM_RTLD_NOW);
    void* gles = dlopen("libGLESv2.so.1", QM_RTLD_NOW);
    if (!egl || !gles) return false;
    *(void**)&gl->context = dlsym(egl, "eglGetCurrentContext");
    *(void**)&gl->integer = dlsym(gles, "glGetIntegerv");
    *(void**)&gl->bind = dlsym(gles, "glBindTexture");
    *(void**)&gl->store = dlsym(gles, "glPixelStorei");
    *(void**)&gl->part = dlsym(gles, "glTexSubImage2D");
    *(void**)&gl->error = dlsym(gles, "glGetError");
    return gl->context && gl->integer && gl->bind && gl->store && gl->part && gl->error;
}

/* The pictures of the file at `path` into the state; false when it is missing, too large or damaged. */
bool loadFile(const char* path) {
    State& s = state();
    int file = open(path, O_RDONLY);
    if (file < 0) return false;
    long size = (long)lseek(file, 0, 2), got = 0;                // 2 = SEEK_END
    unsigned char* data = size > 0 && size <= (long)kMaxFile ? static_cast<unsigned char*>(malloc(size)) : 0;
    lseek(file, 0, SEEK_SET);
    while (data && got < size) {
        long n = (long)read(file, data + got, (size_t)(size - got));
        if (n <= 0) break;
        got += n;
    }
    close(file);
    unsigned largest = 0;
    s.count = data && got == size ? readFile(data, (unsigned)size, s.pictures, &largest) : 0;
    s.mixed = s.count ? static_cast<unsigned char*>(malloc(largest + 1)) : 0;
    if (!s.mixed) s.count = 0;
    if (!s.count) free(data);
    s.data = s.count ? data : 0;
    return s.count != 0;
}

void closeFiles() {
    State& s = state();
    if (s.renderFile >= 0) close(s.renderFile);
    if (s.searchFile >= 0) close(s.searchFile);
    s.renderFile = s.searchFile = -1;
}

}  // namespace

inline bool running() { return state().running; }

/* Puts frame one back and takes everything out. The file's memory is given up, not freed, when the render thread does
 * not answer: it may be reading it. */
inline void stop() {
    State& s = state();
    if (!s.data) return;
    s.running = false;
    s.timer.stop();
    for (int i = 0; i < 200 && s.ticking; i++) usleep(10000);    // a search takes about a second
    s.wanted = 0;
    for (int i = 0; i < 60 && s.patched && s.queue && s.shown; i++) {
        nbte::controllerWake(s.queue);
        usleep(10000);
    }
    if (s.patched) nbte::controllerUnpatch();
    s.patched = false;
    if (nbte::controllerState().busy) nbte::log("blink: the render thread did not answer");
    else free(s.data), free(s.mixed), closeFiles();
    s.data = 0;
    nbte::log("blink: off");
}

inline bool start(bmw::PluginApp* app, const char* path) {
    State& s = state();
    stop();
    unsigned bad = 0;
    if (!nbte::firmwareMatches(kFirmware, sizeof kFirmware / sizeof kFirmware[0], &bad)) {
        nbte::log("blink: other firmware at %08x", bad);
        return false;
    }
    if (!loadGl(&s.gl) || !loadFile(path)) {
        nbte::log("blink: cannot use %s", path);
        return false;
    }
    s.renderFile = open("/proc/self/as", O_RDONLY);
    s.searchFile = open("/proc/self/as", O_RDONLY);
    for (unsigned i = 0; i < kMaxPictures; i++) {
        s.images[i] = 0;
        s.proven[i] = s.refused[i] = false;
        s.painted[i] = 0;
    }
    s.wanted = s.shown = 0;
    s.queue = 0;
    s.lost = s.ticking = s.moving = false;
    s.untilSearch = 0;
    s.searchPause = kFirstSearch;
    s.running = true;
    s.timer.start(app, kHoldMs, &tick);
    nbte::log("blink: %u pictures from %s", s.count, path);
    return true;
}

}  // namespace blink

#endif  // THEMES_BLINK_HPP
