/* gpio_out_gpiod.c - output line via libgpiod v2 (LED, buzzer) */
#include "gpio_out.h"
#include "gpio_chip.h"
#include <gpiod.h>
#include <stdlib.h>

struct gpio_out {
    struct gpiod_chip         *chip;
    struct gpiod_line_request *req;
    unsigned int               offset;
};

struct gpio_out *gpio_out_open(unsigned int offset, const char *name)
{
    struct gpio_out *g = calloc(1, sizeof *g);
    if (!g) return NULL;
    g->offset = offset;
    g->chip = eg_open_header_chip();
    if (!g->chip) goto err;

    struct gpiod_line_settings  *ls = gpiod_line_settings_new();
    struct gpiod_line_config    *lc = gpiod_line_config_new();
    struct gpiod_request_config *rc = gpiod_request_config_new();
    if (ls && lc && rc) {
        gpiod_line_settings_set_direction(ls, GPIOD_LINE_DIRECTION_OUTPUT);
        gpiod_line_settings_set_output_value(ls, GPIOD_LINE_VALUE_INACTIVE);
        if (gpiod_line_config_add_line_settings(lc, &offset, 1, ls) == 0) {
            gpiod_request_config_set_consumer(rc, name);
            g->req = gpiod_chip_request_lines(g->chip, rc, lc);
        }
    }
    if (ls) gpiod_line_settings_free(ls);
    if (lc) gpiod_line_config_free(lc);
    if (rc) gpiod_request_config_free(rc);
    if (g->req) return g;
err:
    if (g->chip) gpiod_chip_close(g->chip);
    free(g);
    return NULL;
}

int gpio_out_set(struct gpio_out *g, int on)
{
    return gpiod_line_request_set_value(g->req, g->offset,
               on ? GPIOD_LINE_VALUE_ACTIVE : GPIOD_LINE_VALUE_INACTIVE);
}

void gpio_out_close(struct gpio_out *g)
{
    if (!g) return;
    gpio_out_set(g, 0);
    gpiod_line_request_release(g->req);
    gpiod_chip_close(g->chip);
    free(g);
}
