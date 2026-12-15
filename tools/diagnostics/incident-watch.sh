#!/bin/sh
D=/cache/logs
sleep 90
while :; do
  up=$(cut -d" " -f1 /proc/uptime | cut -d. -f1)
  [ "$up" -lt 90 ] && { sleep 10; continue; }
  if dmesg 2>/dev/null | tail -n 15 | grep -qiE "kernel panic|oops|bug:|bark|fatal|hung task|soft lockup|rcu_sched|watchdog detected|subsys.*crash|modem.*crash"; then
    ts=$(date +%s)
    mkdir -p $D/incident-$ts
    dmesg > $D/incident-$ts/dmesg.full 2>/dev/null
    ps aux > $D/incident-$ts/ps.txt 2>/dev/null
    free > $D/incident-$ts/free.txt 2>/dev/null
    cat /proc/loadavg > $D/incident-$ts/load.txt 2>/dev/null
    cat /sys/class/power_supply/battery/uevent > $D/incident-$ts/batt.txt 2>/dev/null
    logread > $D/incident-$ts/syslog.txt 2>/dev/null
    sleep 45
  fi
  sleep 8
done
