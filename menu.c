#include <stdbool.h>

#define TB_IMPL
#define TB_OPT_ATTR_W 32  // enables truecolor

#include "termbox2.h"
#include "menu.h"
#include "util.h"

// credit: https://github.com/termbox/termbox2 (mit license)
//         https://github.com/git-bruh/termbox-widgets/README.md (mit license)
//         https://github.com/sanko/termbox2.c/blob/master/demos/player.c

#define TAB_WIDTH 12
#define N_TABS 3

// which characters each kind of field takes
#define NAME_CHARS "abcdefghijklmnopqrstuvwxyz0123456789-_"
#define NUMBER_CHARS "0123456789.-"
#define HEX_CHARS "0123456789abcdefABCDEF"

// layout
#define CONTENT_START_Y     3                // row # page content starts on

// general tab
#define GEN_NAME_Y    CONTENT_START_Y
#define GEN_LAYERS_Y  (CONTENT_START_Y + 1)
#define GEN_PREVIEW_Y (CONTENT_START_Y + 3)  // command preview label row

// colors tab
#define COL_BG_Y      (CONTENT_START_Y + 1)  // bkgd color row
#define COL_HEAD_Y    (CONTENT_START_Y + 3)  // table header row
#define COL_WEIGHT_X  8                      // weight col #
#define COL_C1_X      17                     // c1 col #
#define COL_C2_X      32                     // c2 col #


// render tab
#define REN_LAYERS_Y  CONTENT_START_Y        // row of nested layer tabs
#define REN_HEAD_Y    (CONTENT_START_Y + 1)  // table header row 
#define REN_N_ROWS    5                      // # of transform rows in table
#define REN_ROW0_Y    (REN_HEAD_Y + 1)       // first table row
#define REN_HINT_Y    (REN_ROW0_Y + REN_N_ROWS)
#define REN_COL_X0    5                      // first table col
#define REN_COL_W     8                      // table col width
#define LAYER_TAB_W   8                      // width (in cols) of each "layer N" nested label

char* tab_labels[N_TABS] = { "general", "colors", "render" };

// one tab per config + general for building the ./f-s command
enum tabs { TAB_GENERAL, TAB_COLORS, TAB_RENDER };
enum general_fields { NAME, LAYERS };
enum color_fields { BG, C_WEIGHT, C1, C2 };
enum render_fields { WEIGHT, COLOR, X1, X2, X3, Y1, Y2, Y3, VARIATION };

// for color config
typedef struct layer {
    char weight[8];
    char c1[7];
    char c2[7];
    char dmap[64];  // dmap name from an opened color config (empty = <name>-N.dmap)
} layer_t;

// for render config
typedef struct transform_row {
    char cells[8][8];
    char variation[16];
} transform_row_t;

uint32_t highlight(bool current) {
    if (current) return TB_REVERSE;
    return TB_DEFAULT;
}

// draws block of the hex color
void draw_color_block(int x, int y, uint32_t foreground, char* hex) {
    uint32_t color = strtoul(hex, NULL, 16);
    if (color == 0) color = TB_HI_BLACK;
    tb_printf(x, y, foreground, TB_DEFAULT, "#%s", hex);
    tb_print(x + 8, y, TB_DEFAULT, color, "    ");
}

// general tab view - name + layers to build the command
void draw_general(char* name, int n_layers, int current_field) {
    uint32_t name_color = TB_DEFAULT;
    uint32_t layers_color = TB_DEFAULT;
    if (current_field == NAME) name_color = TB_REVERSE;
    if (current_field == LAYERS) layers_color = TB_REVERSE;

    tb_printf(0, GEN_NAME_Y, name_color, TB_DEFAULT, "name:    %s", name);
    tb_printf(0, GEN_LAYERS_Y, layers_color, TB_DEFAULT, "layers:  %d", n_layers);
    tb_printf(0, GEN_PREVIEW_Y, TB_DEFAULT, TB_DEFAULT, "preview (prints to terminal on save):\n");
    tb_printf(0, GEN_PREVIEW_Y+1, TB_DEFAULT, TB_DEFAULT, 
        "    ./fractal-stack %s.png %s.txt -w %s %d %s-1.txt ...", name, name, name, n_layers, name);
}

// colors tab view - background, weight, c1, c2
void draw_colors(char* background, layer_t* layers, int n_layers, int current_row, int current_field) {
    tb_print(0, COL_BG_Y, TB_DEFAULT, TB_DEFAULT, "background:");
    draw_color_block(COL_C1_X, COL_BG_Y, highlight(current_field == BG), background);

    tb_print(0,            COL_HEAD_Y, TB_BOLD, TB_DEFAULT, "layer");
    tb_print(COL_WEIGHT_X, COL_HEAD_Y, TB_BOLD, TB_DEFAULT, "weight");
    tb_print(COL_C1_X,     COL_HEAD_Y, TB_BOLD, TB_DEFAULT, "c1");
    tb_print(COL_C2_X,     COL_HEAD_Y, TB_BOLD, TB_DEFAULT, "c2");

    for (int i = 0; i < n_layers; i++) {
        int y =  COL_HEAD_Y+1 + i;
        bool on_row = (i == current_row);
        tb_printf(0, y, TB_DEFAULT, TB_DEFAULT, "%d", i + 1);
        tb_printf(COL_WEIGHT_X, y, highlight(on_row && current_field == C_WEIGHT), TB_DEFAULT, "%-5s", layers[i].weight);
        draw_color_block(COL_C1_X, y, highlight(on_row && current_field == C1), layers[i].c1);
        draw_color_block(COL_C2_X, y, highlight(on_row && current_field == C2), layers[i].c2);
    }
}

// render tab view - one row per transform
void draw_render(transform_row_t* rows, int n_rows, int current_row, int current_field, int n_layers, int layer) {
    // adds one nested tab for each layer
    for (int i = 0; i < n_layers; i++) {
        tb_printf(i * LAYER_TAB_W, REN_LAYERS_Y, highlight(i == layer), TB_DEFAULT, "layer %d", i + 1);
    }
    tb_print(0, REN_HINT_Y, TB_DIM, TB_DEFAULT, "press space to change the variation");
    char* headers[9] = { "weight", "color", "x1", "x2", "x3", "y1", "y2", "y3", "variation" };
    for (int i = 0; i < 9; i++) {
        tb_print(REN_COL_X0 + i * REN_COL_W, REN_HEAD_Y, TB_BOLD, TB_DEFAULT, headers[i]);
    }

    for (int i = 0; i < n_rows; i++) {
        int y = REN_ROW0_Y + i;
        bool on_row = (i == current_row);
        tb_printf(0, y, TB_DEFAULT, TB_DEFAULT, "T%d", i + 1);
        for (int j = 0; j < VARIATION; j++) {
            tb_printf(REN_COL_X0 + j * REN_COL_W, y, highlight(on_row && current_field == j), TB_DEFAULT, "%-5s", rows[i].cells[j]);
        }
        tb_print(REN_COL_X0 + VARIATION * REN_COL_W, y, highlight(on_row && current_field == VARIATION), TB_DEFAULT, rows[i].variation);
    }
}

// the row of tabs at the top
void draw_tabs(int tab) {
    for (int i = 0; i < N_TABS; i++) {
        uint32_t fg = TB_DEFAULT;
        if (i == tab) fg = TB_REVERSE; // tb_reverse swaps fg/bg colors
        tb_print(i * TAB_WIDTH, 1, fg, TB_DEFAULT, tab_labels[i]);
    }
}
// credit: https://github.com/git-bruh/termbox-widgets/README.md (mit license)
// figures out which tab or table cell got clicked
void handle_click(int x, int y, int n_layers, int* tab, int* row, int* field, int* layer) {
    if (y == 1 && x < N_TABS * TAB_WIDTH) {
        *tab = x / TAB_WIDTH;
        *row = 0;
        *field = 0;
    } else if (*tab == TAB_GENERAL && (y == GEN_NAME_Y || y == GEN_LAYERS_Y)) {
        *field = y - GEN_NAME_Y;
    } else if (*tab == TAB_COLORS && y == COL_BG_Y) {
        *field = BG;
    } else if (*tab == TAB_COLORS && y > COL_HEAD_Y && y <= COL_HEAD_Y + n_layers) {
        *row = y - COL_HEAD_Y - 1;
        *field = C_WEIGHT;
        if (x >= COL_C1_X) *field = C1;
        if (x >= COL_C2_X) *field = C2;
    } else if (*tab == TAB_RENDER && y == REN_LAYERS_Y && x / LAYER_TAB_W < n_layers) {
        *layer = x / LAYER_TAB_W;
    } else if (*tab == TAB_RENDER && y >= REN_ROW0_Y && y < REN_ROW0_Y + REN_N_ROWS) {
        *row = y - REN_ROW0_Y;
        *field = (x - REN_COL_X0) / REN_COL_W;
        if (*field > VARIATION) *field = VARIATION;
    }
}

// adds the typed character to the end of text, or removes the last one on backspace
void edit_text(char* text, int size, char* allowed, struct tb_event* event) {
    int len = strlen(text);
    if (event->key == TB_KEY_BACKSPACE || event->key == TB_KEY_BACKSPACE2) {
        if (len > 0) text[len - 1] = '\0';
    } else if (event->ch != 0 && strchr(allowed, event->ch) && len < size - 1) {
        text[len] = event->ch;
        text[len + 1] = '\0';
    }
}

// switches to the next variation in the list
void next_variation(char* variation) {
    char* names[4] = { "linear", "sinusoidal", "spherical", "swirl" };
    for (int i = 0; i < 4; i++) {
        if (strcmp(variation, names[i]) == 0) {
            strcpy(variation, names[(i + 1) % 4]);
            return;
        }
    }
}
// writes color-configs/<name>.txt in the format read_color_config expects
void save_color_config(char* name, char* bg, layer_t* layers, int n_layers) {
    char path[128];
    snprintf(path, sizeof(path), "color-configs/%s.txt", name);
    FILE* fp = fopen(path, "w");
    if (fp == NULL) { perror(path); return; }

    fprintf(fp, "FRACTAL COLOR CONFIG\n\n");
    fprintf(fp, "background: #%s\n\n", bg);
    fprintf(fp, "|   layers   | weight |    c1     |    c2     |\n");
    fprintf(fp, "|------------|--------|-----------|-----------|\n");
    for (int i = 0; i < n_layers; i++) {
        char dmap[64];
        if (layers[i].dmap[0]) snprintf(dmap, sizeof(dmap), "%s", layers[i].dmap);
        else snprintf(dmap, sizeof(dmap), "%s-%d.dmap", name, i + 1);
        fprintf(fp, "|  %s |  %s  | #%s | #%s |\n", dmap, layers[i].weight, layers[i].c1, layers[i].c2);
    }

    fclose(fp);
}

// writes render-configs/<name>.txt in the format read_render_config expects
void save_render_config(char* name, transform_row_t* rows, int n_rows) {
    char path[128];
    snprintf(path, sizeof(path), "render-configs/%s.txt", name);
    FILE* fp = fopen(path, "w");
    if (fp == NULL) { perror(path); return; }

    fprintf(fp, "FRACTAL RENDER CONFIG\n\n");
    fprintf(fp, "| transforms | weight | color | x1 | x2 | x3 | y1 | y2 | y3 |\n");
    fprintf(fp, "|------------|--------|-------|----|----|----|----|----|----|\n");
    for (int i = 0; i < n_rows; i++) {
        fprintf(fp, "|     T%d     |", i + 1);
        for (int j = 0; j < 8; j++) {
            fprintf(fp, " %s |", rows[i].cells[j]);
        }
        fprintf(fp, "\n");
    }

    fprintf(fp, "\ntransforms:\n");
    for (int i = 0; i < n_rows; i++) {
        fprintf(fp, "    T%d  affine --> %s\n", i + 1, rows[i].variation);
    }

    fclose(fp);
}

// ./fractal-stack config <cfg.txt>, loads existing file's values into menu
int open_config(char* fname, char* name, char* bg, layer_t* layers, int* n_layers, transform_row_t* rows) {
    // try open config file
    char path[128] = "";
    snprintf(path, sizeof(path), "color-configs/%s", fname); // backwards, i know...
    FILE* fp = fopen(path, "r");
    if (fp == NULL) {
        snprintf(path, sizeof(path), "render-configs/%s", fname);
        fp = fopen(path, "r");
    }

    if (fp == NULL) {
        fprintf(stderr, "Failed to open config file %s.\n", fname);
        perror(fname);
        return -1;
    }

    // read title line to tell which kind of config it is
    char line[128] = "";
    fgets(line, sizeof(line), fp);
    int tab = -1;

    // title is FRACTAL COLOR CONFIG so parse as color cfg
    if (strncmp(line, "FRACTAL COLOR CONFIG", 20) == 0) {
        tab = TAB_COLORS;

        // read bg color
        char hex[7]; // 7 = hex + null term.
        while (fgets(line, sizeof(line), fp)) {
            if (sscanf(line, "background: #%6[0-9a-fA-F]", hex) == 1 &&
                strlen(hex) == 6) {
                strcpy(bg, hex);
                break;
            }
        }

        // advance to header row, then skip separator line
        while (fgets(line, sizeof(line), fp) && (line[0] != '|')) {}
        fgets(line, sizeof(line), fp);

        // read in table of params (.dmap, weight, c1, c2)
        int n = 0;
        while (n < MAX_LAYERS && fgets(line, sizeof(line), fp)) {
            if (line[0] != '|') break;

            char dmap_name[64], weight_str[8], c1_str[7], c2_str[7];
            int matched = sscanf(line,
                "| %63[^| \t\r\n] | %7[0-9.-] | #%6[0-9a-fA-F] | #%6[0-9a-fA-F]",
                dmap_name, weight_str, c1_str, c2_str);
            float weight = strtof(weight_str, NULL);

            // skip over rows with blank or invalid cells, check that weight is [0,1)
            if (matched != 4 || strlen(c1_str) != 6 || strlen(c2_str) != 6 ||
                !(weight >= 0 && weight <= 1)) { continue; }

            // fill layer struct with color params
            strcpy(layers[n].c1, c1_str);
            strcpy(layers[n].c2, c2_str);
            strcpy(layers[n].weight, weight_str);
            snprintf(layers[n].dmap, sizeof(layers[n].dmap), "%s", dmap_name);

            n++;
        }

        // update number of layers
        *n_layers = n;
    }

    // title is FRACTAL RENDER CONFIG so parse as render cfg
    if (strncmp(line, "FRACTAL RENDER CONFIG", 21) == 0) {
        tab = TAB_RENDER;
        int n = 0;

        while (fgets(line, sizeof(line), fp) != NULL) {
            if (line[0] == '|') { break; }
        }
        fgets(line, sizeof(line), fp);

        // read in table of params
        while (fgets(line, sizeof(line), fp)) {
            // tokenize row info
            char *tok = strtok(line, "|");
            if (line[0] != '|' || !tok) { break; }
            if (n >= 5) {
                fprintf(stderr, "too many transforms\n");
                fclose(fp);
                return -1;
            }

            for (int i = 0; i < 8; i++) {
                tok = strtok(NULL, "|");
                // read empty cells as 0
                if (!tok || sscanf(tok, " %7s", rows[n].cells[i]) != 1) { 
                    strcpy(rows[n].cells[i], "0");
                }
            }

            strcpy(rows[n].variation, "linear");
            n++;
        }

        // unused rows
        for (int i = n; i < 5; i++) { strcpy(rows[i].cells[0], "0"); }

        // update # of layers
        *n_layers = 1;

        // read in variation for each transform
        int id;
        char var[16];
        while (fgets(line, sizeof(line), fp)) {
            if ((sscanf(line, " T%d affine --> %15s", &id, var) == 2)
                && id >= 1 && id <= n) { //check that we only have Ts with read params
                    char* v = "linear";
                    if (!strcmp(var, "linear")) { v = "linear"; }
                    else if (!strcmp(var, "sinusoidal")) { v = "sinusoidal"; }
                    else if (!strcmp(var, "spherical")) { v = "spherical"; }
                    else if (!strcmp(var, "swirl")) { v = "swirl"; }

                    strcpy(rows[id-1].variation, v);
            }
        }
    }

    fclose(fp);
    if (tab < 0) {
        fprintf(stderr, "%s isn't a color or render config.\n", path);
        return -1;
    }

    strcpy(name, fname);
    name[strlen(name) - 4] = '\0';
    return tab;
}

// opens the config menu (fname = existing config to edit, or NULL for a new set)
// adapted from https://github.com/sanko/termbox2.c/blob/master/demos/player.c (mit license)
int setup_configs(char* fname) {
    struct tb_event event;
    int current_tab = TAB_GENERAL;
    char name[48] = "untitled";
    int n_layers = 3;
    int current_field = 0;
    int current_row = 0;
    int layer = 0; // which layer the render tab is showing
    bool save = false;  // true = saves the config files on exit
    bool field_saved = false;  // true = prints "change saved" in menu

    // default values from color-config2 and render-config2
    char bg[7] = "000000";
    layer_t layers[5] = {
        { "0.3", "f0a202", "d95d39" },
        { "0.5", "0e1428", "455959" },
        { "0.2", "7b9e89", "ffffff" },
        { "0.3", "34a8eb", "ebc334" },
        { "0.3", "ebc334", "34a8eb" },
    };
    transform_row_t rows[5][5] = { { // now with limit of 5 possible layers
        { { "0.1",  "0.5", "1",   "0",   "0",    "0",   "0.3",  "1"   }, "linear" },
        { { "0.3",  "0.6", "0.3", "0.3", "0.4",  "0",   "0.5",  "0"   }, "sinusoidal" },
        { { "0.45", "0.1", "0.7", "0.3", "0.1",  "0.2", "0",    "0"   }, "sinusoidal" },
        { { "0.15", "0.3", "0.2", "0.2", "0",    "0.1", "0",    "0.3" }, "spherical" },
        { { "0.2",  "0.4", "0.3", "0.2", "0.15", "0.2", "0.25", "0.1" }, "swirl" },
    } };
    
    // copy the default transforms to each layer
    for (int i = 1; i < 5; i++) {
        memcpy(rows[i], rows[0], sizeof(rows[0]));
    }
    // edit existing cfg
    int mode = TAB_GENERAL;
    if (fname != NULL) {
        mode = open_config(fname, name, bg, layers, &n_layers, rows[0]);
        if (mode < 0) { return 1; }
        current_tab = mode;
    }
    tb_init();
    tb_set_output_mode(TB_OUTPUT_TRUECOLOR);
    // mouse clicks
    tb_set_input_mode(TB_INPUT_ESC | TB_INPUT_MOUSE);

    while (true) {
        tb_clear();
        // draw tabs
        draw_tabs(current_tab);
        // draw current tab's contents
        switch (current_tab) {
            case TAB_GENERAL:
                draw_general(name, n_layers, current_field);
                break;
            case TAB_COLORS:
                draw_colors(bg, layers, n_layers, current_row, current_field);
                break;
            case TAB_RENDER:
                draw_render(rows[layer], 5, current_row, current_field, n_layers, layer);
                break;
        }
        
        tb_print(0, 0, TB_BOLD, TB_DEFAULT, "fractal-stack config menu");
        tb_print(0, 2, TB_DIM, TB_DEFAULT, "left/right or click to switch tabs | click fields to edit | enter: save field | ctrl+S: save + quit menu | esc: quit menu");
        if (field_saved) tb_print(0, 12, TB_GREEN, TB_DEFAULT, "your edit has been saved.");
        tb_present();
        //adapted from https://github.com/git-bruh/termbox-widgets
        // now, wait for keyboard or input
        tb_peek_event(&event, field_saved ? 2000 : -1);  // 2 second timeout
        field_saved = false;
        switch (event.type) {
            case TB_EVENT_KEY:
                if (event.key == TB_KEY_ESC || event.key == TB_KEY_CTRL_C) {
                    goto done;
                }

                if (event.key == TB_KEY_ENTER) {
                    field_saved = true;
                }

                if (event.key == TB_KEY_CTRL_S) {
                    save = true;
                    goto done;
                }

                if (event.key == TB_KEY_ARROW_LEFT) {
                    current_tab--;
                    if (current_tab < 0) current_tab = N_TABS - 1;
                    current_row = 0;
                    current_field = 0;
                }

                if (event.key == TB_KEY_ARROW_RIGHT) {
                    current_tab++;
                    if (current_tab > N_TABS - 1) current_tab = 0;
                    current_row = 0;
                    current_field = 0;
                }
                // type into the selected field
                if (current_tab == TAB_GENERAL) {
                    if (current_field == NAME) edit_text(name, 48, NAME_CHARS, &event);
                    if (current_field == LAYERS && event.ch >= '1' && event.ch <= '5') {
                        n_layers = event.ch - '0';
                        layer = 0;
                    }
                }

                if (current_tab == TAB_COLORS) {
                    layer_t* layer = &layers[current_row];
                    if (current_field == BG) edit_text(bg, 7, HEX_CHARS, &event);
                    if (current_field == C_WEIGHT) edit_text(layer->weight, 8, NUMBER_CHARS, &event);
                    if (current_field == C1) edit_text(layer->c1, 7, HEX_CHARS, &event);
                    if (current_field == C2) edit_text(layer->c2, 7, HEX_CHARS, &event);
                }

                if (current_tab == TAB_RENDER) {
                    transform_row_t* row = &rows[layer][current_row];

                    if (current_field < VARIATION) {
                        edit_text(row->cells[current_field], 8, NUMBER_CHARS, &event);
                    }
                    
                    if (current_field == VARIATION && event.ch == ' ') {
                        next_variation(row->variation);
                    }
                }

                break;
            case TB_EVENT_MOUSE:
                if (event.key == TB_KEY_MOUSE_LEFT) {
                    handle_click(event.x, event.y, n_layers, &current_tab, &current_row, &current_field, &layer);
                }

                break;
        }
    }

    done:
    // make sure to shutdown
    tb_shutdown();

    // editing one file: save just that file
    if (save && mode == TAB_COLORS) save_color_config(name, bg, layers, n_layers);
    if (save && mode == TAB_RENDER) save_render_config(name, rows[0], 5);
    if (save && mode != TAB_GENERAL) printf("saved %s.txt\n", name);

    if (save && mode == TAB_GENERAL) {
        save_color_config(name, bg, layers, n_layers);
        for (int i = 0; i < n_layers; i++) {
            char layer_name[64];
            snprintf(layer_name, sizeof(layer_name), "%s-%d", name, i + 1);
            save_render_config(layer_name, rows[i], 5);
        }
        printf("your config files have been saved:\n");
        printf("   color-configs/%s.txt\n", name);
        for (int i = 0; i < n_layers; i++) {
            printf("   render-configs/%s-%d.txt\n", name, i + 1);
        }
        // print the updated -w command (can't select the text with the mouse bc of termbox mouse ctrl)
        printf("\nTo render, run:\n   ./fractal-stack %s.png %s.txt -w %s %d", name, name, name, n_layers);
        for (int i = 0; i < n_layers; i++) printf(" %s-%d.txt", name, i + 1);
        printf("\n\n");
    }
    return 0;
}
