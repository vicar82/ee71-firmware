#!/bin/sh
# hostapd-watchdog: держит hostapd в соответствии с /etc/hostapd.conf.
#  - конфиг изменился (md5) -> перезапуск с новым конфигом
#  - hostapd лёг -> подъём
#  - ht2040_coex_disable (2.4GHz-артефакт core_app, unknown option) -> вычищать
# Hash храним в /var/volatile (tmpfs) — ноль записей на NAND в простое.
CONF=/etc/hostapd.conf
HASH=/var/volatile/.hapconf.md5

grep -q ht2040_coex_disable "$CONF" 2>/dev/null && sed -i '/ht2040_coex_disable/d' "$CONF"

H=$(md5sum "$CONF" 2>/dev/null | cut -d' ' -f1)
if [ -n "$H" ] && [ "$H" != "$(cat $HASH 2>/dev/null)" ]; then
    echo "$H" > "$HASH" 2>/dev/null
    if pidof hostapd >/dev/null 2>&1; then
        killall hostapd 2>/dev/null
        sleep 1
    else
        ls /sys/class/net | grep -q wlan0 || insmod /usr/lib/modules/3.10.49/extra/wlan.ko 2>/dev/null
        sleep 3
    fi
    hostapd -B "$CONF" -P /var/run/hostapd.pid 2>/dev/null
    sleep 2
    brctl addif bridge0 wlan0 2>/dev/null
fi
exit 0
