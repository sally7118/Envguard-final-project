/* gpio_out_sim.c - simulation: prints output changes (make sim) */
#include "gpio_out.h"
#include <stdio.h>
#include <stdlib.h>

struct gpio_out { unsigned int offset; const char *name; int state; };

struct gpio_out *gpio_out_open(unsigned int offset, const char *name)
{
    struct gpio_out *g = calloc(1, sizeof *g);
    if (g) { g->offset = offset; g->name = name; g->state = -1; }
    return g;
}

int gpio_out_set(struct gpio_out *g, int on)
{
    if (g->state != on)                     /* print only real changes */
        printf("[%s GPIO%u] %s\n", g->name, g->offset, on ? "ON" : "OFF");
    fflush(stdout);
    g->state = on;
    return 0;
}

void gpio_out_close(struct gpio_out *g) { if (g) { gpio_out_set(g, 0); free(g); } }
