/*
 * eventlog.h - event logging through the standard syslog() API.
 * rsyslogd receives the messages on /dev/log (Unix socket), writes them locally
 * and forwards them over TCP to the development PC.
 */
#ifndef ENVGUARD_EVENTLOG_H
#define ENVGUARD_EVENTLOG_H

struct eg_status {           /* snapshot written with every event */
    int    has_temp;
    double temp_c;
    double threshold_c;
    int    alarm, led, buzzer, flame;
};

void eventlog_open(int also_stderr);
void eventlog_event(int type, const struct eg_status *st);
void eventlog_close(void);
#endif
