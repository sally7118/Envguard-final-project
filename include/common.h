/* common.h - event types shared by envmond modules */
#ifndef ENVGUARD_COMMON_H
#define ENVGUARD_COMMON_H

/* Event types (first field of every syslog message, Event_Type column in CSV). */
enum eg_event_type {
    EG_EV_DAEMON_START = 0,
    EG_EV_SAMPLE,             /* periodic heartbeat sample                    */
    EG_EV_THRESHOLD_EXCEEDED, /* temperature NORMAL -> ALARM                  */
    EG_EV_TEMP_NORMAL,        /* temperature ALARM -> NORMAL (hysteresis)     */
    EG_EV_FLAME_DETECTED,     /* flame sensor became active                   */
    EG_EV_FLAME_CLEARED,      /* flame sensor became inactive                 */
    EG_EV_BUZZER_MUTED,       /* button pressed while alarm active            */
    EG_EV_SENSOR_ERROR,       /* N consecutive BME280 read failures           */
    EG_EV_SENSOR_RECOVERED,   /* first good read after an error               */
    EG_EV_DAEMON_STOP
};

static inline const char *eg_event_name(int t)
{
    switch (t) {
    case EG_EV_DAEMON_START:       return "DAEMON_START";
    case EG_EV_SAMPLE:             return "SAMPLE";
    case EG_EV_THRESHOLD_EXCEEDED: return "THRESHOLD_EXCEEDED";
    case EG_EV_TEMP_NORMAL:        return "TEMP_NORMAL";
    case EG_EV_FLAME_DETECTED:     return "FLAME_DETECTED";
    case EG_EV_FLAME_CLEARED:      return "FLAME_CLEARED";
    case EG_EV_BUZZER_MUTED:       return "BUZZER_MUTED";
    case EG_EV_SENSOR_ERROR:       return "SENSOR_ERROR";
    case EG_EV_SENSOR_RECOVERED:   return "SENSOR_RECOVERED";
    case EG_EV_DAEMON_STOP:        return "DAEMON_STOP";
    default:                       return "UNKNOWN";
    }
}
#endif
