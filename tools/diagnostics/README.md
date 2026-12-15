# Диагностический стек (опционально, ставится вручную на устройство)

Все пишут в /cache/logs (постоянная память, переживает ребут; ротация внутри).

| Файл | Назначение |
|---|---|
| flightrec.sh | минутный снимок: напряжение, %, ток, статус зарядки, load, RSRP → flight.csv |
| ca-hist.sh | минутный состав агрегации (число несущих, полосы, RSRP) → ca-history.csv |
| bootsnap.sh | @reboot: dmesg первой минуты → boot/ (PMIC-причина каждой загрузки) |
| incident-watch.sh | 8-сек сторож: при panic/crash-строках в dmesg сбрасывает пакет incident-*/ |

Cron-строки: `* * * * *` для flightrec/ca-hist, `@reboot` для bootsnap,
сторож запускается через `@reboot /usr/bin/incident-watch.sh` (nohup не нужен,
цикл внутри).
