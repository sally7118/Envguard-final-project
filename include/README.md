# include/ – headers of envmond

Each header is the interface of one module in `src/`. The hardware modules (`bme280.h`, `gpio_in.h`,
`gpio_out.h`) have two implementations: the real one (i2c-dev, libgpiod) and a simulation for the PC.
The rest of the code only sees these interfaces, so the same logic runs on the Pi and in `make sim`.

| Header | Interface |
|---|---|
| `common.h` | Event types (`DAEMON_START`, `THRESHOLD_EXCEEDED`, `FLAME_DETECTED`, ...) and the status struct logged with every event |
| `alert.h` | Threshold / hysteresis state machine (pure logic, no I/O) |
| `bme280.h` | Open the sensor, read the temperature, close |
| `gpio_chip.h` | Find the gpiochip of the 40-pin header |
| `gpio_in.h` | Input lines with edge events; values are logical (1 = active) |
| `gpio_out.h` | One output line (LED, buzzer) |
| `eventlog.h` | Event logging through `syslog()` |
