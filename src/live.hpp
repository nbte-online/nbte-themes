/* live.hpp - shows a look that was just written without a restart of the HMI.
 *
 * Why: the HMI reads pictures, colours and shaders from its files once and keeps them. themes-qnx has changed the
 * files; the same changes have to be made to the copies in memory.
 *
 * How, by kind of change (live_file.hpp reads the list):
 *   pictures   the HMI's resource manager is asked to forget a picture and to read it again. Widgets keep the object
 *              they have, so the texture of the new object is swapped into the old one; the new object then goes away
 *              together with the old texture.
 *   floor      the same with the vertex and index buffers of the mesh.
 *   sky        its shader object compiles the new files into a new program.
 *   colours    are set in the colour registry, the way the HMI's own inspector does it.
 *   marker     the focus colour has no name: its three floats are searched in memory and overwritten. themes-qnx puts
 *              a mark in their lowest bits, so that no two colours of a look are the same.
 *   clock      the registry holds a rule for it, which picks one of two colours. The rule keeps both as objects of
 *              their own: they get the new colours and the rule passes the right one on.
 *
 * Searches run on the caller's thread, changes on the HMI's render thread, between two frames (the hook of
 * nbte_controller.hpp). Every object is read through /proc/self/as and checked before it is used.
 *
 * Only on the firmware the addresses come from; elsewhere the answer is "no" and the restart shows the look.
 *
 *   live::change("/var/opt/themes/live.txt", &clock)   // true: the menus show the new look; takes 2 to 6 seconds
 *   live::cancel();                                    // in finalize
 */
#ifndef THEMES_LIVE_HPP
#define THEMES_LIVE_HPP

#include "nbte_controller.hpp"
#include "nbte_firmware.hpp"
#include "nbte_hmiscan.hpp"
#include "nbte_plugin.hpp"
#include "live_file.hpp"

namespace live {
namespace {

const unsigned kImageResource = 0x378ebb0, kMeshResource = 0x378ecb0, kShader = 0x378b7f8, kRegistry = 0x378f304;
const unsigned kRegistrySecond = 0x378f330;                    // its second base class
const unsigned kTextureHolder = 0x378b0e0, kMeshHolder = 0x378b1d8, kGeometry = 0x378b250;
const unsigned kRule = 0x37e0e94, kRuleSecond = 0x37e0ec4;     // a colour chosen between two
const unsigned kColourValue = 0x378eaa4, kColourType = 0x3898474;
const unsigned kFloorNumber = 0x38f002c3;                      // the resource number of the floor's mesh
const unsigned kMaxObjects = 512, kMaxSpots = 512, kMaxShaders = 64, kMaxFile = 32 * 1024, kBuckets = 1024;
const unsigned kPicturesPerPass = 4, kWaitMs = 20000;

const unsigned kImageVtable = 0x382ded0;
const unsigned kDisplayHolder = 0x227640;                      // returns the holder of the display service

const nbte::FirmwareWord kLiveFirmware[] = {
    {0x227640, 0xe92d4df0u}, {0x227644, 0xe28db01cu}, {0x227648, 0xe24dd030u}, {0x227650, 0xebff9661u},
    {0x382ded0, 0x0288af54u}, {0x382ded8, 0x018be148u},
    {0x210174, 0xe28fc636u}, {0x20ea1c, 0xe28fc636u}, {0x2937e28, 0xe51ff004u}, {0x18be05c, 0xe92d4830u},
    {0x18be060, 0xe590300cu}, {0x18be0a4, 0xe92d4830u}, {0x18be0a8, 0xe590300cu}, {0x20cf4c, 0xe28fc636u},
    {0x20cf50, 0xe28cca26u}, {0x20cf54, 0xe5bcf92cu}, {0x18c439c, 0xe92d4870u}, {0x18c43a0, 0xe59f5200u},
    {0x22436c, 0xe92d4800u}, {0x224370, 0xe590000cu}, {0x378ebb0, 0x0190739cu}, {0x378ecb0, 0x01908f10u},
    {0x378b0e0, 0x018a52d8u}, {0x378b1d8, 0x018a9e10u}, {0x378b250, 0x018abed4u}, {0x378b7f8, 0x018c55c4u},
    {0x378f304, 0x0192b700u}, {0x378f330, 0x0192b6f8u}, {0x382dee8, 0x0288a9a8u},
    {0x37e0e94, 0x01a5133cu}, {0x378eaa4, 0x018fc3fcu},
};

/* The few calls of the graphics library this needs. */
struct Gl {
    void* (*context)();
    void (*integer)(unsigned name, int* value);
    void (*bind)(unsigned target, unsigned texture);
    void (*store)(unsigned name, int value);
    void (*part)(unsigned target, int level, int x, int y, int width, int height, unsigned format, unsigned type,
                 const void* pixels);
    unsigned (*error)();
};

struct Spot {
    unsigned address, marker;
};

struct List {
    unsigned at[kMaxObjects], count;

    void add(unsigned address) {
        if (count < kMaxObjects) at[count++] = address;
    }
};

/* One change. The caller's thread fills it, then only the render thread uses it until `done`. */
struct Job {
    Changes changes;
    List pictures, meshes, shaders, registries;
    Spot spots[kMaxSpots];
    unsigned spotCount;
    unsigned sky;                                              // the shader object
    unsigned char* skyCode[2];                                 // new vertex and fragment shader
    unsigned skySize[2];
    int file;                                                  // /proc/self/as
    Gl gl;
    void (*deleteShader)(unsigned);
    void (*deleteProgram)(unsigned);
    void* queue;
    unsigned next;                                             // the picture that is next
    unsigned swapped, coloured, marked;
    bool ruleLeft;                                             // a rule's colour was not found: it needs a restart
    bool held, floorDone, skyDone;
    volatile bool done, cancelled, running;
};

Job& job() {
    static Job the;
    return the;
}

/* A word-aligned piece of our own memory; a read through the file fails where a pointer would crash. */
bool peek(unsigned address, void* out, unsigned size) {
    int file = job().file;
    return address > 0x10000 && !(address & 3) && lseek(file, (off_t)address, SEEK_SET) == (off_t)address &&
           read(file, out, size) == (ssize_t)size;
}

unsigned word(unsigned address) {
    unsigned value = 0;
    return peek(address, &value, sizeof value) ? value : 0;
}

/* ---- the search ----------------------------------------------------------------------------------------------- */

unsigned bucketOf(unsigned value) { return (value * 2654435761u) >> 22; }

/* Finds all kinds in one pass: a scan takes more than a second. */
struct Finder {
    unsigned char filled[kBuckets];

    void prepare() {
        const unsigned kinds[] = {kImageResource, kMeshResource, kShader, kRegistry};
        memset(filled, 0, sizeof filled);
        for (unsigned i = 0; i < 4; i++) filled[bucketOf(kinds[i])] = 1;
        for (unsigned i = 0; i < job().changes.markerCount; i++)
            filled[bucketOf(~job().changes.markers[i].hidden[0])] = 1;
    }

    bool see(const unsigned* words, unsigned address) {
        if (filled[bucketOf(words[0])]) look(words, address);
        return true;
    }

    void look(const unsigned* words, unsigned address) {
        Job& j = job();
        if (words[0] == kImageResource) return j.pictures.add(address);
        if (words[0] == kMeshResource) return j.meshes.add(address);
        if (words[0] == kShader) return j.shaders.add(address);
        if (words[0] == kRegistry && words[1] == kRegistrySecond) return j.registries.add(address);
        for (unsigned i = 0; i < j.changes.markerCount && j.spotCount < kMaxSpots; i++) {
            const unsigned* hidden = j.changes.markers[i].hidden;
            if (words[0] != ~hidden[0] || words[1] != ~hidden[1] || words[2] != ~hidden[2]) continue;
            Spot spot = {address, i};
            j.spots[j.spotCount++] = spot;
            return;
        }
    }
};

/* Which of the shader objects is the sky's: a material keeps the shader's name right before its address. */
struct SkyFinder {
    unsigned shaders[8], count, sky;

    bool see(const unsigned* words, unsigned) {
        for (unsigned i = 0; i < count; i++)
            if (words[1] == shaders[i] && word(words[0]) == 0x5f74616d && word(words[0] + 4) == 0x00796b73)   // mat_sky
                sky = shaders[i];
        return !sky;
    }
};

/* The lengths of the two binaries of a sky shader: the stock one or the one of a look. */
bool skyLengths(unsigned shader) {
    unsigned vertex = word(shader + 0x20), fragment = word(shader + 0x24);
    return (vertex == 868 && fragment == 1273) || (vertex == 708 && fragment == 970);
}

unsigned findSky() {
    SkyFinder finder;
    memset(&finder, 0, sizeof finder);
    const List& all = job().shaders;
    for (unsigned i = 0; i < all.count && finder.count < 8; i++)
        if (skyLengths(all.at[i])) finder.shaders[finder.count++] = all.at[i];
    if (finder.count) nbte::scanMemory(2, finder);
    return finder.sky;
}

/* The whole file, 0 when it cannot be read. */
unsigned char* load(const char* path, unsigned* size) {
    int file = open(path, O_RDONLY);
    if (file < 0) return 0;
    unsigned char* data = static_cast<unsigned char*>(malloc(kMaxFile));
    int got = data ? (int)read(file, data, kMaxFile) : -1;
    close(file);
    *size = got > 0 ? (unsigned)got : 0;
    if (*size && *size < kMaxFile) return data;
    free(data);
    return 0;
}

bool prepareSky() {
    Job& j = job();
    static const char folder[] = "/fs/sda0/opt/hmi/ID5/data/ro/bmw/id6l/widgetasset/background/shaders/mat_sky.";
    char path[160];
    for (int i = 0; i < 2; i++) {
        snprintf(path, sizeof path, "%s%s.shd", folder, i ? "frag" : "vert");
        j.skyCode[i] = load(path, &j.skySize[i]);
        if (!j.skyCode[i]) return false;
    }
    j.sky = findSky();
    return j.sky != 0;
}

/* ---- on the render thread ------------------------------------------------------------------------------------- */

unsigned manager() {
    static unsigned found = 0;
    if (found) return found;
    unsigned cache = reinterpret_cast<unsigned (*)(const char*)>(0x2937e28)("IHmiResourceManager");
    unsigned holder = cache ? (*reinterpret_cast<unsigned (***)(unsigned)>(cache))[2](cache) : 0;
    return found = holder ? reinterpret_cast<unsigned*>(holder)[2] : 0;
}

void* managerCall(unsigned offset) { return (*reinterpret_cast<void***>(manager()))[offset / 4]; }

void forget(unsigned number) {
    reinterpret_cast<void (*)(unsigned, unsigned*)>(managerCall(0x64))(manager(), &number);
}

unsigned readAgain(unsigned number) {
    return reinterpret_cast<unsigned (*)(unsigned, unsigned*, int)>(managerCall(0x34))(manager(), &number, 1);
}

void acquire(unsigned device) { reinterpret_cast<void (*)(unsigned)>(0x18be05c)(device); }
void release(unsigned device) { reinterpret_cast<int (*)(unsigned)>(0x18be0a4)(device); }
void removeReference(unsigned resource) { reinterpret_cast<void (*)(unsigned)>(0x20cf4c)(resource); }

void swapWords(unsigned a, unsigned b, unsigned first, unsigned count) {
    unsigned *left = reinterpret_cast<unsigned*>(a), *right = reinterpret_cast<unsigned*>(b);
    for (unsigned i = first; i < first + count; i++) {
        unsigned kept = left[i];
        left[i] = right[i];
        right[i] = kept;
    }
}

/* Takes a reference to every object of the list and makes the manager forget it, so that whatever is opened from now
 * on reads the new file. Objects only the manager had go away here; the list keeps the others. */
void hold(List* list, unsigned vtable) {
    unsigned kept = 0;
    for (unsigned i = 0; i < list->count; i++) {
        unsigned at = list->at[i], object[3];
        if (!peek(at, object, sizeof object) || object[0] != vtable || !object[1] || object[1] > 10000) continue;
        __sync_fetch_and_add(reinterpret_cast<unsigned*>(at) + 1, 1);
        forget(object[2]);
        if (word(at + 4) == 1) removeReference(at);
        else list->at[kept++] = at;
    }
    list->count = kept;
}

/* The image object of a picture resource, 0 when it is not what we know. */
unsigned imageOf(unsigned resource) {
    unsigned holder = word(resource) == kImageResource ? word(resource + 12) : 0;
    unsigned image = holder && word(holder) == kTextureHolder ? word(holder + 0xc0) : 0;
    return image && word(image) == kImageVtable ? image : 0;
}

/* Swaps texture (word 5) and bitmap (word 15). What was never uploaded stays so and will upload the new bitmap. */
bool swapPicture(unsigned old, unsigned fresh) {
    unsigned was = imageOf(old), now = imageOf(fresh);
    if (!was || !now || was == now) return false;
    bool uploaded = word(was + 20) != 0;
    if (uploaded) {
        acquire(now);
        if (!word(now + 20)) return false;
        swapWords(was, now, 5, 1);
        *reinterpret_cast<unsigned char*>(was + 52) = 1;       // tells the HMI to set filter and edges at the next use
    }
    swapWords(was, now, 15, 1);
    if (uploaded) release(now);                                // deletes the old texture
    return true;
}

bool swapMesh(unsigned old, unsigned fresh) {
    unsigned was = word(old + 12), now = word(fresh + 12);
    if (word(was) != kMeshHolder || word(now) != kMeshHolder || was == now) return false;
    unsigned shape = word(was + 20), next = word(now + 20);
    if (word(shape) != kGeometry || word(next) != kGeometry || shape == next) return false;
    acquire(now);
    swapWords(was, now, 6, 2);                                 // the ids of the two buffers
    swapWords(shape, next, 3, 9);                              // counts and content
    release(now);
    return true;
}

/* Reads the file of a held resource again, swaps the content and gives the hold back. */
bool renew(unsigned resource, bool (*swap)(unsigned, unsigned)) {
    unsigned number = word(resource + 8), fresh = 0;
    bool good = false;
    if (word(resource + 4) > 1) fresh = readAgain(number);     // 1 = nobody but us needs it any more
    if (fresh) {
        forget(number);
        good = fresh != resource && swap(resource, fresh);
        removeReference(fresh);
    }
    removeReference(resource);
    return good;
}

bool paintSky() {
    Job& j = job();
    if (word(j.sky) != kShader || !skyLengths(j.sky)) return false;
    unsigned* shader = reinterpret_cast<unsigned*>(j.sky);
    unsigned char* flags = reinterpret_cast<unsigned char*>(j.sky + 0x5c);
    unsigned kept[24];
    memcpy(kept, shader, sizeof kept);
    for (int i = 0; i < 8 && j.gl.error(); i++) {}             // an older error would count as ours
    shader[12] = shader[13] = shader[14] = 0;
    *flags &= 0xfe;
    for (int i = 0; i < 2; i++) {
        shader[4 + i] = reinterpret_cast<unsigned>(j.skyCode[i]);
        shader[8 + i] = j.skySize[i];
    }
    bool good = reinterpret_cast<int (*)(unsigned)>(0x18c439c)(j.sky) != 0;
    if (!good) {
        memcpy(shader, kept, sizeof kept);
        return false;
    }
    for (int i = 0; i < 2; i++) shader[4 + i] = kept[4 + i], shader[8 + i] = kept[8 + i];   // ours are freed
    if (kept[12]) j.deleteProgram(kept[12]);
    for (int i = 13; i < 15; i++)
        if (kept[i]) j.deleteShader(kept[i]);
    return true;
}

unsigned colourId(const char* name) {
    void* names = reinterpret_cast<void* (*)(int)>(0x210174)(10);
    return reinterpret_cast<unsigned (*)(void*, const char*)>(0x20ea1c)(names, name);
}

/* The place of a named colour in the registry, 0 when it has none or a rule. */
unsigned colourOf(unsigned registry, const char* name) {
    unsigned id = colourId(name);
    unsigned map = registry + 0x14;
    typedef unsigned (*Find)(unsigned, const unsigned*);
    return (*reinterpret_cast<Find**>(map))[0x30 / 4](map, &id);
}

/* The place of colour NAME/1 or NAME/2: the rule NAME points at its two colours. 0 when there is no such rule. */
unsigned ruleColourOf(unsigned registry, const char* name) {
    char rule[kNameSize];
    const char* slash = strchr(name, '/');
    memcpy(rule, name, slash - name);
    rule[slash - name] = 0;
    unsigned id = colourId(rule), node = word(registry + 0x20), object = 0, colour = 0, seen[5] = {0, 0, 0, 0, 0};
    for (int depth = 0; node && depth < 40; depth++) {         // the tree of the registry's std::map: left, right, id
        if (!peek(node, seen, 20)) return 0;
        if (seen[4] == id) break;
        node = seen[seen[4] < id ? 3 : 2];
    }
    if (!node || seen[4] != id || (slash[1] != '1' && slash[1] != '2')) return 0;
    if (!peek(node + 0x4c, &object, 4) || !peek(object, seen, 8)) return 0;
    if (seen[0] != kRule || seen[1] != kRuleSecond) return 0;
    if (!peek(object + (slash[1] == '1' ? 0x6c : 0xa0), &colour, 4) || !peek(colour, seen, 8)) return 0;
    return seen[0] == kColourValue && seen[1] == kColourType ? colour : 0;
}

void setColours() {
    Job& j = job();
    unsigned registry = j.registries.at[0];
    for (unsigned i = 0; i < j.changes.colourCount; i++) {
        const Colour& colour = j.changes.colours[i];
        bool ofRule = strchr(colour.name, '/') != 0;
        unsigned entry = ofRule ? ruleColourOf(registry, colour.name) : colourOf(registry, colour.name);
        if (!entry) {                                          // a colour of the other brand's menus
            j.ruleLeft |= ofRule;
            continue;
        }
        memcpy(reinterpret_cast<void*>(entry + 8), colour.rgb, 3);
        if (word(entry + 12)) reinterpret_cast<void (*)(unsigned)>(0x22436c)(entry);   // tells who uses it
        j.coloured++;
    }
}

void setMarkers() {
    Job& j = job();
    for (unsigned i = 0; i < j.spotCount; i++) {
        const Marker& marker = j.changes.markers[j.spots[i].marker];
        unsigned now[3];
        if (!peek(j.spots[i].address, now, sizeof now)) continue;
        if (now[0] != ~marker.hidden[0] || now[1] != ~marker.hidden[1] || now[2] != ~marker.hidden[2]) continue;
        memcpy(reinterpret_cast<void*>(j.spots[i].address), marker.fresh, sizeof marker.fresh);
        j.marked++;
    }
}

/* Marks the scene as changed, as the HMI does after an animation step: its loop then draws one frame. */
void askForDrawing() {
    unsigned holder = reinterpret_cast<unsigned (*)()>(kDisplayHolder)();
    unsigned service = holder ? *reinterpret_cast<unsigned*>(holder + 8) : 0;
    if (service) *reinterpret_cast<volatile unsigned*>(service + 8) |= 2u;
}

void beforeWait(void* queue) {
    Job& j = job();
    if (j.done || (j.queue ? j.queue != queue : !j.gl.context())) return;    // another thread's queue
    j.queue = queue;
    if (!j.held) {
        hold(&j.pictures, kImageResource);
        hold(&j.meshes, kMeshResource);
        j.held = true;
    }
    for (unsigned i = 0; i < kPicturesPerPass && j.next < j.pictures.count; i++)
        j.swapped += renew(j.pictures.at[j.next++], &swapPicture);
    if (j.next < j.pictures.count) return nbte::controllerWake(queue);
    for (unsigned i = 0; i < j.meshes.count; i++) {
        bool good = renew(j.meshes.at[i], &swapMesh);
        j.floorDone = j.floorDone || good;
    }
    if (j.sky) j.skyDone = paintSky();
    if (j.registries.count) setColours();
    setMarkers();
    askForDrawing();
    j.done = true;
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

/* ---- on the caller's thread ----------------------------------------------------------------------------------- */

bool readList(const char* path) {
    unsigned size = 0;
    unsigned char* text = load(path, &size);
    if (!text) return false;
    text[size] = 0;                                            // load() leaves room for it
    bool good = readChanges(reinterpret_cast<const char*>(text), &job().changes);
    free(text);
    return good;
}

/* Keeps the meshes that are the floor; the others did not change. */
void onlyFloor(List* meshes) {
    unsigned kept = 0;
    for (unsigned i = 0; i < meshes->count; i++)
        if (word(meshes->at[i] + 8) == kFloorNumber) meshes->at[kept++] = meshes->at[i];
    meshes->count = kept;
}

const char* prepare(const char* path) {
    Job& j = job();
    static Finder finder;
    unsigned bad = 0;
    if (!nbte::firmwareMatches(kLiveFirmware, sizeof kLiveFirmware / sizeof kLiveFirmware[0], &bad))
        return "other firmware";
    if (!readList(path)) return "the list of changes says: restart";
    void* gles = dlopen("libGLESv2.so.1", QM_RTLD_NOW);
    if (!gles || !loadGl(&j.gl)) return "no graphics library";
    *(void**)&j.deleteShader = dlsym(gles, "glDeleteShader");
    *(void**)&j.deleteProgram = dlsym(gles, "glDeleteProgram");
    j.file = open("/proc/self/as", O_RDONLY);
    if (j.file < 0 || !j.deleteShader || !j.deleteProgram) return "no access";
    finder.prepare();
    nbte::scanMemory(3, finder);
    if (!j.changes.pictures) j.pictures.count = 0;
    if (j.changes.floor) onlyFloor(&j.meshes);
    else j.meshes.count = 0;
    if (j.registries.count != 1 && j.changes.colourCount) return "no colour registry";
    if (j.pictures.count == kMaxObjects || j.spotCount == kMaxSpots) return "too many places";
    if (j.changes.sky && !prepareSky()) return "no sky shader";
    return nbte::controllerReady() ? 0 : "the menus are not ready";
}

/* Runs the render thread's part; false when it did not end in time (then nothing it may still use is freed). */
bool runOnRenderThread() {
    Job& j = job();
    if (nbte::controllerPatch(0, 0, &beforeWait)) return false;
    for (unsigned waited = 0; !j.done && waited < kWaitMs && !(j.cancelled && !j.held); waited += 20) {
        if (waited % 200 == 0) nbte::controllerWake(j.queue);
        usleep(20000);
    }
    nbte::controllerUnpatch();
    return j.done;
}

bool complete() {
    const Job& j = job();
    return (!j.changes.pictures || j.swapped) && (!j.changes.floor || j.floorDone) && (!j.changes.sky || j.skyDone) &&
           (!j.changes.colourCount || j.coloured) && (!j.changes.markerCount || j.marked);
}

}  // namespace

/* Makes the changes listed in the file at `path`; true when the menus show them all. `clock` says whether the clock
 * still has its old colour. Not on the HMI's own threads: it waits. */
inline bool change(const char* path, bool* clock) {
    Job& j = job();
    memset(&j, 0, sizeof j);
    j.running = true;
    j.file = -1;
    const char* problem = prepare(path);
    bool ended = !problem && !j.cancelled && runOnRenderThread();
    bool good = ended && complete();
    *clock = j.ruleLeft;
    if (problem) nbte::log("live: %s (pictures %u, shaders %u, registries %u, places %u)", problem, j.pictures.count,
                           j.shaders.count, j.registries.count, j.spotCount);
    else nbte::log("live: %s, pictures %u of %u, floor %d, sky %d, colours %u of %u, markers %u",
                   good ? "done" : "incomplete", j.swapped, j.pictures.count, j.floorDone, j.skyDone, j.coloured,
                   j.changes.colourCount, j.marked);
    if (problem || ended) {
        free(j.skyCode[0]);
        free(j.skyCode[1]);
        if (j.file >= 0) close(j.file);
    }
    j.running = false;
    return good;
}

/* Ends a change that has not started to draw and waits for one that has. */
inline void cancel() {
    job().cancelled = true;
    for (int i = 0; i < 1000 && job().running; i++) usleep(10000);
}

}  // namespace live

#endif  // THEMES_LIVE_HPP
