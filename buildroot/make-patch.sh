#!/bin/sh
# make-patch.sh - turn the EnvGuard external tree into one patch against the
# course Buildroot tree (rpi-buildroot-2026.08). Nothing in that tree is changed.
#
#   usage:  buildroot/make-patch.sh <buildroot-dir> [output.patch]
#   e.g.    buildroot/make-patch.sh ~/rpi-buildroot-2026.08
#
# The patch adds (in-tree form of buildroot/external/):
#   package/envguard/          the envguard package (+ one line in package/Config.in)
#   board/envguard/            config.txt, cmdline.txt, kernel/BusyBox fragments, rootfs overlay
#   configs/envguard_rpi5_defconfig
# No output/ and no dl/. Apply it with:  cd <buildroot-dir> && patch -p1 < envguard-....patch
set -e

BR=${1:?usage: $0 <buildroot-dir> [output.patch]}
BR=$(cd "$BR" && pwd)
HERE=$(cd "$(dirname "$0")" && pwd)            # .../envguard/buildroot
EXT=$HERE/external
OUT=${2:-$HERE/../patches/envguard-rpi-buildroot-2026.08.patch}
DEF=$EXT/configs/envguard_rpi5_defconfig

[ -f "$BR/package/Config.in" ] && [ -f "$BR/Makefile" ] || { echo "error: $BR is not a Buildroot tree"; exit 1; }
[ -d "$BR/package/envguard" ] && { echo "error: $BR already has package/envguard (patch applied?). Use a clean tree."; exit 1; }
grep -q 'source "package/busybox/Config.in"' "$BR/package/Config.in" || { echo "error: package/Config.in has no busybox line"; exit 1; }

# the defconfig must be the final one (make savedefconfig from the tested build)
if ! grep -q '^BR2_PACKAGE_CHRONY=y' "$DEF" \
   || grep -q '^BR2_TOOLCHAIN_EXTERNAL' "$DEF"; then
    echo "error: $DEF is not the final configuration."
    echo "  run first:  make -C ~/eg/output14 savedefconfig BR2_DEFCONFIG=$DEF"
    exit 1
fi

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$TMP/a/package" "$TMP/b/package" "$TMP/b/board" "$TMP/b/configs"

# a/ = the course tree as it is (only the file we change)
cp "$BR/package/Config.in" "$TMP/a/package/Config.in"

# b/package/Config.in = the same + the envguard menu entry, right after busybox
awk '{ print }
     /source "package\/busybox\/Config.in"/ { sub(/busybox/, "envguard"); print }' \
    "$BR/package/Config.in" > "$TMP/b/package/Config.in"

# b/package/envguard: in-tree version of the package
mkdir -p "$TMP/b/package/envguard"
cp "$EXT/package/envguard/Config.in" "$TMP/b/package/envguard/Config.in"
sed 's|^ENVGUARD_SITE = .*|# the EnvGuard project directory (with Makefile, src/, include/); override with\n#   make ENVGUARD_SRC_DIR=/path/to/envguard\nENVGUARD_SRC_DIR ?= $(HOME)/eg/envguard\nENVGUARD_SITE = $(ENVGUARD_SRC_DIR)|' \
    "$EXT/package/envguard/envguard.mk" | grep -v '^# the project root (envguard/) is two levels above' \
    > "$TMP/b/package/envguard/envguard.mk"

# b/board/envguard: copied as is (modes kept: S90envguard stays executable)
cp -a "$EXT/board/envguard" "$TMP/b/board/envguard"

# b/configs: same defconfig, external paths -> in-tree paths
sed -e 's|\$(BR2_EXTERNAL_ENVGUARD_PATH)/board/|board/|g' \
    -e 's|^# (make BR2_EXTERNAL=.*|# (make envguard_rpi5_defconfig - in-tree, from envguard-rpi-buildroot-2026.08.patch)|' \
    "$DEF" > "$TMP/b/configs/envguard_rpi5_defconfig"
if grep -rq 'BR2_EXTERNAL' "$TMP/b/configs" "$TMP/b/package/envguard"; then
    echo "error: a BR2_EXTERNAL reference is left in the in-tree files:"; grep -rn 'BR2_EXTERNAL' "$TMP/b/configs" "$TMP/b/package/envguard"; exit 1
fi

# git-style diff: keeps the executable bit of S90envguard ("new file mode 100755")
mkdir -p "$(dirname "$OUT")"
# (--no-prefix + roots named a and b = paths "a/package/..." "b/package/...", as patch -p1 expects)
rc=0; ( cd "$TMP" && git diff --no-index --no-prefix a b ) > "$OUT" || rc=$?
[ $rc -le 1 ] || { echo "error: git diff failed"; exit 1; }

# check: the patch applies to a copy of the course file and S90envguard comes out executable
mkdir -p "$TMP/check/package"
cp "$BR/package/Config.in" "$TMP/check/package/Config.in"
( cd "$TMP/check" && patch -p1 -s < "$OUT" )
[ -x "$TMP/check/board/envguard/rootfs_overlay/etc/init.d/S90envguard" ] || { echo "error: S90envguard lost its x bit"; exit 1; }
grep -q 'source "package/envguard/Config.in"' "$TMP/check/package/Config.in"

echo "patch written: $OUT"
echo "  files: $(grep -c '^diff --git' "$OUT"), lines: $(wc -l < "$OUT")"
echo "  Buildroot: $(cd "$BR" && make -s print-version 2>/dev/null || echo "$BR")"
echo "  check: applies to package/Config.in of $BR, S90envguard executable - OK"
