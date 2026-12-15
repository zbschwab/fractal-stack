// credit: https://github.com/termbox/termbox2 (mit license)
#define TB_IMPL
#define TB_OPT_ATTR_W 32  // enables truecolor
#include "termbox2.h"
#include "init.h"
#include <stdbool.h>

#define TAB_WIDTH 12
#define N_TABS 3

// one clickable tab per config + general for building the ./f-s command
enum tabs { 
    TAB_GENERAL, 
    TAB_COLORS, 
    TAB_RENDER 
};

char* tab_labels[N_TABS] = { "general", "colors", "render" };

// the row of tabs at the top, the open one is highlighted
void draw_tabs(int tab) {
    for (int i = 0; i < N_TABS; i++) {
        uint32_t foreground = TB_DEFAULT;
        if (i == tab) foreground = TB_REVERSE;
        tb_print(i * TAB_WIDTH, 1, foreground, TB_DEFAULT, tab_labels[i]);
    }
}
// opens the config menu
int setup_configs(void) {
    struct tb_event event;
    int current_tab = TAB_GENERAL;
    tb_init();
    // mouse clicks
    

    while (true) {
        // draw tabs
        draw_tabs(current_tab);
        // draw current tab's contents
        
        tb_print(0, 0, TB_BOLD, TB_DEFAULT, "fractal-stack config menu");
        tb_present();
        // wait for input

        tb_poll_event(&event);
        // handle input (tab switching, config changing, quitting)
        if (event.key == TB_KEY_ESC) break;
        if (event.key == TB_KEY_ARROW_LEFT) {
            current_tab--;
            if (current_tab < 0) current_tab = N_TABS - 1;
        }
        
        if (event.key == TB_KEY_ARROW_RIGHT) {
            current_tab++;
            if (current_tab > N_TABS - 1) current_tab = 0;
        }
    }

    tb_shutdown();
    return 0;
}

