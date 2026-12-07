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
    if (argc < 4 || argc > 5) { goto error; }

    // check file folders and extensions
    // argv[1]: images/*.png
    char* ext = strrchr(argv[1], '.');
    if (strncmp(argv[1], "images/", 7) != 0 ||
        ext == NULL || strcmp(ext, ".png") != 0) { 
            printf("argv[1] err\n");
            goto error; }

    // argv[2]: -r or -w flag
    int is_read = (argc == 4) && (strncmp(argv[2], "-r", 2) == 0);
    int is_write = (argc == 5) && (strncmp(argv[2], "-w", 2) == 0);
    if (!is_read && !is_write) { 
        printf("argv[2] err\n");
        goto error; }

    // argv[3]: dmaps/*.dmap
    ext = strrchr(argv[3], '.');
    if (strncmp(argv[3], "dmaps/", 6) != 0 ||
        ext == NULL || strcmp(ext, ".dmap") != 0) { 
            printf("argv[3] err\n");
            goto error; }
     
    // argv[4]: configs/*.txt (optional, for -w)
    ext = strrchr(argv[4], '.');
    if (ext == NULL) { goto error; }
    int is_config = (strncmp(argv[4], "configs/", 8) == 0) && (strcmp(ext, ".txt") == 0);
    if (!is_config && !is_write) { 
        printf("argv[4] err\n");
        goto error; }

    if (is_read) {
        return INPUT_READ;
    } else {
        return INPUT_WRITE;
    }

    error:
        printf("\nUsage: ./fractal-stack <images/name.png> {-r | -w} <dmaps/name.dmap> {<configs/config1.txt>}\n");
        printf("Give config file and -w flag to re-render fractal or -r to load a previous render.\n\n");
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