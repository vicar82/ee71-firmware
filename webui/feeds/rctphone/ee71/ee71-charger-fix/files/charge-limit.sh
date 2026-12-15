#!/bin/sh
# charge-limit: держит батарею в окне LO..HI % при внешнем питании.
# ENABLED=0 в /jrd-resource/charge_limit.conf отключает.
# Механика: battery/parameters/disable_charging=1 -> драйвер обнуляет ток заряда.
CONF=/jrd-resource/charge_limit.conf
HI=80
LO=70
ENABLED=1
[ -r "$CONF" ] && . "$CONF"
[ "$ENABLED" = "1" ] || exit 0
B=/sys/class/power_supply/battery
U=/sys/class/power_supply/usb
[ -w "$B/parameters/disable_charging" ] || exit 0
[ "$(cat $U/online 2>/dev/null)" = "1" ] || exit 0
cap=$(cat $B/capacity 2>/dev/null)
dis=$(cat $B/parameters/disable_charging 2>/dev/null)
case "$cap" in ''|*[!0-9]*) exit 0 ;; esac
if [ "$cap" -ge "$HI" ] && [ "$dis" != "1" ]; then
    echo 1 > $B/parameters/disable_charging 2>/dev/null
    logger -t charge-limit "cap=$cap% >= $HI%: charge OFF"
fi
if [ "$cap" -le "$LO" ] && [ "$dis" = "1" ]; then
    echo 0 > $B/parameters/disable_charging 2>/dev/null
    logger -t charge-limit "cap=$cap% <= $LO%: charge ON"
fi
exit 0
