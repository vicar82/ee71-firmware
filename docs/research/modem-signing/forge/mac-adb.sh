#!/bin/sh
# mac-adb: поднять ADB-интерфейс для связи с Mac (без переключения композиций!)
# Использование (на роутере): mac-adb   затем на маке: adb devices
cd /sys/class/android_usb/android0 || exit 1
echo 0 > enable
echo "ecm,mass_storage,ffs" > functions
echo 1 > enable
sleep 2
mkdir -p /dev/usb-ffs/adb
mount -t functionfs adb /dev/usb-ffs/adb 2>/dev/null
nohup /sbin/adbd >/dev/null 2>&1 </dev/null &
sleep 2
pidof adbd && echo "ADB поднят: adb devices на маке должен показать устройство"
