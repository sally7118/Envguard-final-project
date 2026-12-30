/* bme280.h - minimal temperature-only driver for BME280/BMP280 over i2c-dev */
#ifndef ENVGUARD_BME280_H
#define ENVGUARD_BME280_H
#include <stdint.h>

struct bme280 {
    int      fd;                  /* open("/dev/i2c-1") */
    uint8_t  addr;                /* 0x76 or 0x77       */
    uint8_t  chip_id;             /* 0x60 = BME280, 0x58 = BMP280 */
    uint16_t dig_T1;              /* calibration words from NVM   */
    int16_t  dig_T2, dig_T3;
};

/* All functions return 0 on success, -1 on error (errno is set). */
int  bme280_open(struct bme280 *s, const char *i2c_dev, uint8_t addr);
int  bme280_read_temp(struct bme280 *s, double *temp_c);  /* forced mode */
void bme280_close(struct bme280 *s);
#endif
