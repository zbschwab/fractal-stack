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
    rgb_t bkgd;  // image background color
    float weight;  // weights alpha value (opacity)
    char* dmap_path;
} palette_t;

palette_t palettes[MAX_LAYERS] = {0};
int layers = 1;

// credit: https://ryanclark.me/rgb-to-hex-via-binary-shifting/
void hex_to_rgb(const uint32_t hex, rgb_t* out) {
    out->r = (hex >> 16) & 0xFF;
    out->g = (hex >> 8) & 0xFF;
    out->b = hex & 0xFF;
}

int read_color_config(const char* filename) {
    FILE* fp = fopen(filename, "r");
    if (fp == NULL) {
        fprintf(stderr, "Failed to open color config file %s.\n", filename);
        perror(filename);
        return 1;
    }

    // jump to user input in config file and read in params
    char line[128];
    char hex_str[7];  // 6-char hex + '\0'

    // read global background color (TEMP)
    rgb_t bkgd = {0, 0, 0};
    while (fgets(line, sizeof(line), fp)) {
        if (sscanf(line, "background: #%6[0-9a-fA-F]", hex_str) == 1 &&
            strlen(hex_str) == 6) {
            hex_to_rgb(strtoul(hex_str, NULL, 16), &bkgd);
            break;
        }
    }

    // read in the weight & color gradient bounds c1 and c2 for each .dmap layer
    // advance to header row, then skip separator line
    while (fgets(line, sizeof(line), fp) && (line[0] != '|')) {}
    fgets(line, sizeof(line), fp);

    // read in table of params (.dmap, weight, c1, c2)
    int n = 0;
    char *tok = strtok(line, "|");
    while (n < layers && fgets(line, sizeof(line), fp)) {
        if (line[0] != '|' || !tok) break;  // table ended

        char dmap_name[64], c1_str[7], c2_str[7];
        float weight;
        int matched = sscanf(line,
            "| %63[^| \t\r\n] | %f | #%6[0-9a-fA-F] | #%6[0-9a-fA-F]",
            dmap_name, &weight, c1_str, c2_str);
        
        // skip over rows with blank or invalid cells
        if (matched != 4 || c1_str[7] != '\0' || c2_str[7] != '\0') continue;

        // fill palette struct with colorization params
        hex_to_rgb(strtoul(c1_str, NULL, 16), &palettes[n].c1);
        hex_to_rgb(strtoul(c2_str, NULL, 16), &palettes[n].c2);
        palettes[n].bkgd = bkgd;
        palettes[n].weight = weight;
        palettes[n].dmap_path = strcat("dmaps/", dmap_name);

        n++;
    }

    if (n < 0) { layers = n; }  // update layer count to how many were actually read in

    fclose(fp);
    return 0;
}

/* for each pixel (if N = 0, write the background color)
    * color index: c_bar = S / (255 * N)
    * color: blend the two gradient colors, C = (1 - c_bar) * C_0 + c_bar * C_1
    * brightness: alpha = log(1 + N) / log(1 + N_max)
    * output: alpha * C + (1 - alpha) * C_bg
    */
// credit: https://speice.io/2024/11/playing-with-fire-log-density/
int colorize_layer(palette_t palette, rgb_t* rgb_buf) {
    // read in .dmap associated with this colorization palette
    dmap_t dmap;
    read_dmap(palette.dmap_path, &dmap);

    // find N_max (one pass over hit_count)
    size_t pixels = dmap.width;
    pixels = pixels * dmap.height;
    uint32_t N_max = 0;

    for (size_t i = 0; i < pixels; i++) {
        if (dmap.hit_count[i] > N_max) N_max = dmap.hit_count[i];
    }

    uint32_t N = 0;
    uint32_t S = 0;

    // init background color struct
    uint8_t* pixel;
    for (size_t i = 0; i < pixels; i++) {
        N = dmap.hit_count[i];
        S = dmap.color_sum[i];
        // 3 bytes/px -> rgb[0]: red, rgb[1]: green, rgb[2]: blue, ...
        pixel = &rgb_buf[i*3];  // note to abby: idk what you meant to do here type-wise

        // if N = 0, write the background color
        if (N == 0) {
            pixel[0] = palette.bkgd.r;
            pixel[1] = palette.bkgd.g;
            pixel[2] = palette.bkgd.b;
            continue;
        }
        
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
        float alpha = palette.weight * (hist_log / hist_log_max);  // weighted alpha

        pixel[0] = (uint8_t)(alpha * c_r + (1 - alpha) * palette.bkgd.r);
        pixel[1] = (uint8_t)(alpha * c_g + (1 - alpha) * palette.bkgd.g);
        pixel[2] = (uint8_t)(alpha * c_b + (1 - alpha) * palette.bkgd.b);
    }

    return 0;
}

void superpose_layers(rgb_t* rgb_acc, rgb_t* rgb_layer, size_t sz) {
    for (size_t i = 0; i < sz; i++) {
        rgb_acc[i].r += rgb_layer[i].r;
        rgb_acc[i].g += rgb_layer[i].g;
        rgb_acc[i].b += rgb_layer[i].b;
    }
}

/**
 * combine layers:
 * - read in color-config
 * - find N_max of each dmap
 * - allocate layer and accumulated rgb buffers (2)
 * - fill layer buffer, add w_k * rgb_k to acc buffer
 * - 
 */

int colorize_fractal(const char* color_cfg, const char* img_path, const int n_layers) {

    if (n_layers < 1 || n_layers > MAX_LAYERS) {
        printf("# of layers given is over the max limit of %d.\n", MAX_LAYERS);
        return 1;
    }
    layers = n_layers;  // set global layer count

    if (read_color_config(color_cfg) != 0) {
        fprintf(stderr, "Failed to parse color config file %s in colorize.c.\n", color_cfg);
        perror(NULL);
        return 1;
    }

    // we're just going to assume that all dmaps have the same dimensions. i mean, it's not like we gave you a way to change them
    dmap_t dmap;
    read_dmap(palettes[0].dmap_path, &dmap);
    uint32_t width = dmap.width;
    uint32_t height = dmap.height;

    // make rgb buffer to add to cumulative buffer
    size_t buf_sz = 3 * width * height * sizeof(uint8_t);
    uint8_t *rgb_buf = (uint8_t*)malloc(buf_sz);
    uint8_t *rgb_acc = (uint8_t*)malloc(buf_sz);

    for (int i = 0; i < layers; i++) {
        // colorize each layer and cumulatively add to rgb buffer
        if (colorize_layer(palettes[i], rgb_buf) != 0) {
            fprintf(stderr, "Failed to colorize layer %s in colorize.c.\n", palettes[i].dmap_path);
            perror(NULL);
            return 1;
        }
        superpose_layers(rgb_acc, rgb_buf, buf_sz);
    }

    // write cumulative rgb buffer to images/*.png
    if (write_png(img_path, &dmap, rgb_acc, dmap.width, dmap.height) != 0) {
        fprintf(stderr, "Failed to write png %s in colorize.c.\n", img_path);
        perror(NULL);
        return 1;
    }

    free(rgb_buf);
    free(rgb_acc);
    free(dmap.hit_count);
    free(dmap.color_sum);

    return 0;
}
