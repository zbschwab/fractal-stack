#include "colorize.h"
#include <stdio.h>

#define DMAP_VERSION 1

// saves one layer (the N and S grids) to a .dmap file
int dmap_write(const char* path, uint32_t width, uint32_t height, const uint32_t* N, const uint32_t* S) {
    if (width == 0 || height == 0) {
        fprintf(stderr, "%s: bad dimensions\n", path);
        return -1;
    }

    size_t pixels = width;
    pixels = pixels * height;

    FILE* f = fopen(path, "wb");
    if (f == NULL){
        perror(path);
        return -1;
    }

    uint32_t header[3];
    header[0] = DMAP_VERSION;
    header[1] = width;
    header[2] = height;

    // magic, header, n, s
    int failed = 0;
    if (fwrite("DMAP", 1, 4, f) != 4) {
        failed = 1;
    }
    if (fwrite(header, sizeof(uint32_t), 3, f) != 3) {
        failed = 1;
    }
    if (fwrite(N, sizeof(uint32_t), pixels, f) != pixels) {
        failed = 1;
    }
    if (fwrite(S, sizeof(uint32_t), pixels, f) != pixels) {
        failed = 1;
    }
    if (fclose(f) != 0) {
        failed = 1;
    }
    if (failed == 1) {
        fprintf(stderr, "%s: failed to write\n", path);
        return -1;
    }
    return 0;
}

/* int dmap_read(const char* path, dmap_t* out) {
    // open file, check "DMAP" + version
    // read width/height, check file size matches
    // malloc N and S and read them in
} */

