#!/usr/bin/env bash
# Copy a .uf2 onto a Pico BOOTSEL mass-storage drive, mounting it if needed.
# Usage: flash.sh <path-to.uf2> [timeout-seconds]
set -euo pipefail

UF2="${1:?usage: flash.sh <path-to.uf2> [timeout-seconds]}"
TIMEOUT="${2:-15}"
LABELS=("RP2350" "RPI-RP2")

[ -f "$UF2" ] || { echo "flash.sh: no such file: $UF2" >&2; exit 1; }

find_device() {
    # lsblk reads labels through sysfs/udev and needs no read access to the
    # block device, unlike blkid (which fails for users not in the "disk"
    # group: /dev/sdX is root:disk 660 on most distros).
    for label in "${LABELS[@]}"; do
        dev="$(lsblk -ln -o PATH,LABEL 2>/dev/null |
            awk -v want="$label" '$2 == want { print $1; exit }')"
        if [ -n "$dev" ]; then
            printf '%s\n' "$dev"
            return 0
        fi
    done
    # Fallback for environments without lsblk's PATH column: udev creates
    # these symlinks for every labelled partition.
    for label in "${LABELS[@]}"; do
        if [ -e "/dev/disk/by-label/$label" ]; then
            readlink -f "/dev/disk/by-label/$label"
            return 0
        fi
    done
    return 1
}

echo "flash.sh: waiting for BOOTSEL drive (${LABELS[*]})..."
dev=""
for ((i = 0; i < TIMEOUT * 2; i++)); do
    dev="$(find_device || true)"
    [ -n "$dev" ] && break
    sleep 0.5
done
if [ -z "$dev" ]; then
    echo "flash.sh: no BOOTSEL drive appeared after ${TIMEOUT}s" >&2
    if command -v lsusb >/dev/null 2>&1 && ! lsusb | grep -qi '2e8a:'; then
        echo "flash.sh: no Raspberry Pi USB device detected at all. Check the USB cable" >&2
        echo "flash.sh: (charge-only cables won't work) and try a direct port; or hold" >&2
        echo "flash.sh: BOOTSEL while plugging the dongle in to enter bootloader mode." >&2
    else
        echo "flash.sh: a Raspberry Pi device is present, but it did not expose an" >&2
        echo "flash.sh: RP2350/RPI-RP2 mass-storage drive. Hold BOOTSEL while plugging" >&2
        echo "flash.sh: the dongle in to enter bootloader mode." >&2
    fi
    exit 1
fi

mountpoint="$(lsblk -no MOUNTPOINT "$dev" | head -n1)"
did_mount=0
if [ -z "$mountpoint" ]; then
    echo "flash.sh: mounting $dev"
    mount_out="$(udisksctl mount -b "$dev" --no-user-interaction 2>&1)" || true
    mountpoint="$(printf '%s\n' "$mount_out" | sed -n "s/.*at \(.*\)\.$/\1/p")"
    if [ -n "$mountpoint" ]; then
        did_mount=1
    else
        # A desktop auto-mounter may have raced us and mounted it already
        # (udisksctl then reports AlreadyMounted) -- check once more.
        echo "$mount_out" >&2
        sleep 1
        mountpoint="$(lsblk -no MOUNTPOINT "$dev" | head -n1)"
    fi
fi
[ -n "$mountpoint" ] || { echo "flash.sh: could not mount $dev" >&2; exit 1; }

echo "flash.sh: copying $(basename "$UF2") -> $mountpoint"
cp "$UF2" "$mountpoint/"
sync

if [ "$did_mount" -eq 1 ]; then
    udisksctl unmount -b "$dev" --no-user-interaction >/dev/null 2>&1 || true
fi

echo "flash.sh: done. Device reboots into new firmware."
