#!/bin/sh
# Runs after the rootfs is populated, before the image is packed.
set -e

TARGET_DIR="$1"

# Make sure novash is actually what greets tty1 even if a defconfig
# change regenerated inittab from BusyBox's default template.
grep -q "/sbin/novash" "${TARGET_DIR}/etc/inittab" || \
	echo "WARNING: /etc/inittab does not reference /sbin/novash" >&2

exit 0
