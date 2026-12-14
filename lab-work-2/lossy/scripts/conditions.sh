#!/usr/bin/env bash
# Writes the test conditions: machine, system, compiler, codec versions and the
# state of the machine (load, power, CPU governor) when the tests started.
#
# usage: scripts/conditions.sh [file.md]   (default: results/tables/conditions.md)
set -eu
cd "$(dirname "$0")/.."

file=${1:-results/tables/conditions.md}
mkdir -p "$(dirname "$file")"

# version package: version of an installed Debian/Ubuntu package
version() {
    dpkg-query -W -f '${Version}' "$1" 2> /dev/null || echo "not installed"
}

power="unknown"
for supply in /sys/class/power_supply/A*/online; do
    [[ -e $supply ]] || continue
    [[ $(< "$supply") == 1 ]] && power="mains" || power="battery"
done

governor=/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor
{
    echo "# Test conditions"
    echo
    echo "| | |"
    echo "|---|---|"
    echo "| Date | $(date +%F) |"
    echo "| Code | commit $(git rev-parse --short HEAD) |"
    echo "| CPU | $(grep -m1 'model name' /proc/cpuinfo | cut -d: -f2 | xargs) |"
    echo "| Memory | $(free -h --si | awk '/^Mem/ { print $2 }') |"
    echo "| System | $(. /etc/os-release; echo "$PRETTY_NAME"), Linux $(uname -r) |"
    echo "| Compiler | $(${CXX:-g++} --version | head -1), -O3 -march=native |"
    echo "| JPEG | libjpeg-turbo $(version libjpeg-turbo-progs) |"
    echo "| JPEG 2000 | OpenJPEG $(version libopenjp2-tools) |"
    echo "| JPEG XL | libjxl $(version libjxl-tools) |"
    echo "| Threads | 1 for every codec |"
    echo "| Runs of each measurement | ${REPEAT:-1}, the fastest is kept |"
    echo "| Power | $power |"
    echo "| CPU governor | $(cat $governor 2> /dev/null || echo unknown) |"
    echo "| Load average at the start | $(cut -d' ' -f1 /proc/loadavg) |"
} > "$file"
cat "$file"
