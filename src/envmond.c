/*
 * envmond.c - EnvGuard daemon: temperature + flame alarm with LED and buzzer.
 *
 *   sample timer  (timer_create, SIGEV_THREAD, every 2 s):
 *                   read BME280 -> alert_update() (threshold + hysteresis)
 *   buzzer timer  (timer_create, SIGEV_THREAD, every 500 ms):
 *                   toggles the buzzer while the alarm is active and not muted
 *   input thread  (pthread): waits for GPIO edge events
 *                   flame sensor -> alarm,  button -> mute buzzer
 *                   flame is "fast on, slow off": FLAME_DETECTED at once,
 *                   FLAME_CLEARED only after clear_delay_ms without flame
 *                   (a flickering flame does not toggle the alarm)
 *   main thread:  blocks SIGINT/SIGTERM and waits for them with sigwait()
 *
 * Every state change is logged with syslog() (see eventlog.c).
 * All shared state is protected by one mutex (c->lock).
 */
#include <errno.h>
#include <getopt.h>
#include <syslog.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "alert.h"
#include "bme280.h"
#include "common.h"
#include "eventlog.h"
#include "gpio_in.h"
#include "gpio_out.h"

struct config {
    double   threshold_c, hysteresis_c;
    int      confirm;          /* samples above threshold before alarm      */
    int      interval_s;       /* sampling period                           */
    int      heartbeat_every;  /* SAMPLE event every N samples, 0 = never   */
    int      max_fail;         /* consecutive read failures -> SENSOR_ERROR */
    const char *i2c_dev;
    int      i2c_addr;
    unsigned led_gpio, buzzer_gpio, flame_gpio, button_gpio;
    int      flame_active_low; /* depends on the flame module (check with gpioget) */
    long     clear_delay_ms;   /* flame must be gone this long before FLAME_CLEARED */
    int      verbose;
};

struct ctx {
    struct config cfg;
    pthread_mutex_t lock;              /* protects everything below */
    struct alert  alert;               /* temperature state machine */
    struct gpio_out *led, *buzzer;
    struct gpio_in  *inputs;
    /* state */
    double last_temp; int has_temp;
    int flame, muted, sensor_error;
    int flame_raw;                     /* last value from the sensor            */
    int clear_pending;                 /* flame gone, waiting for clear_delay   */
    struct timespec clear_at;          /* CLOCK_MONOTONIC deadline for the clear */
    int led_on, buzzer_on, blink;
    /* sampler */
    struct bme280 dev; int dev_ready, fails; unsigned long nsamples;
    volatile int stopping;
};

/* ---------- helpers (call with c->lock held) ---------- */
static int alarm_active(const struct ctx *c)
{
    return c->alert.state == ALERT_ALARM || c->flame;
}

static void log_event(struct ctx *c, int type)
{
    struct eg_status st = { c->has_temp, c->last_temp, c->cfg.threshold_c,
                            alarm_active(c), c->led_on, c->buzzer_on, c->flame };
    eventlog_event(type, &st);
}

/* Decide the outputs from the current STATE (not from the last reading). */
static void apply_outputs(struct ctx *c)
{
    int alarm = alarm_active(c);
    if (!alarm) c->muted = 0;                           /* next alarm will sound */

    int led = alarm ? 1 : (c->sensor_error ? c->blink : 0);
    if (led != c->led_on && gpio_out_set(c->led, led) == 0) c->led_on = led;

    if (!alarm || c->muted) {                           /* buzzer timer only beeps */
        if (c->buzzer_on && gpio_out_set(c->buzzer, 0) == 0) c->buzzer_on = 0;
    }
}

/* ---------- 2 s sample timer ---------- */
static void sample_once(struct ctx *c)
{
    double t = 0;
    int ok = 0;

    if (!c->dev_ready && bme280_open(&c->dev, c->cfg.i2c_dev, (uint8_t)c->cfg.i2c_addr) == 0)
        c->dev_ready = 1;                               /* (re)initialise sensor */
    if (c->dev_ready) {
        if (bme280_read_temp(&c->dev, &t) == 0) ok = 1;
        else { bme280_close(&c->dev); c->dev_ready = 0; }
    }

    if (!ok) {
        if (c->cfg.verbose) fprintf(stderr, "envmond: read failed (%d): %s\n", c->fails + 1, strerror(errno));
        if (++c->fails >= c->cfg.max_fail) {
            if (!c->sensor_error) { c->sensor_error = 1; c->has_temp = 0; log_event(c, EG_EV_SENSOR_ERROR); }
            c->blink = !c->blink;                       /* slow blink = sensor fault */
            apply_outputs(c);
        }
        return;
    }

    c->fails = 0;
    c->last_temp = t; c->has_temp = 1;
    if (c->sensor_error) { c->sensor_error = 0; apply_outputs(c); log_event(c, EG_EV_SENSOR_RECOVERED); }
    c->nsamples++;
    if (c->cfg.verbose) printf("T=%.2f C  temp_state=%s flame=%d\n", t, c->alert.state ? "ALARM" : "NORMAL", c->flame);

    switch (alert_update(&c->alert, t)) {
    case ALERT_RAISED:  apply_outputs(c); log_event(c, EG_EV_THRESHOLD_EXCEEDED); break;
    case ALERT_CLEARED: apply_outputs(c); log_event(c, EG_EV_TEMP_NORMAL);        break;
    default:
        if (c->cfg.heartbeat_every && c->nsamples % c->cfg.heartbeat_every == 0)
            log_event(c, EG_EV_SAMPLE);
    }
}

static void sample_cb(union sigval sv)
{
    struct ctx *c = sv.sival_ptr;
    pthread_mutex_lock(&c->lock);
    if (!c->stopping) sample_once(c);
    pthread_mutex_unlock(&c->lock);
}

/* ---------- 500 ms buzzer timer: beep-beep pattern ---------- */
static void buzzer_cb(union sigval sv)
{
    struct ctx *c = sv.sival_ptr;
    pthread_mutex_lock(&c->lock);
    if (!c->stopping && alarm_active(c) && !c->muted) {
        int on = !c->buzzer_on;
        if (gpio_out_set(c->buzzer, on) == 0) c->buzzer_on = on;
    }
    pthread_mutex_unlock(&c->lock);
}

/* ---------- input thread: flame sensor + mute button ---------- */
static long ms_until(const struct timespec *t)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (t->tv_sec - now.tv_sec) * 1000L + (t->tv_nsec - now.tv_nsec) / 1000000L;
}

/* call with c->lock held */
static void flame_input(struct ctx *c, int val)
{
    c->flame_raw = val;
    if (val) {
        c->clear_pending = 0;                  /* flame back before the delay: no change */
        if (!c->flame) { c->flame = 1; apply_outputs(c); log_event(c, EG_EV_FLAME_DETECTED); }
    } else if (c->flame && !c->clear_pending) {
        clock_gettime(CLOCK_MONOTONIC, &c->clear_at);
        c->clear_at.tv_sec  += c->cfg.clear_delay_ms / 1000;
        c->clear_at.tv_nsec += (c->cfg.clear_delay_ms % 1000) * 1000000L;
        if (c->clear_at.tv_nsec >= 1000000000L) { c->clear_at.tv_sec++; c->clear_at.tv_nsec -= 1000000000L; }
        c->clear_pending = 1;
    }
}

/* call with c->lock held */
static void flame_check_clear(struct ctx *c)
{
    if (c->clear_pending && !c->flame_raw && ms_until(&c->clear_at) <= 0) {
        c->clear_pending = 0;
        c->flame = 0;
        apply_outputs(c);
        log_event(c, EG_EV_FLAME_CLEARED);
    }
}

static void *input_thread(void *arg)
{
    struct ctx *c = arg;
    while (!c->stopping) {
        unsigned int off; int val;
        long wait_ms = 500;                                  /* 500 ms: re-check stopping */
        pthread_mutex_lock(&c->lock);
        if (c->clear_pending) {
            long left = ms_until(&c->clear_at);
            if (left < wait_ms) wait_ms = left < 0 ? 0 : left;
        }
        pthread_mutex_unlock(&c->lock);

        int r = gpio_in_wait(c->inputs, (int)wait_ms, &off, &val);
        if (r < 0) { perror("gpio_in_wait"); sleep(1); continue; }

        pthread_mutex_lock(&c->lock);
        if (r == 1 && off == c->cfg.flame_gpio && val != c->flame_raw) {
            flame_input(c, val);
        } else if (r == 1 && off == c->cfg.button_gpio && val == 1) {  /* press (not release) */
            if (alarm_active(c) && !c->muted) {
                c->muted = 1;
                apply_outputs(c);
                log_event(c, EG_EV_BUZZER_MUTED);
            }
        }
        flame_check_clear(c);
        pthread_mutex_unlock(&c->lock);
    }
    return NULL;
}

/* ---------- setup ---------- */
static int start_timer(timer_t *tid, void (*fn)(union sigval), struct ctx *c, long period_ms)
{
    struct sigevent sev = { .sigev_notify = SIGEV_THREAD, .sigev_notify_function = fn,
                            .sigev_value.sival_ptr = c };
    struct itimerspec its = {
        .it_value    = { 0, 1 },                                   /* first expiry: now */
        .it_interval = { period_ms / 1000, (period_ms % 1000) * 1000000L },
    };
    if (timer_create(CLOCK_MONOTONIC, &sev, tid) < 0) return -1;
    return timer_settime(*tid, 0, &its, NULL);
}

static void usage(const char *p)
{
    fprintf(stderr,
      "usage: %s [-t threshold_C] [-H hysteresis_C] [-n confirm] [-i interval_s]\n"
      "          [-p heartbeat_every] [-f max_fail] [-d i2c_dev] [-a i2c_addr]\n"
      "          [-L led_gpio] [-B buzzer_gpio] [-F flame_gpio] [-K button_gpio]\n"
      "          [-P] (flame output is active-HIGH) [-c flame_clear_delay_s] [-v]\n", p);
}

int main(int argc, char **argv)
{
    struct ctx c = { .cfg = { .threshold_c = 35.0, .hysteresis_c = 2.0, .confirm = 2,
                              .interval_s = 2, .heartbeat_every = 30, .max_fail = 3,
                              .i2c_dev = "/dev/i2c-1", .i2c_addr = 0x76,
                              .led_gpio = 27, .buzzer_gpio = 22, .flame_gpio = 17,
                              .button_gpio = 23, .flame_active_low = 1,
                              .clear_delay_ms = 3000 },
                     .lock = PTHREAD_MUTEX_INITIALIZER };
    int opt;
    while ((opt = getopt(argc, argv, "t:H:n:i:p:f:d:a:L:B:F:K:Pc:vh")) != -1) {
        switch (opt) {
        case 't': c.cfg.threshold_c     = atof(optarg); break;
        case 'H': c.cfg.hysteresis_c    = atof(optarg); break;
        case 'n': c.cfg.confirm         = atoi(optarg); break;
        case 'i': c.cfg.interval_s      = atoi(optarg); break;
        case 'p': c.cfg.heartbeat_every = atoi(optarg); break;
        case 'f': c.cfg.max_fail        = atoi(optarg); break;
        case 'd': c.cfg.i2c_dev         = optarg; break;
        case 'a': c.cfg.i2c_addr        = (int)strtol(optarg, NULL, 0); break;
        case 'L': c.cfg.led_gpio        = (unsigned)atoi(optarg); break;
        case 'B': c.cfg.buzzer_gpio     = (unsigned)atoi(optarg); break;
        case 'F': c.cfg.flame_gpio      = (unsigned)atoi(optarg); break;
        case 'K': c.cfg.button_gpio     = (unsigned)atoi(optarg); break;
        case 'P': c.cfg.flame_active_low = 0; break;
        case 'c': c.cfg.clear_delay_ms  = (long)(atof(optarg) * 1000.0); break;
        case 'v': c.cfg.verbose         = 1; break;
        default:  usage(argv[0]); return 2;
        }
    }
    if (c.cfg.interval_s < 1) c.cfg.interval_s = 1;
    if (c.cfg.clear_delay_ms < 0) c.cfg.clear_delay_ms = 0;
    alert_init(&c.alert, c.cfg.threshold_c, c.cfg.hysteresis_c, c.cfg.confirm);
    eventlog_open(c.cfg.verbose);

    /* Block the signals BEFORE creating any thread, so only sigwait() gets them. */
    sigset_t set;
    sigemptyset(&set); sigaddset(&set, SIGINT); sigaddset(&set, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &set, NULL);

    c.led    = gpio_out_open(c.cfg.led_gpio, "envmond-led");
    c.buzzer = gpio_out_open(c.cfg.buzzer_gpio, "envmond-buzzer");
    struct gpio_in_cfg in[2] = {
        { c.cfg.flame_gpio,  c.cfg.flame_active_low, 0 },
        { c.cfg.button_gpio, 1, 1 },                   /* button to GND + pull-up */
    };
    c.inputs = gpio_in_open(in, 2, 20000);              /* 20 ms debounce */
    if (!c.led || !c.buzzer || !c.inputs) {
        int e = errno;
        const char *why = e ? strerror(e) : "no usable /dev/gpiochip* (check: gpiodetect)";
        fprintf(stderr, "envmond: cannot request GPIO lines (%s)\n", why);
        syslog(LOG_ERR, "DAEMON_ERROR,cannot request GPIO lines: %s", why);
        return 1;
    }
    gpio_out_set(c.led, 0); gpio_out_set(c.buzzer, 0);
    c.flame = gpio_in_get(c.inputs, c.cfg.flame_gpio) == 1;  /* state at start-up */
    c.flame_raw = c.flame;

    pthread_mutex_lock(&c.lock);
    apply_outputs(&c);
    log_event(&c, EG_EV_DAEMON_START);
    pthread_mutex_unlock(&c.lock);

    pthread_t th;
    timer_t sample_tid, buzzer_tid;
    if (pthread_create(&th, NULL, input_thread, &c) != 0 ||
        start_timer(&sample_tid, sample_cb, &c, c.cfg.interval_s * 1000L) < 0 ||
        start_timer(&buzzer_tid, buzzer_cb, &c, 500) < 0) {
        perror("start"); return 1;
    }

    int sig;
    sigwait(&set, &sig);                               /* sleep until SIGINT/SIGTERM */

    c.stopping = 1;
    timer_delete(sample_tid);
    timer_delete(buzzer_tid);
    pthread_join(th, NULL);

    pthread_mutex_lock(&c.lock);                       /* waits for a running callback */
    gpio_out_set(c.led, 0);    c.led_on = 0;
    gpio_out_set(c.buzzer, 0); c.buzzer_on = 0;
    log_event(&c, EG_EV_DAEMON_STOP);
    pthread_mutex_unlock(&c.lock);

    bme280_close(&c.dev);
    gpio_in_close(c.inputs);
    gpio_out_close(c.led);
    gpio_out_close(c.buzzer);
    eventlog_close();
    return 0;
}
