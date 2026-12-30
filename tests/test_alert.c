/* Unit test for the pure threshold logic: `make test` */
#include <stdio.h>
#include "alert.h"

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); fails++; } else printf("ok:   %s\n", msg); } while (0)

int main(void)
{
    struct alert a;
    alert_init(&a, 35.0, 2.0, 2);

    CHECK(alert_update(&a, 30.0) == ALERT_NO_CHANGE, "30.0 below threshold: no change");
    CHECK(alert_update(&a, 36.0) == ALERT_NO_CHANGE, "first sample >= 35 is only counted (confirm=2)");
    CHECK(alert_update(&a, 30.0) == ALERT_NO_CHANGE, "a single spike resets the counter");
    CHECK(alert_update(&a, 36.0) == ALERT_NO_CHANGE, "spike again, count=1");
    CHECK(alert_update(&a, 37.0) == ALERT_RAISED,    "second consecutive sample raises the alarm");
    CHECK(a.state == ALERT_ALARM,                    "state is ALARM");
    CHECK(alert_update(&a, 38.0) == ALERT_NO_CHANGE, "still above: alarm is NOT raised again");
    CHECK(alert_update(&a, 34.0) == ALERT_NO_CHANGE, "34.0 is below threshold but inside hysteresis band");
    CHECK(alert_update(&a, 33.5) == ALERT_NO_CHANGE, "33.5 > 33.0: still ALARM");
    CHECK(alert_update(&a, 35.5) == ALERT_NO_CHANGE, "bounce up: no new event");
    CHECK(alert_update(&a, 33.0) == ALERT_CLEARED,   "33.0 <= threshold-hysteresis: cleared");
    CHECK(a.state == ALERT_NORMAL,                   "state is NORMAL");
    CHECK(alert_update(&a, 35.0) == ALERT_NO_CHANGE, "35.0 == threshold counts as above (count 1)");
    CHECK(alert_update(&a, 35.0) == ALERT_RAISED,    "exactly at threshold twice -> raised");

    printf(fails ? "\n%d test(s) FAILED\n" : "\nall tests passed\n", fails);
    return fails != 0;
}
