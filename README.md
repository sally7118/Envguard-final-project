# EnvGuard – temperature and flame alarm on Raspberry Pi 5 (Buildroot)

Version 2 – updated after the supervisor's review of the proposal:

| Review comment | Change |
|---|---|
| LED and BME280 are practiced in class – add components | Added an **active buzzer** (GPIO22), a **flame sensor** (GPIO17, digital) and a **mute button** (GPIO23) |
| How is hysteresis used to decide the LED? | The LED follows the alarm **state** (`alert.c`), not the last reading: ON at T >= threshold for `confirm` samples, OFF only at T <= threshold - hysteresis |
| Use the standard rsyslog/syslog-ng + logrotate | `envmond` logs with `syslog()`; `rsyslog` writes `/var/log/envguard.log`; `logrotate` (run by BusyBox `crond`) limits its size |
| Remote transfer is done with sockets, not message queues | The custom `logger` process and the POSIX message queue were removed. `rsyslog` forwards the events over a **TCP socket** to the PC |
| GPIO/I2C user-space material is taught next week; no kernel driver | No kernel driver. `libgpiod` (GPIO) and `i2c-dev` are used from user space |

## Layout
Every top-level folder has its own README.md.
```
src/, include/        envmond sources (C)                         -> src/README.md, include/README.md
tests/                unit test of the alarm logic (make test)    -> tests/README.md
buildroot/            Buildroot external tree + make-patch.sh     -> buildroot/README.md
pc/                   rsyslog + logrotate for the development PC  -> pc/README.md
```
The Buildroot patch is kept in its own repository (next section).

## Buildroot changes as a patch

**The patch is in a separate repository: https://github.com/sally7118/envguard-buildroot-patch**
(file `envguard-rpi-buildroot-2026.08.patch`, with its own README).

* **Source of the patch:** the Buildroot tree given in the course, `rpi-buildroot-2026.08` (Buildroot 2026.08);
  the patch is relative to the root of that tree (`patch -p1`).
* **Contents:** only build instructions – `package/envguard/`, one line in `package/Config.in`, `board/envguard/`
  (firmware config, kernel/BusyBox fragments, post-build script, rootfs overlay with `/etc/init.d/S90envguard` and
  `/etc/init.d/S95monit`) and `configs/envguard_rpi5_defconfig`. No `output/`, no `dl/`.
* **Made from:** the external tree `buildroot/external/` of this repository by `buildroot/make-patch.sh`.

### Installation: build the image from the patch
Requirements: a Linux PC with the course tree `~/rpi-buildroot-2026.08` (clean), `git`, internet, an SD card reader.

1. Get this project (the package builds `envmond` from `~/eg/envguard`) and the patch:
   ```
   git clone https://github.com/sally7118/Envguard-final-project- ~/eg/envguard
   git clone https://github.com/sally7118/envguard-buildroot-patch ~/eg/envguard-buildroot-patch
   ```
2. Apply the patch to the course tree:
   ```
   cd ~/rpi-buildroot-2026.08
   patch -p1 --dry-run < ~/eg/envguard-buildroot-patch/envguard-rpi-buildroot-2026.08.patch   # check: no FAILED
   patch -p1 < ~/eg/envguard-buildroot-patch/envguard-rpi-buildroot-2026.08.patch
   ```
3. Configure and build (first build ~1.5-2 hours):
   ```
   make O=$HOME/eg/output-intree envguard_rpi5_defconfig
   make -C $HOME/eg/output-intree
   ```
4. Flash: `sudo dd if=$HOME/eg/output-intree/images/sdcard.img of=/dev/sdX bs=4M status=progress conv=fsync && sync`
   (check the device with `lsblk`).
5. PC side as in [pc/README.md](pc/README.md); connect the Pi by cable, power on, after ~30 s
   `ssh root@192.168.50.2` (password `envguard`) and `monit summary`.

The same image can also be built without the patch, with the external tree – see [buildroot/README.md](buildroot/README.md).

## Wiring (physical pins) – wire only with the Pi powered off
| Part | Pin(s) |
|---|---|
| BME280 VIN / GND / SDA / SCL | 1 (3.3V) / 9 (GND) / 3 (GPIO2) / 5 (GPIO3). 6-pin board: CSB -> 3.3V, SDO -> GND (address 0x76) |
| Flame sensor KY-026 VCC / GND / DO | 17 (3.3V) / 14 (GND) / 11 (GPIO17). Never 5V: DO would then be 5V |
| Button | 16 (GPIO23) and 20 (GND), internal pull-up |
| LED + 330 ohm | 13 (GPIO27) -> 330 ohm -> LED anode (long leg); cathode -> 25 (GND) |
| Buzzer (active, 5V) + 2N2222 | buzzer + -> 2 (5V); buzzer - -> collector; emitter -> 6 (GND); base -> 330 ohm (or 1k) -> 15 (GPIO22). Optional 1N4148 across the buzzer, cathode to 5V |

## Quick start on a PC (no hardware)
```
make test
make sim
printf '30\n36\n37\n38\n34\n33\n32\n' > t.txt          # temperatures, one per sample
printf '1500 17 1\n2600 17 0\n' > in.txt                # <ms> <gpio> <value>
ENVGUARD_SIM_FILE=t.txt ENVGUARD_SIM_INPUTS=in.txt ./envmond_sim -i 1 -v
```
With `-v` the syslog messages are also printed to stderr.

## Buildroot (built and tested with the course tree, Buildroot 2026.08)
```
cd ~/rpi-buildroot-2026.08
make O=$HOME/eg/output14 BR2_EXTERNAL=$HOME/eg/envguard/buildroot/external envguard_rpi5_defconfig
make -C $HOME/eg/output14             # first build ~1.5-2 hours (also builds GCC 14), needs internet
# result: $HOME/eg/output14/images/sdcard.img
```
Or apply the patch (separate repository, see "Buildroot changes as a patch" above) and build in-tree.
`envguard_rpi5_defconfig` = `raspberrypi5_defconfig` + EnvGuard. Points that matter:
* Internal toolchain **GCC 14, glibc, kernel headers 6.12**: `libgpiod2` (libgpiod >= 2.0) needs headers >= 5.10
  (the Bootlin "stable" toolchain has 5.4); with the Bootlin bleeding-edge one (GCC 15) the kernel hung at boot.
* `BR2_PACKAGE_RPI_FIRMWARE_INSTALL_DTB_OVERLAYS=y`: Pi 5 boards with the D0 chip need `overlays/bcm2712d0.dtbo`,
  otherwise the kernel hangs silently right after "Device tree loaded".
* `linux.fragment` builds I2C (i2c-dev + DesignWare RP1 controller) into the kernel: the image has no mdev/udev to load modules.
* `board/envguard/config_5.txt` = Buildroot's `config_5.txt` + `dtparam=i2c_arm=on` (-> `/dev/i2c-1`).
* Serial console on header pins 6 (GND), 8 (TXD, GPIO14) and 10 (RXD, GPIO15): `dtparam=uart0=on` and
  `enable_rp1_uart=1` in `board/envguard/config_5.txt`, `console=ttyAMA0,115200` in `board/envguard/cmdline_5.txt`.
  Use a 3.3V USB-TTL cable, leave its 5V (red) wire unconnected; on the PC: `minicom -D /dev/ttyUSB0 -b 115200`.
* Static IP: Pi 192.168.50.2, PC 192.168.50.1 (direct cable). Hostname `envguard`, root password `envguard`, SSH by dropbear.
* Time: chrony on the Pi takes the time from the PC (`/etc/chrony.conf`); `S90envguard` waits up to 20 s for the
  sync (`chronyc waitsync`) before starting envmond. Times are in UTC.
* Start at boot: `/etc/init.d/S90envguard` (after `S01rsyslogd` and `S49chronyd`).
* Supervision: **monit** (`/etc/init.d/S95monit`, `/etc/monitrc`) checks envmond every 5 s through its pidfile and
  starts it again with `S90envguard start` if it dies. `monit summary` shows the state. To stop envmond by hand
  (e.g. a manual run with other flags) first `monit unmonitor envmond`, afterwards `monit monitor envmond`.

After changing the C code: `make envguard-dirclean all` in the output directory, then reflash, or copy only the binary:
`ssh root@192.168.50.2 'cat > /usr/bin/envmond.new && chmod +x /usr/bin/envmond.new' < ~/eg/output14/build/envguard-2.1/envmond`

## Development PC (Oracle Linux 10.2 in VMware Workstation Pro)
VM network: adapter 1 = NAT (internet), adapter 2 = Bridged to the Ethernet port (VMnet0, not Automatic).
```
sudo dnf install -y gcc gcc-c++ make binutils diffutils patch gzip bzip2 perl tar cpio unzip \
  rsync file bc findutils gawk wget git python3 which sed ncurses-devel
# adapter 2 (e.g. ens37) -> 192.168.50.1/24, trusted firewalld zone
sudo nmcli con add type ethernet ifname ens37 con-name envguard \
  ipv4.method manual ipv4.addresses 192.168.50.1/24 ipv6.method disabled connection.zone trusted
sudo mkdir -p /var/log/envguard
sudo cp pc/rsyslog.d/10-envguard.conf /etc/rsyslog.d/
sudo cp pc/logrotate.d/envguard /etc/logrotate.d/
sudo restorecon -Rv /etc/rsyslog.d /etc/logrotate.d /var/log/envguard
sudo rsyslogd -N1 && sudo systemctl restart rsyslog
tail -f /var/log/envguard/events.csv
```
SELinux needs no change: rsyslog may already bind TCP 514. On Ubuntu use apt, `chown syslog:adm` on the log directory and ufw instead.

## Tested on the Raspberry Pi 5 (13 acceptance tests, all passed)
| Test | Requirement | Result |
|---|---|---|
| Boot to `DAEMON_START` | <= 60 s | 24-28 s |
| Sampling period | 2 s +-0.1 s | 2.000 s +-0.0005 s |
| Hysteresis | alarm at 35 C (2 samples), off at 33 C | passed |
| Flame response | <= 1000 ms | max 24 ms (54 measurements) |
| Mute button | buzzer off, LED stays | passed |
| Sensor error | SENSOR_ERROR / SENSOR_RECOVERED | passed |
| Log latency to the PC | <= 2000 ms | max 10.4 ms, median 1.6 ms |
| No log loss while the PC is down | all lines arrive | 10000/10000 and 12000/12000 (queue 50000) |
| Log size on the Pi | <= 500 KB | 212 KB |
| envmond CPU / memory | < 5 % / < 10 MB | 0 % / 1.6 MB (VmHWM) |
| GPIO currents | <= 16 mA per pin | 3.9 / 2.6 / 3.3 mA (LED / buzzer base / button) |
| 13. monit restarts envmond | after `kill -9` envmond runs again | detected within 5 s, running again 5 s later (new PID), one new DAEMON_START |

Flame module KY-026 is active-high: `-P` in `S90envguard`. The flame alarm turns off only after `-c` seconds
(default 3) without flame, so a flickering flame keeps one alarm. BME280 at 0x76 (`-a 0x77` if `i2cdetect -y 1` shows 77).
