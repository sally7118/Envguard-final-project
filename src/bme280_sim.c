/*
 * bme280_sim.c - simulated sensor. Reads one value per line from the file named
 * by $ENVGUARD_SIM_FILE ("ERR" = simulated read failure). Loops at end of file.
 */
#include "bme280.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *f; static const char *path;

int bme280_open(struct bme280 *s, const char *dev, uint8_t addr)
{
    (void)dev; memset(s, 0, sizeof *s); s->fd = 1; s->addr = addr; s->chip_id = 0x60;
    path = getenv("ENVGUARD_SIM_FILE");
    if (!path) { errno = ENOENT; return -1; }
    if (!f) f = fopen(path, "r");      /* keep position across re-opens */
    return f ? 0 : -1;
}
int bme280_read_temp(struct bme280 *s, double *t)
{
    (void)s; char line[64];
    if (!f) { errno = ENODEV; return -1; }
    if (!fgets(line, sizeof line, f)) { rewind(f); if (!fgets(line, sizeof line, f)) return -1; }
    if (strncmp(line, "ERR", 3) == 0) { errno = EIO; return -1; }
    *t = atof(line); return 0;
}
void bme280_close(struct bme280 *s) { (void)s; }
