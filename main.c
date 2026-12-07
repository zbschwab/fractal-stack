#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>

#include "compute.h"

int compute_fractal(char** argv);

int check_input(int argc, char** argv) {
    if (argc != 3) { goto error; }

    // check file folders and extensions
    // argv[1]: images/*.png
    char* ext = strrchr(argv[1], '.');
    if (strncmp(argv[1], "images/", 7) != 0 ||
        ext == NULL || strcmp(ext, ".png") != 0) { goto error; }

    // argv[2]: configs/*.txt or dmaps/*.dmap
    ext = strrchr(argv[2], '.');
    if (ext == NULL) { goto error; }
    int is_config = strncmp(argv[2], "configs/", 8) == 0 && strcmp(ext, ".txt") == 0;
    int is_dmap = strncmp(argv[2], "dmaps/", 6) == 0 && strcmp(ext, ".dmap") == 0;
    if (!is_config && !is_dmap) { goto error; }

    return 0;

    error:
        printf("Usage: ./fractal-stack <images/name.png> {<configs/config1.txt> | <dmaps/name.dmap>}\n");
        printf("Give config file to re-render fractal or dmap to load a previous render.\n");
        return 1;
}

int main(int argc, char** argv) {
    if (check_input(argc, argv) != 0) {
        exit(1);
    }

    // render fractal
    if (compute_fractal(argv) != 0) {
        exit(1);
    }
    

    exit(0);
}