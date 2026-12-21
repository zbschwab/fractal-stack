#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "colorize.h"
#include "util.h"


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
    char  dmap_path[MAX_PATH_LEN];
} palette_t;

palette_t palettes[MAX_LAYERS] = {0};

// credit: https://ryanclark.me/rgb-to-hex-via-binary-shifting/
void hex_to_rgb(const uint32_t hex, rgb_t* out) {
    out->r = (hex >> 16) & 0xFF;
    out->g = (hex >> 8) & 0xFF;
    out->b = hex & 0xFF;
}

// just to make the blending calcs in colorize_layer prettier/readable :P
rgb_t blend(rgb_t color1, rgb_t color2, float wt) {
    rgb_t result;
    result.r = ((1 - wt) * color1.r) + (wt * color2.r);
    result.g = ((1 - wt) * color1.g) + (wt * color2.g);
    result.b = ((1 - wt) * color1.b) + (wt * color2.b);
    return result;
}

int read_color_config(const char* filename, int n_layers) {
    FILE* fp = fopen(filename, "r");
    if (fp == NULL) {
        fprintf(stderr, "Failed to open color config file %s.\n", filename);
        perror(filename);
        return -1;
    }

    // jump to user input in config file and read in params
    char line[128];
    char hex_str[7];  // 6-char hex + '\0'

    // read in background color this image's layers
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
    while (n < n_layers && fgets(line, sizeof(line), fp)) {
        if (line[0] != '|') break;  // table ended

        char dmap_name[64], c1_str[7], c2_str[7];
        float weight;
        int matched = sscanf(line,
            "| %63[^| \t\r\n] | %f | #%6[0-9a-fA-F] | #%6[0-9a-fA-F]",
            dmap_name, &weight, c1_str, c2_str);
        
        // skip over rows with blank or invalid cells, check that weight is [0,1)
        if (matched != 4 || strlen(c1_str) != 6 || strlen(c2_str) != 6 ||
            !(weight >= 0 && weight <= 1)) continue;

        // fill palette struct with colorization params
        hex_to_rgb(strtoul(c1_str, NULL, 16), &palettes[n].c1);
        hex_to_rgb(strtoul(c2_str, NULL, 16), &palettes[n].c2);
        palettes[n].bkgd = bkgd;
        palettes[n].weight = weight;
        snprintf(palettes[n].dmap_path, MAX_PATH_LEN, "dmaps/%s", dmap_name);

        n++;
    }

    fclose(fp);
    return n;
}

/**
 * colorizes one fractal layer from its density map (.dmap).
 * per pixel: avg. color S/N gives a position on the c1-c2 color gradient,
 *            N sets opacity (log-scaled so lightly-hit details stay visible)
 * \param palette  color gradient endpoints c1/c2, background color, layer weight,
 *                 path to .dmap
 * \param rgb_buf  output buffer, one rgb_t per pixel
 * 
 * credit: https://speice.io/2024/11/playing-with-fire-log-density/
 */
int colorize_layer(palette_t palette, rgb_t* rgb_buf) {
    // read in .dmap associated with this colorization palette
    dmap_t dmap;
    read_dmap(palette.dmap_path, &dmap);

    // find N_max (one pass over hit_count)
    size_t pixels = dmap.width;
    pixels = pixels * dmap.height;
    uint32_t N_max = 0;

    for (size_t i = 0; i < pixels; i++) {
        if (dmap.N[i] > N_max) N_max = dmap.N[i];
    }

    uint32_t N = 0;  // hit count array
    uint32_t S = 0;  // color sum array

    // init background color struct
    rgb_t* pixel;
    rgb_t black = {0, 0, 0};
    for (size_t i = 0; i < pixels; i++) {
        N = dmap.N[i];
        S = dmap.S[i];
        
        pixel = &rgb_buf[i];

        // if N = 0, write the background color
        if (N == 0) {
            *pixel = blend(black, palette.bkgd, palette.weight);
            continue;
        }
        
        // color index
        float c_bar = (float)S / (255 * N);
        // color: blend the two gradient colors 
        // C = (1 - c_bar) * C_0 + c_bar * C_1 -> (calculated in blend())
        rgb_t C = blend(palette.c1, palette.c2, c_bar);

        // brightness: alpha = log(1 + N) / log(1 + N_max)
        float hist_log_max = log(1.0 + N_max);
        float hist_log = log(1.0 + N);
        float alpha = (hist_log / hist_log_max);
        *pixel = blend(black, blend(palette.bkgd, C, alpha), palette.weight);
    }

    free(dmap.N);
    free(dmap.S);
    return 0;
}

/**
 * superpose layer onto the existing composition by adding to the cumulative rgb buffer.
 * 
 * \param rgb_acc    cumulative rgb_t buffer
 * \param rgb_layer  rgb_t buffer for layer to be added
 */
void superpose_layers(rgb_t* rgb_acc, rgb_t* rgb_layer, size_t sz) {
    for (size_t i = 0; i < sz; i++) {
        int r = rgb_acc[i].r + rgb_layer[i].r;
        int g = rgb_acc[i].g + rgb_layer[i].g;
        int b = rgb_acc[i].b + rgb_layer[i].b;

        // clamp upper end at 255, so a pixel at max brightness doesn't overflow
        rgb_acc[i].r = r > 255 ? 255 : r;
        rgb_acc[i].g = g > 255 ? 255 : g;
        rgb_acc[i].b = b > 255 ? 255 : b;
    }
}

/**
 * entry point for colorizing fractals.
 * combine fractal layers: read in color-config --> norm layer weights so img uses full alpha range
 *                          --> add layer's color buffer to cumulative buffer
 */
int colorize_fractal(const char* color_cfg, const char* img_path, const int n_layers) {

    if (n_layers < 1 || n_layers > MAX_LAYERS) {
        printf("# of layers given is over the max limit of %d.\n", MAX_LAYERS);
        return 1;
    }

    int layers_found = read_color_config(color_cfg, n_layers);

    if (layers_found != n_layers) {
        fprintf(stderr, "%s: expected %d valid layers, got %d.\n", color_cfg, n_layers, layers_found);
        return 1;
    }

    // normalize layer weights by max weight so image uses full opacity range
    float max_weight = 0;
    for (int i = 0; i < n_layers; i++) {
        if (palettes[i].weight > max_weight) { max_weight = palettes[i].weight; }
    }
    if (max_weight <= 0) {
        printf("layer weights in this color-config sum to 0.\n");
        return 1;
    }
    for (int i = 0; i < n_layers; i++) {
        palettes[i].weight /= max_weight;
    }

    // we're just going to assume that all dmaps have the same dimensions. i mean, it's not like we gave you a way to change them
    dmap_t dmap;
    if (read_dmap(palettes[0].dmap_path, &dmap) != 0) { return 1; }
    uint32_t width = dmap.width;
    uint32_t height = dmap.height;

    // make rgb buffer to add to cumulative buffer
    size_t pixel_count = (size_t)dmap.width * dmap.height;
    rgb_t *rgb_buf = (rgb_t*)malloc(pixel_count * sizeof(rgb_t));
    rgb_t *rgb_acc = (rgb_t*)calloc(pixel_count, sizeof(rgb_t));

    for (int i = 0; i < n_layers; i++) {
        // colorize each layer and cumulatively add to rgb buffer
        if (colorize_layer(palettes[i], rgb_buf) != 0) {
            fprintf(stderr, "Failed to colorize layer %s in colorize.c.\n", palettes[i].dmap_path);
            perror(NULL);
            return 1;
        }
        superpose_layers(rgb_acc, rgb_buf, pixel_count);
    }

    // write cumulative rgb buffer to images/*.png
    if (write_png(img_path, &dmap, (uint8_t*)rgb_acc, dmap.width, dmap.height) != 0) {
        fprintf(stderr, "Failed to write png %s in colorize.c.\n", img_path);
        perror(NULL);
        return 1;
    }

    free(rgb_buf);
    free(rgb_acc);
    free(dmap.N);
    free(dmap.S);

    return 0;
}
