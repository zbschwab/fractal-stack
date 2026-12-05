#ifndef COLORIZE_H
#define COLORIZE_H

#include <stdint.h>

// cpp so we can call it in compute.cu
#ifdef __cplusplus
extern "C" {
#endif

// every hit add 1 to N, add round(c * 255) to S (c b/t 0-1)
#define DMAP_COLOR_SCALE 255

typedef struct dmap {
    uint32_t width;
    uint32_t height;
    uint32_t* N; // hit counts
    uint32_t* S; // color sums
} dmap_t;

int dmap_write(const char* path, uint32_t width, uint32_t height, const uint32_t* hit_count, const float* color_sum);

//int dmap_read(const char* path, dmap_t* out);

#ifdef __cplusplus
}
#endif

#endif