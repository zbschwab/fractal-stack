#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>

#include "compute.h"
#include "colorize.h"

#define MAX_PATH_LEN 128
#define MAX_LAYERS 5
#define DMAP_SUFFIX_LEN 8  // "-N.dmap" + '\0'

enum { INPUT_ERR, INPUT_READ, INPUT_WRITE };

typedef struct args {
    char img[MAX_PATH_LEN];
    char dmap_stem[MAX_PATH_LEN];
    int n_layers;
    char color_cfg[MAX_PATH_LEN];
    char render_cfg[MAX_PATH_LEN];
} args_t;

int compute_fractal(const args_t* args);

int colorize_fractal(const args_t* args);

// check input for safety and expand path names
int check_input(int argc, char** argv, args_t* out) {
    if (argc != 4 && argc != 7) { goto error; }  // length of either full read or write call
    char* ext;
    int n;

    // check filename extensions and pre-pend file foldernames
    // argv[1] --> images/*.png
    ext = strrchr(argv[1], '.');
    if ((ext == NULL || strcmp(ext, ".png") != 0) 
        || strchr(argv[1], '/') != NULL) { goto error; }
    n = snprintf(out->img, MAX_PATH_LEN, "images/%s", argv[1]);
    if (n < 1 || n >= MAX_PATH_LEN) { goto error; }

    // argv[2] --> color-configs/*.txt
    ext = strrchr(argv[2], '.');
    if ((ext == NULL || strcmp(ext, ".txt") != 0) 
        || strchr(argv[2], '/') != NULL) { goto error; }
    n = snprintf(out->color_cfg, MAX_PATH_LEN, "color-configs/%s", argv[2]);
    if (n < 1 || n >= MAX_PATH_LEN) { goto error; }

    // argv[3] --> {-r | -w}
    int is_read = (argc == 4) && (strcmp(argv[3], "-r") == 0);
    int is_write = (argc == 7) && (strcmp(argv[3], "-w") == 0);
    if (!is_read && !is_write) { goto error; }

    if (is_read) { return INPUT_READ; }

    // arguments required for -w
    // check layer count, argv[5] --> N
    int layers = strtol(argv[5]);
    if (layers < 1 || layers > MAX_LAYERS) { goto error; }
    out->n_layers = layers;

    // argv[4] --> dmaps/dmap-stem
    if (strrchr(argv[4], '.') != NULL || strchr(argv[4], '/') != NULL) { goto error; }
    if (n < 1 || n >= MAX_PATH_LEN - DMAP_SUFFIX_LEN) { goto error; }

    // argv[6] --> render-configs/*.txt
    ext = strrchr(argv[6], '.');
    if ((ext == NULL || strcmp(ext, ".txt") != 0) 
        || strchr(argv[6], '/') != NULL) { goto error; }
    n = snprintf(out->render_cfg, MAX_PATH_LEN, "render-configs/%s", argv[6]);
    if (n < 1 || n >= MAX_PATH_LEN) { goto error; }

    return INPUT_WRITE;


    error:
        printf("\nUsage:\n"
               "   ./fractal-stack <out.png> <color-config.txt> -r\n"
               "   ./fractal-stack <out.png> <color-config.txt> -w <dmap-stem> <N> <render-config.txt>\n\n"
               "   -r    load previously rendered dmaps and colorize\n"
               "   -w    render <N> layers (1-%d) to <dmap-stem>-1.dmap..<dmap-stem>-<N>.dmap, then colorize\n"
               "         (note: these dmap filenames should match those in <color-config.txt>)\n\n", MAX_LAYERS);
        return INPUT_ERR;
}

int main(int argc, char** argv) {
    args_t args = {0};
    int render_mode = check_input(argc, argv, &args);
    if (render_mode == INPUT_ERR) { exit(1); }

    // render fractal
    if (render_mode == INPUT_WRITE) {
        if (compute_fractal(&args) != 0) { exit(1); }
    }

    // colorize fractal: read in just-rendered or previously rendered fractal and colorize
    if (colorize_fractal(&args) != 0) { exit(1); }

    exit(0);
}