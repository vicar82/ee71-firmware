#!/bin/sh
# Снимок dmesg сразу после загрузки: PMIC-причина ребута + краш-строки живут
# только в первых секундах boot-лога и затираются спамом за ~2 часа.
D=/cache/logs
mkdir -p $D/boot
sleep 45
dmesg > $D/boot/boot-$(date +%s).log 2>/dev/null
ls -1t $D/boot/boot-*.log 2>/dev/null | tail -n +7 | xargs rm -f 2>/dev/null
exit 0
