/*
 * eventlog.c - one syslog line per event, formatted as CSV fields:
 *   Event_Type,Temperature_C,Threshold_C,Alert_Status,LED,Buzzer,Flame
 * The receiving rsyslog (on the PC) prepends Timestamp and Host.
 */
#include "eventlog.h"
#include "common.h"
#include <stdio.h>
#include <syslog.h>

void eventlog_open(int also_stderr)
{
    /* ident "envmond" -> $programname used by the rsyslog filters */
    openlog("envmond", LOG_PID | LOG_NDELAY | (also_stderr ? LOG_PERROR : 0), LOG_LOCAL0);
}

static int priority_of(int type)
{
    switch (type) {
    case EG_EV_THRESHOLD_EXCEEDED:
    case EG_EV_FLAME_DETECTED:   return LOG_ALERT;
    case EG_EV_SENSOR_ERROR:     return LOG_ERR;
    case EG_EV_TEMP_NORMAL:
    case EG_EV_FLAME_CLEARED:
    case EG_EV_BUZZER_MUTED:
    case EG_EV_SENSOR_RECOVERED: return LOG_NOTICE;
    default:                     return LOG_INFO;
    }
}

void eventlog_event(int type, const struct eg_status *st)
{
    char temp[16] = "";
    if (st->has_temp) snprintf(temp, sizeof temp, "%.2f", st->temp_c);
    syslog(priority_of(type), "%s,%s,%.2f,%s,%s,%s,%s",
           eg_event_name(type), temp, st->threshold_c,
           st->alarm ? "ALARM" : "NORMAL", st->led ? "ON" : "OFF",
           st->buzzer ? "ON" : "OFF", st->flame ? "YES" : "NO");
}

void eventlog_close(void) { closelog(); }
