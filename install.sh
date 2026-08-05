#!/bin/bash
set -e

cd "$(dirname "$0")"

if [ "$(id -u)" -ne 0 ]; then
    exec sudo "$0" "$@"
fi

THROTTLE_LABEL="com.local.no-battery-throttle"
FAN_LABEL="com.local.no-battery-fan-control"
THROTTLE_DIR="/Library/Application Support/VoltageShift"
FAN_DIR="/Library/Application Support/NoBatteryFanControl"
LAUNCH_DAEMONS="/Library/LaunchDaemons"

bootstrap_service()
{
    plist=$1
    attempt=1
    while ! launchctl bootstrap system "$plist" 2>/dev/null; do
        if [ "$attempt" -ge 45 ]; then
            echo "Could not bootstrap $plist after 45 seconds." >&2
            return 1
        fi
        attempt=$((attempt + 1))
        sleep 1
    done
}

for file in \
    voltageshift \
    VoltageShift.kext/Contents/Info.plist \
    fix-no-battery-throttle.sh \
    xcpm-control.c \
    intel-gpu-plimit.c \
    amd-gpu-plimit.c \
    com.local.no-battery-throttle.plist \
    smc-tool.c \
    temperature-fan-control.sh \
    com.local.no-battery-fan-control.plist
do
    if [ ! -e "$file" ]; then
        echo "Missing required file: $file" >&2
        exit 1
    fi
done

plutil -lint com.local.no-battery-throttle.plist
plutil -lint com.local.no-battery-fan-control.plist

if launchctl print "system/$FAN_LABEL" >/dev/null 2>&1; then
    launchctl bootout "system/$FAN_LABEL"
fi
if launchctl print "system/$THROTTLE_LABEL" >/dev/null 2>&1; then
    launchctl bootout "system/$THROTTLE_LABEL"
fi

mkdir -p "$THROTTLE_DIR" "$FAN_DIR"
ditto voltageshift "$THROTTLE_DIR/voltageshift"
ditto VoltageShift.kext "$THROTTLE_DIR/VoltageShift.kext"
ditto fix-no-battery-throttle.sh "$THROTTLE_DIR/fix-no-battery-throttle.sh"
xcrun clang -O2 xcpm-control.c \
    -o "$THROTTLE_DIR/xcpm-control"
xcrun clang -O2 intel-gpu-plimit.c \
    -framework IOKit \
    -o "$THROTTLE_DIR/intel-gpu-plimit"
xcrun clang -O2 amd-gpu-plimit.c \
    -framework IOKit \
    -framework CoreFoundation \
    -o "$THROTTLE_DIR/amd-gpu-plimit"
ditto temperature-fan-control.sh "$FAN_DIR/temperature-fan-control.sh"
xcrun clang -O2 smc-tool.c \
    -framework IOKit \
    -framework CoreFoundation \
    -o "$FAN_DIR/smc-tool"

chmod 755 \
    "$THROTTLE_DIR/voltageshift" \
    "$THROTTLE_DIR/fix-no-battery-throttle.sh" \
    "$THROTTLE_DIR/xcpm-control" \
    "$THROTTLE_DIR/intel-gpu-plimit" \
    "$THROTTLE_DIR/amd-gpu-plimit" \
    "$FAN_DIR/smc-tool" \
    "$FAN_DIR/temperature-fan-control.sh"
chown -R root:wheel "$THROTTLE_DIR" "$FAN_DIR"

install -o root -g wheel -m 644 \
    com.local.no-battery-throttle.plist \
    "$LAUNCH_DAEMONS/com.local.no-battery-throttle.plist"
install -o root -g wheel -m 644 \
    com.local.no-battery-fan-control.plist \
    "$LAUNCH_DAEMONS/com.local.no-battery-fan-control.plist"

pmset -a gpuswitch 1
launchctl enable "system/$THROTTLE_LABEL"
launchctl enable "system/$FAN_LABEL"
bootstrap_service "$LAUNCH_DAEMONS/com.local.no-battery-throttle.plist"
bootstrap_service "$LAUNCH_DAEMONS/com.local.no-battery-fan-control.plist"

echo "Installed and started no-battery CPU, Intel GPU, AMD GPU, and fan control services."
