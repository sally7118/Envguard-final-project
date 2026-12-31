# buildroot/ – everything Buildroot needs to build the EnvGuard image

The Buildroot tree of the course (`rpi-buildroot-2026.08`) is **not changed**. All project changes are kept here,
in two equivalent forms:

1. `external/` – a Buildroot external tree (`BR2_EXTERNAL`). This is how the tested image was built.
2. A patch against the course tree, made from `external/` by `make-patch.sh` and kept in a separate repository:
   https://github.com/sally7118/envguard-buildroot-patch

## external/
| Path | What it is |
|---|---|
| `external.desc`, `Config.in`, `external.mk` | Declare the external tree `ENVGUARD` and include its package |
| `package/envguard/` | The `envguard` package: builds `envmond` from the project root, depends on `libgpiod2` |
| `configs/envguard_rpi5_defconfig` | Final configuration (`make savedefconfig` of the tested build): `raspberrypi5_defconfig` + EnvGuard |
| `configs/envguard_extra.config`, `configs/envguard_gcc14.config` | The same changes as fragments, to add on top of `raspberrypi5_defconfig` |
| `board/envguard/config_5.txt`, `cmdline_5.txt` | Pi firmware: I2C on, UART console on pins 8/10, `enable_rp1_uart=1`; kernel command line `console=ttyAMA0,115200` |
| `board/envguard/linux.fragment` | Kernel: i2c-dev and the RP1 I2C controller built in |
| `board/envguard/busybox.fragment` | BusyBox: crond with `/etc/cron/crontabs` |
| `board/envguard/post-build.sh` | Sets `/etc/monitrc` to mode 0600 (monit refuses a wider control file; git keeps only 644/755) |
| `board/envguard/rootfs_overlay/` | Files copied into the image: `/etc/init.d/S90envguard` (start script), `/etc/init.d/S95monit` + `/etc/monitrc` (monit restarts envmond if it dies), `rsyslog.conf`, `chrony.conf`, `logrotate.conf` + `logrotate.d/envguard`, `cron/crontabs/root`, `network/interfaces` (192.168.50.2) |

Main choices: internal toolchain GCC 14 + glibc + kernel headers 6.12 (libgpiod2 needs headers >= 5.10),
`BR2_PACKAGE_RPI_FIRMWARE_INSTALL_DTB_OVERLAYS=y` (Pi 5 D0 boards need `overlays/bcm2712d0.dtbo`),
rsyslog instead of BusyBox syslogd (TCP forwarding with a queue), chrony (time from the PC), dropbear (ssh),
monit (process supervision, as recommended in the course).

## Build with the external tree (how the image was built and tested)
```
cd ~/rpi-buildroot-2026.08
make O=$HOME/eg/output14 BR2_EXTERNAL=$HOME/eg/envguard/buildroot/external envguard_rpi5_defconfig
make -C $HOME/eg/output14                     # first build ~1.5-2 h (also builds the compiler)
# result: ~/eg/output14/images/sdcard.img
```

## Build with the patch instead
```
cd ~/rpi-buildroot-2026.08                    # a clean course tree
patch -p1 < ~/eg/envguard-buildroot-patch/envguard-rpi-buildroot-2026.08.patch
make O=$HOME/eg/output-intree envguard_rpi5_defconfig
make -C $HOME/eg/output-intree
```
The in-tree package takes the source from `$(HOME)/eg/envguard`; another place: `make ENVGUARD_SRC_DIR=/path/to/envguard`.
Use a new output directory: one that was configured with `BR2_EXTERNAL` remembers it.

## Make the patch again (after changing anything in external/)
```
make -C ~/eg/output14 savedefconfig BR2_DEFCONFIG=$HOME/eg/envguard/buildroot/external/configs/envguard_rpi5_defconfig
~/eg/envguard/buildroot/make-patch.sh ~/rpi-buildroot-2026.08 ~/eg/envguard-buildroot-patch/envguard-rpi-buildroot-2026.08.patch
# then commit + push the patch repository
```
`make-patch.sh` checks the defconfig is the final one, converts `$(BR2_EXTERNAL_ENVGUARD_PATH)/board/...` to `board/...`,
writes a git-style diff (keeps the executable bit of `S90envguard`) and checks that it applies.
