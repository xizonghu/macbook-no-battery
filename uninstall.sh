#!/bin/bash
set -e

if [ "$(id -u)" -ne 0 ]; then
    exec sudo "$0" "$@"
fi

THROTTLE_LABEL="com.local.no-battery-throttle"
FAN_LABEL="com.local.no-battery-fan-control"
THROTTLE_DIR="/Library/Application Support/VoltageShift"
FAN_DIR="/Library/Application Support/NoBatteryFanControl"
THROTTLE_PLIST="/Library/LaunchDaemons/com.local.no-battery-throttle.plist"
FAN_PLIST="/Library/LaunchDaemons/com.local.no-battery-fan-control.plist"

if launchctl print "system/$FAN_LABEL" >/dev/null 2>&1; then
    launchctl bootout "system/$FAN_LABEL"
fi
if [ -x "$FAN_DIR/smc-tool" ]; then
    "$FAN_DIR/smc-tool" auto
fi

if launchctl print "system/$THROTTLE_LABEL" >/dev/null 2>&1; then
    launchctl bootout "system/$THROTTLE_LABEL"
fi
if [ -x "$THROTTLE_DIR/intel-gpu-plimit" ]; then
    "$THROTTLE_DIR/intel-gpu-plimit" 16
fi
if [ -x "$THROTTLE_DIR/amd-gpu-plimit" ]; then
    "$THROTTLE_DIR/amd-gpu-plimit" 15
fi
pmset -a gpuswitch 2

rm -f "$FAN_PLIST" "$THROTTLE_PLIST"
rm -rf "$FAN_DIR" "$THROTTLE_DIR"
rm -f /var/log/no-battery-fan-control.log /var/log/no-battery-throttle.log

echo "Uninstalled no-battery services and restored automatic fan control and GPU PLimits."
echo "Reboot macOS to restore the CPU MSRs and XCPM settings to firmware defaults."
