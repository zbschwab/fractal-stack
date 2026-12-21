#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "compute.h"
#include "colorize.h"
#include "util.h"
#include "menu.h"

#define DMAP_SUFFIX_LEN 8  // "-N.dmap" + '\0'

enum { INPUT_ERR, INPUT_READ, INPUT_WRITE };

/**
 * Check CLI input for safety and expand file pathnames to include the folders they're automatically sorted into.
 */
int check_input(int argc, char** argv, args_t* out) {
    if (argc < 5) { goto error; }  // check for min # of args needed for read or write program function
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
    int is_read = (argc == 5) && (strcmp(argv[3], "-r") == 0);
    int is_write = (argc >= 7) && (strcmp(argv[3], "-w") == 0); // min args for -w is 7
    if (!is_read && !is_write) { goto error; }

    // check layer count, for -r argv[4] --> N, -w argv[5] --> N
    char* n_str = is_read ? argv[4] : argv[5];
    char* end;
    long n_layers = strtol(n_str, &end, 10);
    if (*end != '\0' || n_layers < 1 || n_layers > MAX_LAYERS) { goto error; }
    out->n_layers = (int)n_layers;

    if (is_read) { return INPUT_READ; }

    // arguments required for -w
    // argv[4] --> dmaps/dmap-stem
    size_t stem_len = strlen(argv[4]);
    if (stem_len < 1 || stem_len >= MAX_PATH_LEN - DMAP_SUFFIX_LEN) { goto error; }
    if (strrchr(argv[4], '.') != NULL || strchr(argv[4], '/') != NULL) { goto error; }
    snprintf(out->dmap_stem, MAX_PATH_LEN, "%s", argv[4]);
    // if (n < 1 || n >= MAX_PATH_LEN - DMAP_SUFFIX_LEN) { goto error; }

    // argv[6] and up --> render-configs/*.txt (now one per layer)
    if (argc != 6 + n_layers) { goto error; } 
    for (int i = 0; i < n_layers; i++) { // same code, now in loop for each indiv. layer
        ext = strrchr(argv[6 + i], '.');
        if ((ext == NULL || strcmp(ext, ".txt") != 0) 
            || strchr(argv[6 + i], '/') != NULL) { goto error; }
        n = snprintf(out->render_cfg[i], MAX_PATH_LEN, "render-configs/%s", argv[6 + i]);
        if (n < 1 || n >= MAX_PATH_LEN) { goto error; }
    }

    return INPUT_WRITE;

    error:
        printf("\nUsage:\n"
               "   ./fractal-stack config [<config.txt>]\n"
               "   ./fractal-stack eq-defs\n"
               "   ./fractal-stack <out.png> <color-config.txt> -r <N>\n"
               "   ./fractal-stack <out.png> <color-config.txt> -w <dmap-stem> <N> <render-config-1.txt> ... <render-config-N.txt>\n\n"
               "   config   open the menu to make new color and render configs, then get the -w command to render them\n"
               "   eq-defs  see equation definitions\n"
               "   -r       load <N> previously rendered dmaps and colorize\n"
               "   -w       render <N> layers (1-%d) to <dmap-stem>-1.dmap..<dmap-stem>-<N>.dmap, then colorize\n"
               "            (note: these dmap filenames should match those in <color-config.txt>)\n\n", MAX_LAYERS);
        return INPUT_ERR;
}

int main(int argc, char** argv) {
    // run "./fractal-stack config" to open the config menu, or "./fractal-stack config <cfg.txt>" to edit one
    if (argc == 2 && strcmp(argv[1], "config") == 0) { exit(setup_configs(NULL)); }
    if (argc == 3 && strcmp(argv[1], "config") == 0) { exit(setup_configs(argv[2])); }
    
    if (argc == 2 && strcmp(argv[1], "eq-defs") == 0) {
        printf("\nEquation Definitions:\n"
               "affine:  x' = x1*x + x2*y + x3\n"
               "         y' = y1*x + y2*y + y3\n"
               "variations:\n"
               "    linear      (x', y') = (x, y)\n"
               "    sinusoidal  (x', y') = (sin x, sin y)\n"
               "    spherical   (x', y') = (x, y) / r^2\n"
               "    swirl       (x', y') = (x sin r^2 - y cos r^2, x cos r^2 + y sin r^2)\n"
               " (note: r^2 = x^2 + y^2)\n\n");
        exit(0);
    }

    args_t args = {0};
    int render_mode = check_input(argc, argv, &args);
    if (render_mode == INPUT_ERR) { exit(1); }

    // render N fractal layers
    if (render_mode == INPUT_WRITE) {
        for (int i = 0; i < args.n_layers; i++) {
            // check .dmap filepath before calling compute_fractal()
            char dmap[MAX_PATH_LEN];
            int len = snprintf(dmap, sizeof(dmap), "dmaps/%s-%d.dmap", args.dmap_stem, i+1);
            if (len < 0 || len >= (int)sizeof(dmap)) {
                printf("dmap path too long\n");
                exit(1);
            }
            if (compute_fractal(args.render_cfg[i], dmap) != 0) { exit(1); }
        }
    }

    // colorize fractal: read in just-rendered or previously rendered fractal and colorize
    if (colorize_fractal(args.color_cfg, args.img, args.n_layers) != 0) { exit(1); }

    exit(0);
}