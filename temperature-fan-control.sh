#!/bin/bash

SMC_TOOL="/Library/Application Support/NoBatteryFanControl/smc-tool"
last_rpm=""

restore_auto()
{
    "$SMC_TOOL" auto >/dev/null 2>&1
}

stop_control()
{
    exit 0
}

trap restore_auto EXIT
trap stop_control INT TERM

while true; do
    cpu_temp=$("$SMC_TOOL" temp TC0E 2>/dev/null)
    if [ -z "$cpu_temp" ]; then
        cpu_temp=$("$SMC_TOOL" temp TC0P 2>/dev/null)
    fi
    gpu_temp=$("$SMC_TOOL" temp TG0P 2>/dev/null)

    if [ -z "$cpu_temp" ]; then
        restore_auto
        last_rpm=""
        echo "$(date '+%F %T') temperature unavailable; restored automatic fan control"
        sleep 10
        continue
    fi

    temp=$cpu_temp
    if [ -n "$gpu_temp" ] && [ "$gpu_temp" -gt "$temp" ]; then
        temp=$gpu_temp
    fi

    if [ "$temp" -le 45 ]; then
        rpm=2400
    elif [ "$temp" -le 55 ]; then
        rpm=$((2400 + (temp - 45) * 120))
    elif [ "$temp" -le 70 ]; then
        rpm=$((3600 + (temp - 55) * 120))
    else
        rpm=5500
    fi

    if [ "$rpm" != "$last_rpm" ]; then
        "$SMC_TOOL" fan "$rpm"
        echo "$(date '+%F %T') cpu=${cpu_temp}C gpu=${gpu_temp:-n/a}C target=${rpm}RPM"
        last_rpm=$rpm
    else
        "$SMC_TOOL" fan "$rpm" >/dev/null
    fi

    sleep 4
done
