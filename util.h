#ifndef UTIL_H
#define UTIL_H

#include <stdint.h>

// cpp so we can call it in compute.cu
#ifdef __cplusplus
extern "C" {
#endif

// every hit add 1 to N, add round(c * 255) to S (c b/t 0-1)
#define DMAP_COLOR_SCALE 255

#define MAX_PATH_LEN 128  // max .dmap path length
#define MAX_LAYERS 5  // max # of fractal layers that can be stacked

typedef struct args {
    char img[MAX_PATH_LEN];
    char dmap_stem[MAX_PATH_LEN];
    int n_layers;
    char color_cfg[MAX_PATH_LEN];
    char render_cfg[MAX_LAYERS][MAX_PATH_LEN]; //one per layer
} args_t;

typedef struct dmap {
    uint32_t width;
    uint32_t height;
    uint32_t* N;  // hit count histogram
    uint32_t* S;  // color_sum histogram
} dmap_t;

int write_dmap(const char* path, uint32_t width, uint32_t height, const uint32_t* N, const uint32_t* S);

int read_dmap(const char* path, dmap_t* dmap);

int write_png(const char* path, dmap_t* dmap, uint8_t* rgb_buf, uint32_t width, uint32_t height);

#ifdef __cplusplus
}
#endif

#endif