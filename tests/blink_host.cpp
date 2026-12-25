// Host side of test_blink_file.py: prints what blink_file.hpp makes of the file named on the command line.
#include <stdio.h>
#include <stdlib.h>
#include "../src/blink_file.hpp"

static unsigned brightest(const unsigned char* pixels, unsigned size) {
    unsigned most = 0;
    for (unsigned i = 0; i < size; i++) most = pixels[i] > most ? pixels[i] : most;
    return most;
}

int main(int argc, char** argv) {
    FILE* file = argc > 1 ? fopen(argv[1], "rb") : 0;
    if (!file) return 2;
    static unsigned char all[1 << 20];
    unsigned size = (unsigned)fread(all, 1, sizeof all, file);
    fclose(file);
    unsigned char* data = (unsigned char*)malloc(size ? size : 1);     // exact size: the sanitizer sees a read past it
    for (unsigned i = 0; i < size; i++) data[i] = all[i];
    blink::Picture pictures[blink::kMaxPictures];
    unsigned largest = 0, count = blink::readFile(data, size, pictures, &largest);
    printf("pictures %u\n", count);
    unsigned char* room = (unsigned char*)malloc(largest + 1);
    for (unsigned i = 0; i < count; i++) {
        const unsigned char* at = pictures[i].data;
        printf("picture %u %u %u\n", pictures[i].width, pictures[i].height, pictures[i].channels);
        for (unsigned n = 0; n < pictures[i].runs; n++) {
            blink::Run run;
            at = blink::readRun(pictures[i], at, (unsigned)(data + size - at), &run);
            printf("run %u %u %u %u", run.x, run.y, run.width, run.height);
            unsigned bytes = run.width * run.height * pictures[i].channels;
            for (unsigned step = 0; step <= blink::kFadeSteps; step++)
                printf(" %u", brightest(blink::mix(run, bytes, step, room), bytes));
            printf("\n");
        }
    }
    free(room);
    free(data);
    return 0;
}
