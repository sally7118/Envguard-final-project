# EnvGuard
# Target / Buildroot build:   make            (needs libgpiod >= 2.0)
# PC simulation build:        make sim        (no hardware, no libgpiod)
# Unit test of the logic:     make test

CC      ?= gcc
override CFLAGS += -Wall -Wextra -O2 -D_GNU_SOURCE -Iinclude
LIBS     = -lpthread -lrt

COMMON = src/envmond.c src/alert.c src/eventlog.c

all: envmond

envmond: $(COMMON) src/bme280.c src/gpio_chip.c src/gpio_out_gpiod.c src/gpio_in_gpiod.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ -lgpiod $(LIBS)

sim: envmond_sim

envmond_sim: $(COMMON) src/bme280_sim.c src/gpio_out_sim.c src/gpio_in_sim.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LIBS)

test: tests/test_alert.c src/alert.c
	$(CC) $(CFLAGS) -o tests/test_alert $^ && ./tests/test_alert

clean:
	rm -f envmond envmond_sim tests/test_alert

.PHONY: all sim test clean
