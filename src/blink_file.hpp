/* blink_file.hpp - reads the file of the lights that blink (written by nbte/theme_blink.py, layout there).
 *
 * Pure: no head unit calls, so a host test runs it on good and on damaged files. Nothing is copied: the runs point into
 * the data, which has to stay. All numbers are read byte by byte, QNX traps unaligned word loads.
 */
#ifndef THEMES_BLINK_FILE_HPP
#define THEMES_BLINK_FILE_HPP

#include <stddef.h>

namespace blink {

const unsigned kMaxPictures = 8, kMaxSide = 2048;
const unsigned kFadeSteps = 4;              // from the first frame to the second

struct Picture {
    unsigned width, height, channels, runs;
    const unsigned char* data;              // the runs, one after another
};

struct Run {
    unsigned x, y, width, height;
    const unsigned char* frames[2];
};

inline unsigned number(const unsigned char* at, unsigned bytes) {
    unsigned value = 0;
    for (unsigned i = 0; i < bytes; i++) value |= static_cast<unsigned>(at[i]) << (8 * i);
    return value;
}

/* The run at `at`, which has `room` bytes; returns what follows it, 0 when it does not fit the file or the picture. */
inline const unsigned char* readRun(const Picture& picture, const unsigned char* at, unsigned room, Run* run) {
    if (room < 8) return 0;
    run->x = number(at, 2), run->y = number(at + 2, 2);
    run->width = number(at + 4, 2), run->height = number(at + 6, 2);
    if (!run->width || !run->height || run->x + run->width > picture.width || run->y + run->height > picture.height)
        return 0;
    unsigned size = run->width * run->height * picture.channels;     // at most 2048 * 2048 * 4
    if ((room - 8) / 2 < size) return 0;
    run->frames[0] = at + 8;
    run->frames[1] = at + 8 + size;
    return at + 8 + 2 * size;
}

/* The `size` bytes of the run at step `step`: a frame of the file for the two ends, else their mix, made in `room`. */
inline const unsigned char* mix(const Run& run, unsigned size, unsigned step, unsigned char* room) {
    if (!step || step >= kFadeSteps) return run.frames[step ? 1 : 0];
    const unsigned char *from = run.frames[0], *to = run.frames[1];
    for (unsigned i = 0; i < size; i++)
        room[i] = static_cast<unsigned char>((from[i] * (kFadeSteps - step) + to[i] * step) / kFadeSteps);
    return room;
}

/* Checks the whole file and fills `pictures`; returns their number, 0 for a file that cannot be used. `largest` gets
 * the bytes of its largest run in one frame. */
inline unsigned readFile(const unsigned char* data, unsigned size, Picture* pictures, unsigned* largest) {
    if (size < 12 || number(data, 4) != 0x4b4c424eu || number(data + 4, 4) != 1) return 0;     // "NBLK", version 1
    unsigned count = number(data + 8, 4);
    const unsigned char *at = data + 12, *end = data + size;
    if (count > kMaxPictures) return 0;
    for (unsigned i = 0; i < count; i++) {
        Picture& picture = pictures[i];
        if (end - at < 16) return 0;
        picture.width = number(at, 4), picture.height = number(at + 4, 4);
        picture.channels = number(at + 8, 4), picture.runs = number(at + 12, 4);
        picture.data = at += 16;
        if (picture.width > kMaxSide || picture.height > kMaxSide) return 0;
        if (picture.channels != 3 && picture.channels != 4) return 0;
        for (unsigned n = 0; n < picture.runs; n++) {
            Run run;
            at = readRun(picture, at, static_cast<unsigned>(end - at), &run);
            if (!at) return 0;
            unsigned bytes = run.width * run.height * picture.channels;
            if (bytes > *largest) *largest = bytes;
        }
    }
    return at == end ? count : 0;
}

}  // namespace blink

#endif  // THEMES_BLINK_FILE_HPP
