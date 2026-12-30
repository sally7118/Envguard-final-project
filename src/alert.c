#include "alert.h"

void alert_init(struct alert *a, double threshold, double hysteresis, int confirm)
{
    a->threshold_c  = threshold;
    a->hysteresis_c = hysteresis;
    a->confirm      = confirm < 1 ? 1 : confirm;
    a->state        = ALERT_NORMAL;
    a->above_count  = 0;
}

enum alert_change alert_update(struct alert *a, double t)
{
    if (a->state == ALERT_NORMAL) {
        if (t >= a->threshold_c) {
            if (++a->above_count >= a->confirm) {
                a->state = ALERT_ALARM;
                a->above_count = 0;
                return ALERT_RAISED;
            }
        } else {
            a->above_count = 0;         /* spike filter: must be consecutive */
        }
    } else { /* ALERT_ALARM */
        if (t <= a->threshold_c - a->hysteresis_c) {
            a->state = ALERT_NORMAL;
            a->above_count = 0;
            return ALERT_CLEARED;
        }
    }
    return ALERT_NO_CHANGE;
}
