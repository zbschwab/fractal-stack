#include <stdio.h>
#include <stdlib.h>

#include "colorize.h"
#include "util.h"

int colorize_fractal(char** argv) {
    dmap_t dmap;
    if (read_dmap(argv[3], &dmap) != 0) {
        fprintf(stderr, "Failed to parse dmap file %s in colorize.c.\n", argv[2]);
        perror(NULL);
        return 1;
    }

    // make rgb buffer to write to png
    uint8_t *rgb_buf = (uint8_t*)malloc(3 * dmap.width * dmap.height * sizeof(uint8_t));

    // write image to images/*.png
    if (write_png(argv[1], &dmap, rgb_buf, dmap.width, dmap.height) != 0) {
        fprintf(stderr, "Failed to parse dmap file %s in colorize.c.\n", argv[2]);
        perror(NULL);
        return 1;
    }

    free(rgb_buf);

    return 0;
}