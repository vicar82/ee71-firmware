# Инструментарий RE (восстановление окружения)

1. Ghidra 12.2 (PUBLIC, 20261016) из релизов NSA на GitHub. Требует **JDK 25**
   (Temurin 25; jdk-17 из проекта НЕ подходит). Содержит официальный модуль
   процессора **Hexagon** — сторонние плагины не нужны.
2. Проект: /tmp/ghidra-work/ModemRE (не в git — пересоздаётся скриптом).
   Сегменты грузятся LoadModemSegments.java (24 блока по карте SEGMENTS.md,
   язык Hexagon:LE:32:default).
3. Headless:
   support/analyzeHeadless /tmp/ghidra-work ModemRE \
     -import <любой файл> -processor Hexagon:LE:32:default \
     -scriptPath docs/research/modem-signing/ghidra -postScript LoadModemSegments.java
   затем полный анализ:
   support/analyzeHeadless /tmp/ghidra-work ModemRE -process modem.b21
   (имя программы = имя первого импортированного файла)
4. Якоря: dsatcmdp.c @0xc1d492ac (b12); mcfg-таблицы SW_DEFAULT в b13
   (0xc2388000+); zlib-пул строк b16 распакован (/tmp/modem_b16.dec) — там
   LTE RRC/ML1-ассерты (3CA-кандидаты).
