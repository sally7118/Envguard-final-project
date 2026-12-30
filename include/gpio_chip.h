/* gpio_chip.h - find the gpiochip of the 40-pin header (RP1 on Raspberry Pi 5) */
#ifndef ENVGUARD_GPIO_CHIP_H
#define ENVGUARD_GPIO_CHIP_H
struct gpiod_chip;
struct gpiod_chip *eg_open_header_chip(void);
#endif
