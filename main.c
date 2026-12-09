#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>

#include "compute.h"
#include "colorize.h"

enum { INPUT_ERR, INPUT_READ, INPUT_WRITE };

int compute_fractal(char** argv);

int colorize_fractal(char** argv);

int check_input(int argc, char** argv) {
    if (argc < 5 || argc > 6) { goto error; }

    // check file folders and extensions
    // argv[1]: images/*.png
    char* ext = strrchr(argv[1], '.');
    if (strncmp(argv[1], "images/", 7) != 0 ||
        ext == NULL || strcmp(ext, ".png") != 0) { goto error; }

    // argv[2]: -r or -w flag
    int is_read = (argc == 5) && (strncmp(argv[2], "-r", 2) == 0);
    int is_write = (argc == 6) && (strncmp(argv[2], "-w", 2) == 0);
    if (!is_read && !is_write) { goto error; }

    // argv[3]: dmaps/*.dmap
    ext = strrchr(argv[3], '.');
    if (strncmp(argv[3], "dmaps/", 6) != 0 ||
        ext == NULL || strcmp(ext, ".dmap") != 0) { goto error; }

    // argv[4]: color-configs/*.txt
    ext = strrchr(argv[4], '.');
    if (strncmp(argv[4], "color-configs/", 14) != 0 ||
        ext == NULL || strcmp(ext, ".txt") != 0) { goto error; }

    // argv[5]: render-configs/*.txt (optional, for -w)
    if (argc == 6) {
        ext = strrchr(argv[5], '.');
        if (ext == NULL) { goto error; }
        int is_rconfig = (strncmp(argv[5], "render-configs/", 15) == 0) && (strcmp(ext, ".txt") == 0);
        if (!is_rconfig && !is_write) { goto error; }
    }

    if (is_read) {
        return INPUT_READ;
    } else {
        return INPUT_WRITE;
    }

    error:
        printf("\nUsage: ./fractal-stack <images/name.png> {-r | -w} <dmaps/name.dmap> <color-configs/color-config1.txt> {<render-configs/render-config1.txt>}\n");
        printf("Give config files and -w flag to re-render fractal or -r to load a previous render.\n
                Give hex codes without a #. The gradient from hex1 to hex2 is used to color the final image.\n");
        return 1;
}

int main(int argc, char** argv) {
    int render_mode = check_input(argc, argv);
    if (render_mode == INPUT_ERR) { exit(1); }

    // render fractal
    if (render_mode == INPUT_WRITE) {
        if (compute_fractal(argv) != 0) { exit(1); }
    }

    // colorize fractal: read in just-rendered or previously rendered fractal and colorize
    if (colorize_fractal(argv) != 0) { exit(1); }

    exit(0);
}