/*
 * bme280.c - temperature-only BME280/BMP280 reader using Linux i2c-dev.
 * Compensation formula: Bosch BME280 datasheet, section 4.2.3 (32-bit integer).
 */
#include "bme280.h"
#include <errno.h>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define REG_ID        0xD0
#define REG_RESET     0xE0
#define REG_CTRL_HUM  0xF2
#define REG_STATUS    0xF3
#define REG_CTRL_MEAS 0xF4
#define REG_TEMP_MSB  0xFA
#define REG_CALIB_T   0x88          /* dig_T1 .. dig_T3, 6 bytes */

static int reg_read(struct bme280 *s, uint8_t reg, uint8_t *buf, size_t len)
{
    if (write(s->fd, &reg, 1) != 1) return -1;
    ssize_t n = read(s->fd, buf, len);
    if (n != (ssize_t)len) { if (n >= 0) errno = EIO; return -1; }
    return 0;
}

static int reg_write(struct bme280 *s, uint8_t reg, uint8_t val)
{
    uint8_t b[2] = { reg, val };
    if (write(s->fd, b, 2) != 2) { return -1; }
    return 0;
}

int bme280_open(struct bme280 *s, const char *i2c_dev, uint8_t addr)
{
    memset(s, 0, sizeof *s);
    s->addr = addr;
    s->fd = open(i2c_dev, O_RDWR | O_CLOEXEC);
    if (s->fd < 0) return -1;
    if (ioctl(s->fd, I2C_SLAVE, addr) < 0) goto fail;

    if (reg_read(s, REG_ID, &s->chip_id, 1) < 0) goto fail;
    if (s->chip_id != 0x60 && s->chip_id != 0x58) { errno = ENODEV; goto fail; }

    uint8_t c[6];
    if (reg_read(s, REG_CALIB_T, c, 6) < 0) goto fail;
    s->dig_T1 = (uint16_t)(c[1] << 8 | c[0]);          /* little endian */
    s->dig_T2 = (int16_t) (c[3] << 8 | c[2]);
    s->dig_T3 = (int16_t) (c[5] << 8 | c[4]);
    return 0;
fail: {
        int e = errno; close(s->fd); s->fd = -1; errno = e; return -1;
    }
}

int bme280_read_temp(struct bme280 *s, double *temp_c)
{
    /* humidity skipped (ctrl_hum=0), then: osrs_t=x1, osrs_p=skip, mode=forced */
    if (s->chip_id == 0x60 && reg_write(s, REG_CTRL_HUM, 0x00) < 0) return -1;
    if (reg_write(s, REG_CTRL_MEAS, (1 << 5) | (0 << 2) | 0x01) < 0) return -1;

    /* wait for "measuring" bit (status bit 3) to clear; typ. ~2.5 ms */
    uint8_t st = 0x08;
    for (int i = 0; i < 50 && (st & 0x08); i++) {
        usleep(1000);
        if (reg_read(s, REG_STATUS, &st, 1) < 0) return -1;
    }
    if (st & 0x08) { errno = ETIMEDOUT; return -1; }

    uint8_t d[3];
    if (reg_read(s, REG_TEMP_MSB, d, 3) < 0) return -1;
    int32_t adc_T = ((int32_t)d[0] << 12) | ((int32_t)d[1] << 4) | (d[2] >> 4);
    if (adc_T == 0x80000) { errno = EIO; return -1; }  /* "skipped" marker */

    int32_t v1 = (((adc_T >> 3) - ((int32_t)s->dig_T1 << 1)) * (int32_t)s->dig_T2) >> 11;
    int32_t dt = (adc_T >> 4) - (int32_t)s->dig_T1;
    int32_t v2 = (((dt * dt) >> 12) * (int32_t)s->dig_T3) >> 14;
    int32_t t_fine = v1 + v2;
    int32_t T = (t_fine * 5 + 128) >> 8;               /* 0.01 degC units */
    *temp_c = T / 100.0;
    return 0;
}

void bme280_close(struct bme280 *s)
{
    if (s->fd >= 0) { close(s->fd); s->fd = -1; }
}
