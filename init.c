// credit: https://github.com/termbox/termbox2 (mit license)
//         https://github.com/git-bruh/termbox-widgets/README.md (mit license)

#define TB_IMPL
#define TB_OPT_ATTR_W 32  // enables truecolor
#include "termbox2.h"
#include "init.h"
#include <stdbool.h>

#define TAB_WIDTH 12
#define N_TABS 3

char* tab_labels[N_TABS] = { "general", "colors", "render" };

// one tab per config + general for building the ./f-s command
enum tabs { TAB_GENERAL, TAB_COLORS, TAB_RENDER };
enum general_fields { NAME, LAYERS };
enum color_fields { BG, C_WEIGHT, C1, C2 };
enum render_fields { WEIGHT, COLOR, X1, X2, X3, Y1, Y2, Y3, VARIATION };

// for color config
typedef struct layer {
    float weight;
    char c1[7];
    char c2[7];
} layer_t;

// for render config
typedef struct transform_row {
    float cells[8];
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

    tb_printf(0, 3, name_color, TB_DEFAULT, "name:    %s", name);
    tb_printf(0, 4, layers_color, TB_DEFAULT, "layers:  %d", n_layers);
    tb_printf(0, 6, TB_DEFAULT, TB_DEFAULT, 
              "./fractal-stack %s.png %s.txt -w %s %d %s.txt",
              name, name, name, n_layers, name);
}

// colors tab view - background, weight, c1, c2
void draw_colors(char* background, layer_t* layers, int n_layers, int current_row, int current_field) {
    tb_print(0, 3, TB_DEFAULT, TB_DEFAULT, "background:");
    draw_color_block(17, 3, highlight(current_field == BG), background);

    tb_print(0, 5, TB_BOLD, TB_DEFAULT, "layer   weight   c1             c2");
    for (int i = 0; i < n_layers; i++) {
        int y = 6 + i;
        bool on_row = (i == current_row);
        tb_printf(0, y, TB_DEFAULT, TB_DEFAULT, "%d", i + 1);
        tb_printf(8, y, highlight(on_row && current_field == C_WEIGHT), TB_DEFAULT, "%.2f", layers[i].weight);
        draw_color_block(17, y, highlight(on_row && current_field == C1), layers[i].c1);
        draw_color_block(32, y, highlight(on_row && current_field == C2), layers[i].c2);
    }
}

// render tab view - one row per transform
void draw_render(transform_row_t* rows, int n_rows, int current_row, int current_field) {
    char* headers[9] = { "weight", "color", "x1", "x2", "x3", "y1", "y2", "y3", "variation" };
    for (int i = 0; i < 9; i++) {
        tb_print(5 + i * 8, 3, TB_BOLD, TB_DEFAULT, headers[i]);
    }

    for (int i = 0; i < n_rows; i++) {
        int y = 4 + i;
        bool on_row = (i == current_row);
        tb_printf(0, y, TB_DEFAULT, TB_DEFAULT, "T%d", i + 1);
        for (int j = 0; j < 8; j++) {
            tb_printf(5 + j * 8, y, highlight(on_row && current_field == j), TB_DEFAULT, "%.2f", rows[i].cells[j]);
        }
        tb_print(69, y, highlight(on_row && current_field == VARIATION), TB_DEFAULT, rows[i].variation);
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
void handle_click(int x, int y, int n_layers, int* tab, int* row, int* field) {
    if (y == 1 && x < N_TABS * TAB_WIDTH) {
        *tab = x / TAB_WIDTH;
        *row = 0;
        *field = 0;
    } else if (*tab == TAB_GENERAL && (y == 3 || y == 4)) {
        *field = y - 3;
    } else if (*tab == TAB_COLORS && y == 3) {
        *field = BG;
    } else if (*tab == TAB_COLORS && y >= 6 && y < 6 + n_layers) {
        *row = y - 6;
        *field = C_WEIGHT;
        if (x >= 17) *field = C1;
        if (x >= 32) *field = C2;
    } else if (*tab == TAB_RENDER && y >= 4 && y < 9) {
        *row = y - 4;
        *field = (x - 5) / 8;
        if (*field > VARIATION) *field = VARIATION;
    }
}

// opens the config menu
// credit: https://github.com/git-bruh/termbox-widgets/README.md (mit license)
int setup_configs(void) {
    struct tb_event event;
    int current_tab = TAB_GENERAL;
    char name[48] = "untitled";
    int n_layers = 3;
    int current_field = 0;
    int current_row = 0;

    // default values from color-config2 and render-config2
    char bg[7] = "000000";
    layer_t layers[5] = {
        { 0.3, "f0a202", "d95d39" },
        { 0.5, "0e1428", "455959" },
        { 0.2, "7b9e89", "ffffff" },
    };
    transform_row_t rows[5] = {
        { { 0.1,  0.5, 1,   0,   0,    0,   0.3,  1   }, "linear" },
        { { 0.3,  0.6, 0.3, 0.3, 0.4,  0,   0.5,  0   }, "sinusoidal" },
        { { 0.45, 0.1, 0.7, 0.3, 0.1,  0.2, 0,    0   }, "sinusoidal" },
        { { 0.15, 0.3, 0.2, 0.2, 0,    0.1, 0,    0.3 }, "spherical" },
        { { 0.2,  0.4, 0.3, 0.2, 0.15, 0.2, 0.25, 0.1 }, "swirl" },
    };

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
                draw_render(rows, 5, current_row, current_field);
                break;
        }
        
        tb_print(0, 0, TB_BOLD, TB_DEFAULT, "fractal-stack config menu");
        tb_present();
        // now, wait for keyboard or input
        tb_poll_event(&event);
        switch (event.type) {
            case TB_EVENT_KEY:
                if (event.key == TB_KEY_ESC || event.key == TB_KEY_CTRL_C)
                    goto done;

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

                break;
            case TB_EVENT_MOUSE:
                if (event.key == TB_KEY_MOUSE_LEFT) {
                    handle_click(event.x, event.y, n_layers, &current_tab, &current_row, &current_field);
                }

                break;
        }
    }

    done:
    // make sure to shutdown
    tb_shutdown();
    return 0;
}

