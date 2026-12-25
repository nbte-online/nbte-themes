// Host side of test_live_file.py: prints what live_file.hpp makes of the file named on the command line.
#include <stdio.h>
#include <stdlib.h>
#include "../src/live_file.hpp"

int main(int argc, char** argv) {
    FILE* file = argc > 1 ? fopen(argv[1], "rb") : 0;
    if (!file) return 2;
    static char all[1 << 16];
    size_t size = fread(all, 1, sizeof all - 1, file);
    fclose(file);
    char* text = (char*)malloc(size + 1);                         // exact size: the sanitizer sees a read past it
    memcpy(text, all, size);
    text[size] = 0;
    static live::Changes changes;
    printf("%s\n", live::readChanges(text, &changes) ? "live" : "restart");
    for (unsigned i = 0; i < changes.colourCount; i++) {
        const live::Colour& c = changes.colours[i];
        printf("colour %s %u %u %u\n", c.name, c.rgb[0], c.rgb[1], c.rgb[2]);
    }
    for (unsigned i = 0; i < changes.markerCount; i++) {
        const live::Marker& m = changes.markers[i];
        printf("marker %08x %08x\n", ~m.hidden[0], m.fresh[0]);
    }
    printf("pictures %d floor %d sky %d clock %d\n", changes.pictures, changes.floor, changes.sky, changes.clock);
    free(text);
    return 0;
}
