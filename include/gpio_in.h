/*
 * gpio_in.h - input lines with edge events (flame sensor, mute button).
 * Values are LOGICAL: 1 = active (active-low lines are inverted by libgpiod).
 */
#ifndef ENVGUARD_GPIO_IN_H
#define ENVGUARD_GPIO_IN_H

struct gpio_in_cfg {
    unsigned int offset;
    int active_low;      /* 1: line reads 0 when "active"            */
    int pull_up;         /* 1: enable internal pull-up (button)      */
};

struct gpio_in;
struct gpio_in *gpio_in_open(const struct gpio_in_cfg *lines, int n, unsigned int debounce_us);
/* 1 = event (offset/value filled), 0 = timeout, -1 = error */
int  gpio_in_wait(struct gpio_in *g, int timeout_ms, unsigned int *offset, int *value);
int  gpio_in_get(struct gpio_in *g, unsigned int offset);     /* current logical value */
void gpio_in_close(struct gpio_in *g);
#endif
