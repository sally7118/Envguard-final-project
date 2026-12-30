# src/ – envmond source code (C)

`envmond` is the EnvGuard daemon. One process, three event sources, one mutex on the shared state.

| File | What it does |
|---|---|
| `envmond.c` | `main`: options, GPIO setup, input thread, two POSIX timers (sampling every 2 s, buzzer every 500 ms), `sigwait` for SIGINT/SIGTERM and a clean stop. Flame clear delay (`-c`) and sensor-failure handling (`-f`). |
| `alert.c` | Temperature alarm state machine: threshold, hysteresis and number of samples to confirm. No I/O, unit-tested in `tests/`. |
| `bme280.c` | BME280 over `/dev/i2c-1` (i2c-dev): chip-id check, calibration words, forced-mode measurement and the Bosch compensation formula from the datasheet. |
| `gpio_chip.c` | Finds the gpiochip of the 40-pin header by its label `pinctrl-rp1` (the number changes between kernels). |
| `gpio_in_gpiod.c` | Flame sensor and button with libgpiod v2: edge events, 20 ms kernel debounce, pull-up for the button. |
| `gpio_out_gpiod.c` | LED and buzzer outputs with libgpiod v2. |
| `eventlog.c` | Every event as one CSV line through `syslog()`; rsyslog does the rest. |
| `bme280_sim.c`, `gpio_in_sim.c`, `gpio_out_sim.c` | PC simulation of the sensor and the GPIO lines (`make sim`). |

Build: `make` (target, needs libgpiod >= 2.0), `make sim` (PC, no hardware), `make test` (unit test).
Inside the image the code is built by the Buildroot package `envguard` (see `buildroot/`).

Options (defaults in brackets): `-t` threshold °C [35], `-H` hysteresis °C [2], `-n` samples to confirm [2],
`-i` sample interval s [2], `-f` read failures before SENSOR_ERROR [3], `-c` flame clear delay s [3],
`-P` flame sensor active-high, `-a` I2C address [0x76], `-p` SAMPLE log line every N samples [30], `-v` also print to stderr.
