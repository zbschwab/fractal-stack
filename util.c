#include <png.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

#define DMAP_VERSION 1

// saves one layer (the hit_count and color_sum grids) to a .dmap file
int write_dmap(const char* path, uint32_t width, uint32_t height, const uint32_t* hit_count, const uint32_t* color_sum) {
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

    uint32_t f_header[3];
    f_header[0] = DMAP_VERSION;
    f_header[1] = width;
    f_header[2] = height;

    // file signature, f_header, hit_count, color_sum
    // ABBY TODO: condense to single line ifs
    int failed = 0;
    if (fwrite("DMAP", 1, 4, f) != 4) {
        failed = 1;
    }
    if (fwrite(f_header, sizeof(uint32_t), 3, f) != 3) {
        failed = 1;
    }
    if (fwrite(hit_count, sizeof(uint32_t), pixels, f) != pixels) {
        failed = 1;
    }
    if (fwrite(color_sum, sizeof(uint32_t), pixels, f) != pixels) {
        failed = 1;
    }
    if (fclose(f) != 0) {
        failed = 1;
    }
    if (failed == 1) {
        fprintf(stderr, "%s: failed to write\n", path);
        return -1;
    }
    printf("Fractal rendered: density map written to %s\n", path);

    return 0;
}

int read_dmap(const char* path, dmap_t* dmap) {    
    // open the file
    FILE* f = fopen(path, "rb");
    if (f == NULL) {
        perror(path);
        return -1;
    }
    // init dmap struct fields to be read in
    dmap->width = 0;
    dmap->height = 0;
    dmap->hit_count = NULL;
    dmap->color_sum = NULL;
    
    // skip over the file signature
    char f_signature[4];
    fread(f_signature, 1, 4, f);

    // read header to get version, width, height
    uint32_t f_header[3];
    fread(f_header, sizeof(uint32_t), 3, f);

    // create/init # of px for grids
    size_t pixels = f_header[1];
    pixels = f_header[2] * pixels;

    // malloc hit_count and color_sum
    dmap->hit_count = (uint32_t*)malloc(pixels * sizeof(uint32_t));
    dmap->color_sum = (uint32_t*)malloc(pixels * sizeof(uint32_t));

    // read in hit_count and color_sum
    fread(dmap->hit_count, sizeof(uint32_t), pixels, f);
    fread(dmap->color_sum, sizeof(uint32_t), pixels, f);
    // set the dimensions
    dmap->width = f_header[1];
    dmap->height = f_header[2];

    fclose(f);

    return 0;
}

// credit: fuchsia.googlesource.com/third_party/libpng/+/main/example.c
int write_png(const char* path, dmap_t* dmap, uint8_t* rgb_buf, uint32_t width, uint32_t height) {
    // create and initialize png struct
    png_image img;
    memset(&img, 0, sizeof(img));
    img.version = PNG_IMAGE_VERSION;
    img.width = dmap->width;
    img.height = dmap->height;
    img.format = PNG_FORMAT_RGB;

    // write png file
    if (!png_image_write_to_file(&img, path, 0, rgb_buf, 0, NULL)) {
        fprintf(stderr, "Failed to write png file %s in util.c.\n", path, img.message);
        perror(NULL);
        return 1;
    }

    return 0;
}
