// credit: https://github.com/termbox/termbox2 (mit license)
#define TB_IMPL
#define TB_OPT_ATTR_W 32  // enables truecolor
#include "termbox2.h"

#include "init.h"

// opens the config menu
int setup_configs(void) {
    struct tb_event event;
    tb_init();
    tb_print(0, 0, TB_BOLD, TB_DEFAULT, "fractal-stack config menu");
    tb_present();
    tb_poll_event(&event);
    tb_shutdown();
    return 0;
}