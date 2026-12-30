/* alert.h - pure threshold/hysteresis logic. No I/O: easy to unit-test. */
#ifndef ENVGUARD_ALERT_H
#define ENVGUARD_ALERT_H

enum alert_state  { ALERT_NORMAL = 0, ALERT_ALARM = 1 };
enum alert_change { ALERT_NO_CHANGE = 0, ALERT_RAISED, ALERT_CLEARED };

struct alert {
    double threshold_c;   /* alarm when temp >= threshold              */
    double hysteresis_c;  /* clear when temp <= threshold - hysteresis */
    int    confirm;       /* consecutive samples needed to raise alarm */
    /* internal state */
    enum alert_state state;
    int    above_count;
};

void alert_init(struct alert *a, double threshold, double hysteresis, int confirm);
/* Feed one valid sample, returns whether the state changed. */
enum alert_change alert_update(struct alert *a, double temp_c);
#endif
