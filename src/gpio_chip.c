/*
 * gpio_chip.c - on Raspberry Pi 5 the header GPIOs belong to the RP1 chip,
 * labelled "pinctrl-rp1". Its /dev/gpiochipN number differs between kernel
 * versions, so we search by label instead of hard-coding a number.
 */
#include "gpio_chip.h"
#include <gpiod.h>
#include <stdio.h>
#include <string.h>

struct gpiod_chip *eg_open_header_chip(void)
{
    char path[32];
    struct gpiod_chip *fallback = NULL;
    for (int i = 0; i < 16; i++) {
        snprintf(path, sizeof path, "/dev/gpiochip%d", i);
        if (!gpiod_is_gpiochip_device(path)) continue;
        struct gpiod_chip *c = gpiod_chip_open(path);
        if (!c) continue;
        struct gpiod_chip_info *info = gpiod_chip_get_info(c);
        int match = info && strcmp(gpiod_chip_info_get_label(info), "pinctrl-rp1") == 0;
        if (info) gpiod_chip_info_free(info);
        if (match) { if (fallback) gpiod_chip_close(fallback); return c; }
        if (!fallback) fallback = c; else gpiod_chip_close(c);
    }
    return fallback;        /* e.g. Raspberry Pi 4: gpiochip0 */
}
