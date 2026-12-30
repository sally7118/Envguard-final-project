/* gpio_out.h - one output line (LED, buzzer). libgpiod on target, stdout in simulation. */
#ifndef ENVGUARD_GPIO_OUT_H
#define ENVGUARD_GPIO_OUT_H
struct gpio_out;                                               /* opaque */
struct gpio_out *gpio_out_open(unsigned int offset, const char *name); /* NULL on error */
int  gpio_out_set(struct gpio_out *g, int on);                 /* 0 ok, -1 error */
void gpio_out_close(struct gpio_out *g);                       /* drives line low */
#endif
