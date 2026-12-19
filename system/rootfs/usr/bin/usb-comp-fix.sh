#!/bin/sh
# usb-comp-fix.sh — авто-восстановление USB-композиции (2026-12-20)
# После перезагрузки android_usb стартует с functions=mass_storage-only,
# JRD auto-switch к ECM не всегда отрабатывает. Видим это состояние —
# применяем штатную ecm,mass_storage композицию 1BBB:0908.
# Идемпотентно: трогает ТОЛЬКО состояние mass_storage-only.
CUR=$(cat /sys/class/android_usb/android0/functions 2>/dev/null)
if [ "$CUR" = "mass_storage" ]; then
  cd /sys/class/android_usb/android0
  echo 0 > enable 2>/dev/null
  echo 1BBB > idVendor
  echo 0908 > idProduct
  echo ecm,mass_storage > functions
  echo 1 > enable
  logger -t usb-bridge "auto-fixed composition: ecm,mass_storage (1BBB:0908)"
fi
exit 0
