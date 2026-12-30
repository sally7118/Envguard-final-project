# pc/ – configuration of the development PC (log receiver)

The Pi forwards every event over TCP to the PC (192.168.50.1:514). These files make the PC receive them,
write them as CSV and keep the file size bounded. The PC (Oracle Linux 10.2 VM) is also the NTP server of the Pi.

| File | Install as | What it does |
|---|---|---|
| `rsyslog.d/10-envguard.conf` | `/etc/rsyslog.d/10-envguard.conf` | TCP input on port 514; lines from host `envguard` go to `/var/log/envguard/events.csv` with the columns Timestamp(Pi, UTC), Host, Event_Type, Temperature_C, Threshold_C, Alert_Status, LED, Buzzer, Flame, Received(PC) |
| `logrotate.d/envguard` | `/etc/logrotate.d/envguard` | Rotates `events.csv` weekly, keeps 8 compressed files |

```
sudo mkdir -p /var/log/envguard
sudo cp rsyslog.d/10-envguard.conf /etc/rsyslog.d/
sudo cp logrotate.d/envguard /etc/logrotate.d/
sudo restorecon -Rv /etc/rsyslog.d /etc/logrotate.d /var/log/envguard
sudo rsyslogd -N1 && sudo systemctl restart rsyslog
```

NTP server for the Pi, in `/etc/chrony.conf` on the PC:
```
allow 192.168.50.0/24
local stratum 10
```
then `sudo systemctl restart chronyd`. The network card to the Pi is in the firewalld `trusted` zone.
