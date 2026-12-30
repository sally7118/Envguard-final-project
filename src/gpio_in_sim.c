/*
 * gpio_in_sim.c - simulated inputs. $ENVGUARD_SIM_INPUTS names a file with
 * lines "<time_ms> <gpio> <value>" (time from program start, ascending).
 */
#include "gpio_in.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define MAXEV 64
struct simev { long t_ms; unsigned int off; int val; };
struct gpio_in { struct simev ev[MAXEV]; int n, next; struct timespec t0; unsigned int off[8]; int val[8]; int nlines; };

static long now_ms(const struct gpio_in *g)
{
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - g->t0.tv_sec) * 1000 + (t.tv_nsec - g->t0.tv_nsec) / 1000000;
}

struct gpio_in *gpio_in_open(const struct gpio_in_cfg *lines, int n, unsigned int debounce_us)
{
    (void)debounce_us;
    struct gpio_in *g = calloc(1, sizeof *g);
    if (!g) return NULL;
    clock_gettime(CLOCK_MONOTONIC, &g->t0);
    for (int i = 0; i < n && i < 8; i++) { g->off[i] = lines[i].offset; g->val[i] = 0; }
    g->nlines = n;
    const char *path = getenv("ENVGUARD_SIM_INPUTS");
    FILE *f = path ? fopen(path, "r") : NULL;
    if (f) {
        while (g->n < MAXEV && fscanf(f, "%ld %u %d", &g->ev[g->n].t_ms, &g->ev[g->n].off, &g->ev[g->n].val) == 3)
            g->n++;
        fclose(f);
    }
    return g;
}

int gpio_in_wait(struct gpio_in *g, int timeout_ms, unsigned int *offset, int *value)
{
    long now = now_ms(g);
    long wait = timeout_ms;
    if (g->next < g->n) {
        long due = g->ev[g->next].t_ms - now;
        if (due <= timeout_ms) wait = due > 0 ? due : 0;
    }
    struct timespec ts = { wait / 1000, (wait % 1000) * 1000000L };
    nanosleep(&ts, NULL);
    if (g->next < g->n && now_ms(g) >= g->ev[g->next].t_ms) {
        struct simev *e = &g->ev[g->next++];
        for (int i = 0; i < g->nlines; i++) if (g->off[i] == e->off) g->val[i] = e->val;
        *offset = e->off; *value = e->val;
        return 1;
    }
    return 0;
}

int gpio_in_get(struct gpio_in *g, unsigned int offset)
{
    for (int i = 0; i < g->nlines; i++) if (g->off[i] == offset) return g->val[i];
    return -1;
}

void gpio_in_close(struct gpio_in *g) { free(g); }
