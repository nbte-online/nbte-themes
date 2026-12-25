/* live_file.hpp - what a run of themes-qnx changed (live.txt), read for live.hpp. No HMI calls, so host tests build it.
 *
 * live.txt has one change per line:
 *   colour NAME RRGGBB          a text colour of the registries
 *   marker o1 o2 o3 n1 n2 n3    the focus colour of a scene: bits of the three old and the three new floats
 *   file PATH                   a picture, the floor's shape or a shader has new content
 *   incomplete                  something changed that this file cannot tell: only a restart shows it
 *
 * The old floats are kept with all bits inverted: the memory of the HMI is searched for them, and this list is in it.
 */
#ifndef THEMES_LIVE_FILE_HPP
#define THEMES_LIVE_FILE_HPP

#ifdef QNX_TARGET
#include "qnxmini.h"
#else
#include <string.h>
#endif

namespace live {

const unsigned kMaxColours = 128, kMaxMarkers = 256, kNameSize = 64;

struct Colour {
    char name[kNameSize];
    unsigned char rgb[3];
};

struct Marker {
    unsigned hidden[3];                              // the old floats, inverted
    unsigned fresh[3];
};

struct Changes {
    Colour colours[kMaxColours];
    Marker markers[kMaxMarkers];
    unsigned colourCount, markerCount;
    bool pictures, floor, sky, clock;                // clock: a colour chosen by a rule, which only a start reads
};

inline bool readHex(const char** text, unsigned* value) {
    const char* at = *text;
    while (*at == ' ') at++;
    const char* first = at;
    for (*value = 0; at - first < 8; at++) {
        char c = *at;
        int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
                  : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (digit < 0) break;
        *value = *value << 4 | (unsigned)digit;
    }
    *text = at;
    return at != first && (*at == ' ' || *at == '\n' || !*at);
}

inline bool readColour(const char* at, Changes* out) {
    size_t length = strcspn(at, " \n");
    unsigned value;
    if (memchr(at, '/', length)) return out->clock = true;
    if (out->colourCount == kMaxColours || length >= kNameSize) return false;
    Colour& colour = out->colours[out->colourCount];
    memcpy(colour.name, at, length);
    colour.name[length] = 0;
    at += length;
    if (!readHex(&at, &value)) return false;
    for (int i = 0; i < 3; i++) colour.rgb[i] = (unsigned char)(value >> (16 - 8 * i));
    out->colourCount++;
    return true;
}

/* Pure red, 1 0 0, is also the first row of every matrix that does not turn anything: in memory nobody can tell. */
inline bool looksLikeMatrix(const unsigned* floats) {
    return floats[0] == 0x3f800000 && !floats[1] && !floats[2];
}

/* False also when one old colour has two new ones: in memory nobody can tell their places apart. */
inline bool readMarker(const char* at, Changes* out) {
    Marker marker;
    for (int i = 0; i < 6; i++)
        if (!readHex(&at, i < 3 ? &marker.hidden[i] : &marker.fresh[i - 3])) return false;
    if (looksLikeMatrix(marker.hidden)) return true;           // that one place follows after a restart
    for (int i = 0; i < 3; i++) marker.hidden[i] = ~marker.hidden[i];
    for (unsigned i = 0; i < out->markerCount; i++)
        if (!memcmp(out->markers[i].hidden, marker.hidden, sizeof marker.hidden))
            return !memcmp(out->markers[i].fresh, marker.fresh, sizeof marker.fresh);
    if (out->markerCount == kMaxMarkers) return false;
    out->markers[out->markerCount++] = marker;
    return true;
}

inline bool readFileLine(const char* at, Changes* out) {
    char path[256];
    size_t length = strcspn(at, "\n");
    if (length >= sizeof path) return false;
    memcpy(path, at, length);
    path[length] = 0;
    const char* end = strrchr(path, '.');
    if (!end) return false;
    if (!strcmp(end, ".png")) return out->pictures = true;
    if (strstr(path, "floorShape.rsvi")) return out->floor = true;
    if (strstr(path, "/mat_sky.")) return out->sky = true;
    return false;
}

/* False when the changes cannot all be shown without a restart. */
inline bool readChanges(const char* text, Changes* out) {
    memset(out, 0, sizeof *out);
    while (*text) {
        bool good = !strncmp(text, "colour ", 7) ? readColour(text + 7, out)
                  : !strncmp(text, "marker ", 7) ? readMarker(text + 7, out)
                  : !strncmp(text, "file ", 5) && readFileLine(text + 5, out);
        if (!good) return false;
        text += strcspn(text, "\n");
        if (*text) text++;
    }
    return true;
}

}  // namespace live

#endif  // THEMES_LIVE_FILE_HPP
