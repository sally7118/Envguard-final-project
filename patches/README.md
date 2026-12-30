# patches/ – Buildroot changes as a patch

`envguard-rpi-buildroot-2026.08.patch`

* **Source of the patch:** the Buildroot tree given in the course, `rpi-buildroot-2026.08` (Buildroot 2026.08).
  The patch is relative to the root of that tree.
* **Made by:** `buildroot/make-patch.sh` from the external tree `buildroot/external/` (the same files, in-tree paths).
* **Contains only build instructions:** `package/envguard/`, one line in `package/Config.in`, `board/envguard/`
  (firmware config, kernel/BusyBox fragments, rootfs overlay) and `configs/envguard_rpi5_defconfig`.
  No `output/`, no `dl/`, no build results.

Apply and build:
```
cd ~/rpi-buildroot-2026.08
patch -p1 --dry-run < /path/to/envguard-rpi-buildroot-2026.08.patch   # check first
patch -p1 < /path/to/envguard-rpi-buildroot-2026.08.patch
make O=$HOME/eg/output-intree envguard_rpi5_defconfig
make -C $HOME/eg/output-intree
```
The package builds `envmond` from `$(HOME)/eg/envguard` (the root of this repository);
for another location add `ENVGUARD_SRC_DIR=/path/to/envguard` to the make command.
