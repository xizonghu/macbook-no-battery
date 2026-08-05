#!/bin/bash
set -e

cd "$(dirname "$0")"

if [ "$(id -u)" -ne 0 ]; then
    exec sudo "$0" "$@"
fi

./intel-gpu-plimit 0
./amd-gpu-plimit 0
if ioreg -r -c VoltageShiftAnVMSR -d 1 2>/dev/null | grep -q VoltageShiftAnVMSR; then
    ./voltageshift write 0x1fc 0x64005e
    ./voltageshift write 0x774 0x80001a08

    echo "MSR 0x1FC:"
    ./voltageshift read 0x1fc
    echo "MSR 0x774:"
    ./voltageshift read 0x774
else
    echo "VoltageShift IOService unavailable; skipped CPU MSR settings."
fi
./xcpm-control 100 16666

echo "XCPM forced idle:"
sysctl machdep.xcpm.forced_idle_ratio machdep.xcpm.forced_idle_period
echo "Intel GPU PLimit: 0"
echo "AMD GPU PLimit: 0"
