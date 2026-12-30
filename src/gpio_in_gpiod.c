/*
 * gpio_in_gpiod.c - input lines with edge detection via libgpiod v2.
 * The kernel debounces the lines and queues edge events; we read the current
 * LOGICAL value after each event, so active-low handling is done by the kernel.
 */
#include "gpio_in.h"
#include "gpio_chip.h"
#include <gpiod.h>
#include <stdint.h>
#include <stdlib.h>

#define EVBUF 8

struct gpio_in {
    struct gpiod_chip              *chip;
    struct gpiod_line_request      *req;
    struct gpiod_edge_event_buffer *buf;
    int pending, next;               /* events read but not yet returned */
};

struct gpio_in *gpio_in_open(const struct gpio_in_cfg *lines, int n, unsigned int debounce_us)
{
    struct gpio_in *g = calloc(1, sizeof *g);
    if (!g) return NULL;
    g->chip = eg_open_header_chip();
    g->buf  = gpiod_edge_event_buffer_new(EVBUF);
    struct gpiod_line_config    *lc = gpiod_line_config_new();
    struct gpiod_request_config *rc = gpiod_request_config_new();
    int ok = g->chip && g->buf && lc && rc;

    for (int i = 0; ok && i < n; i++) {        /* each line has its own settings */
        struct gpiod_line_settings *ls = gpiod_line_settings_new();
        if (!ls) { ok = 0; break; }
        gpiod_line_settings_set_direction(ls, GPIOD_LINE_DIRECTION_INPUT);
        gpiod_line_settings_set_edge_detection(ls, GPIOD_LINE_EDGE_BOTH);
        gpiod_line_settings_set_active_low(ls, lines[i].active_low);
        gpiod_line_settings_set_bias(ls, lines[i].pull_up ? GPIOD_LINE_BIAS_PULL_UP
                                                          : GPIOD_LINE_BIAS_DISABLED);
        gpiod_line_settings_set_debounce_period_us(ls, debounce_us);
        if (gpiod_line_config_add_line_settings(lc, &lines[i].offset, 1, ls) < 0) ok = 0;
        gpiod_line_settings_free(ls);
    }
    if (ok) {
        gpiod_request_config_set_consumer(rc, "envmond-in");
        g->req = gpiod_chip_request_lines(g->chip, rc, lc);
    }
    if (lc) gpiod_line_config_free(lc);
    if (rc) gpiod_request_config_free(rc);
    if (g->req) return g;

    gpio_in_close(g);
    return NULL;
}

int gpio_in_wait(struct gpio_in *g, int timeout_ms, unsigned int *offset, int *value)
{
    if (g->next >= g->pending) {
        int r = gpiod_line_request_wait_edge_events(g->req, (int64_t)timeout_ms * 1000000);
        if (r <= 0) return r;                              /* 0 timeout, -1 error */
        g->pending = gpiod_line_request_read_edge_events(g->req, g->buf, EVBUF);
        g->next = 0;
        if (g->pending <= 0) return -1;
    }
    struct gpiod_edge_event *ev = gpiod_edge_event_buffer_get_event(g->buf, g->next++);
    *offset = gpiod_edge_event_get_line_offset(ev);
    *value  = gpio_in_get(g, *offset);
    return *value < 0 ? -1 : 1;
}

int gpio_in_get(struct gpio_in *g, unsigned int offset)
{
    enum gpiod_line_value v = gpiod_line_request_get_value(g->req, offset);
    return v == GPIOD_LINE_VALUE_ERROR ? -1 : (v == GPIOD_LINE_VALUE_ACTIVE);
}

void gpio_in_close(struct gpio_in *g)
{
    if (!g) return;
    if (g->req)  gpiod_line_request_release(g->req);
    if (g->buf)  gpiod_edge_event_buffer_free(g->buf);
    if (g->chip) gpiod_chip_close(g->chip);
    free(g);
}
