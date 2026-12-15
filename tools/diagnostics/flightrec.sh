#!/bin/sh
L=/cache/logs/flight.csv
[ -f "$L" ] && [ $(wc -c < "$L") -gt 1000000 ] && rm -f "$L"
B=/sys/class/power_supply/battery
rsrp=$(sed -n 's/.*"rsrp":\(-[0-9.]*\).*/\1/p' /cache/logs/ca.json 2>/dev/null | head -1)
echo "$(date +%s),$(cut -d' ' -f1 /proc/uptime),$(cut -d' ' -f1 /proc/loadavg),$(cat $B/voltage_now 2>/dev/null),$(cat $B/capacity 2>/dev/null),$(cat $B/current_now 2>/dev/null),$(cat $B/status 2>/dev/null),${rsrp:-na},$(cat $B/temp 2>/dev/null)" >> "$L"
