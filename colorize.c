#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "colorize.h"
#include "util.h"

/**
 * 
 * Read in the .dmap √
Find $N_{max}$ (one pass over hit_count)
 * Allocate an RGB buffer ($w \times h \times 3$ bytes) √
For each pixel (if $N = 0$, write the background color):
color index: $\bar{c} = S / (255N)$
color: blend your two gradient colors, $C = (1-\bar{c})\,C_0 + \bar{c}\,C_1$
brightness: $\alpha = \log(1+N) / \log(1+N_{max})$
output: $\alpha C + (1-\alpha)\,C_{bg}$
 * Write the buffer to PNG √
 * Free everything √

N --> N_max --> alpha ---+
                         +--> RGB buffer --> PNG
S, N --> c_bar --> C ----+
 */

typedef struct rgb {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} rgb_t;

typedef struct palette {
    rgb_t c1;
    rgb_t c2;
} palette_t;

palette_t palette = {0};

// credit: https://ryanclark.me/rgb-to-hex-via-binary-shifting/
void hex_to_rgb(const uint32_t hex, rgb_t* out) {
    out->r = (hex >> 16) & 0xFF;
    out->g = (hex >> 8) & 0xFF;
    out->b = hex & 0xFF;
}

int read_color_config(char* filename) {
    FILE* fp = fopen(filename, "r");
    if (fp == NULL) {
        fprintf(stderr, "Failed to open color config file %s.\n", filename);
        perror(filename);
        return 1;
    }

    // jump to user input in config file and read in params
    // read color gradient bounds c1 and c2
    char line[128];
    char hex_str[7];  // 6-char hex + '\0'
    int c1_valid = 0, c2_valid = 0;

    while (fgets(line, sizeof(line), fp)) {
        if ((sscanf(line, "c1: #%6[0-9a-fA-F]", hex_str) == 1) && strlen(hex_str) == 6) {
            hex_to_rgb(strtoul(hex_str, NULL, 16), &palette.c1);
            c1_valid = 1;
        }
        if ((sscanf(line, "c2: #%6[0-9a-fA-F]", hex_str) == 1) && strlen(hex_str) == 6) {
            hex_to_rgb(strtoul(hex_str, NULL, 16), &palette.c2);
            c2_valid = 1;
        }
    }
    fclose(fp);

    if (!c1_valid || !c2_valid) { return 1; }
    return 0;
}

int colorize_fractal(char** argv) {
    dmap_t dmap;
    if (read_dmap(argv[3], &dmap) != 0) {
        fprintf(stderr, "Failed to parse dmap file %s in colorize.c.\n", argv[2]);
        perror(NULL);
        return 1;
    }

    if (read_color_config(argv[4]) != 0) {
        fprintf(stderr, "Failed to parse color config file %s in colorize.c.\n", argv[4]);
        perror(NULL);
        return 1;
    }

    // find N_max (one pass over hit_count)
    size_t pixels = dmap.width;
    pixels = pixels * dmap.height;
    uint32_t N_max = 0;

    for (size_t i = 0; i < pixels; i++) {
        if (dmap.hit_count[i] > N_max) N_max = dmap.hit_count[i];
        
    }

    uint32_t N = 0;
    uint32_t S = 0;
    
    // make rgb buffer to write to png
    uint8_t *rgb_buf = (uint8_t*)malloc(3 * dmap.width * dmap.height * sizeof(uint8_t));
    
    /* for each pixel (if N = 0, write the background color)
     * color index: c_bar = S / (255 * N)
     * color: blend the two gradient colors, C = (1 - c_bar) * C_0 + c_bar * C_1
     * brightness: alpha = log(1 + N) / log(1 + N_max)
     * output: alpha * C + (1 - alpha) * C_bg
     */
    // credit: https://speice.io/2024/11/playing-with-fire-log-density/

    // init background color struct
    rgb_t c_bg = {0, 0, 0};
    uint8_t* pixel;
    for (size_t i = 0; i < pixels; i++) {
        N = dmap.hit_count[i];
        S = dmap.color_sum[i];
        // 3 bytes/px -> rgb[0]: red, rgb[1]: green, rgb[2]: blue, ...
        pixel = &rgb_buf[i*3];

        // if N = 0, write the background color
        if (N == 0) {
            pixel[0] = c_bg.r; //bg red
            pixel[1] = c_bg.g; //bg green
            pixel[2] = c_bg.b; //bg blue
            continue;
        };
        
        // color index
        float c_bar = (float)S / (255 * N);
        // color: blend the two gradient colors 
        // C = (1 - c_bar) * C_0 + c_bar * C_1
        float c_r = (1 - c_bar) * palette.c1.r + c_bar * palette.c2.r;
        float c_g = (1 - c_bar) * palette.c1.g + c_bar * palette.c2.g;
        float c_b = (1 - c_bar) * palette.c1.b + c_bar * palette.c2.b;
        // brightness: alpha = log(1 + N) / log(1 + N_max)
        
        float hist_log_max = log(1.0 + N_max);
        float hist_log = log(1.0 + N);
        float alpha = hist_log / hist_log_max;

        pixel[0] = (uint8_t)(alpha * c_r + (1 - alpha) * c_bg.r);
        pixel[1] = (uint8_t)(alpha * c_g + (1 - alpha) * c_bg.g);
        pixel[2] = (uint8_t)(alpha * c_b + (1 - alpha) * c_bg.b);
    }

    // write image to images/*.png
    if (write_png(argv[1], &dmap, rgb_buf, dmap.width, dmap.height) != 0) {
        fprintf(stderr, "Failed to parse dmap file %s in colorize.c.\n", argv[2]);
        perror(NULL);
        return 1;
    }

    free(rgb_buf);
    free(dmap.hit_count);
    free(dmap.color_sum);

    return 0;
}
