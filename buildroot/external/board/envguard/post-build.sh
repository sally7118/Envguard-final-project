#!/bin/sh
# EnvGuard post-build script (runs after board/raspberrypi5/post-build.sh).
# git keeps only 644/755, but monit refuses a control file wider than 0600.
TARGET=${TARGET_DIR:-$1}
chmod 0600 "$TARGET/etc/monitrc"
