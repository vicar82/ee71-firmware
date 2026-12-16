# Гипотеза core_app + протокол решающего теста

## Найдено статически (core_app, /usr/oem/core_app, 3.0 МБ, ARM Thumb PIE)

- Строки `040701`/`040702` — ТОЛЬКО в core_app (не в webs) → валидация
  SetNetworkSettings (отказ «3G only», ошибка 040701) — код core_app.
- `Invalid network mode : return false` + `nas_nw_mode:%d nas_mode_pref_mapping_tbl[%d]:%d`
  + `jrd_nw_convert_to_nas_mode_pref` — в core_app есть конвертер UI-режима
  в NAS mode_pref с таблицей маппинга.
- `jrd_qmi_nas_get_nw_sys_sel_pref` / `jrd_qmi_nas_set_nw_sys_sel_pref` — core_app
  умеет читать/писать sys_sel_pref напрямую через QMI.
- Оговорки: строка `jrd_qmi_nas_set_nw_sys_sel_pref` не имеет xref'ов в бинарнике
  (dead debug string / инлайн); таблица маппинга не найдена паттернами
  (0xffffffff+0x10 / auto+0x10) — либо в .text как immediate, либо формат иной.
  Строгий статический вывод о моменте реассерта не сделан.

## Решающий тест (живой роутер, ~5 мин, откат за минуту)

1. `killall core_app` (webs перезапустит при необходимости — для теста не мешает:
   вебморда может временно глючить, SSH/AT не затронуты).
2. CFUN-данс: `AT+CFUN=0` → наш QMI `s h0` (пустой LTE band pref) → `AT+CFUN=1`.
3. Наблюдать `AT+COPS?` 20–40 с:
   - **act 0/2 (GSM/UTRAN)** → ГИПОТЕЗА ПОДТВЕРЖДЕНА: реассерт делал core_app.
     Фикс: патч core_app (не подписан!) либо отключение его sys_sel-логики.
   - **act 7 (LTE)** → реассерт живёт глубже (modem self/mcfg на старте) —
     тогда путь через подписанный модем (см. PLAN.md, тестовые ключи).
4. `reboot` — всё возвращается (core_app перезапустится, конфиг из NV).

## Если подтвердится — план фикса

1. Найти в core_app место вызова set_nw_sys_sel_pref (динамически: логировать
   через подмену .so / ltrace нет — проще: патчить вызов на NOP с контрольными
   точками, бинарный поиск по функциям).
2. Либо перенаправить источник его band/mode-конфига (если читает файл —
   подменить файл).
3. Альтернатива без патча: ранний cron-хук, переприменяющий НАШ конфиг ПОСЛЕ
   core_app (гонка по времени, хрупко — запасной вариант).

## Замечание про webs

webs не содержит 040701 → валидация не в вебсервере; webs лишь маршрутизирует
(json_req_config_file: SetNetworkSettings → module 6, act 0).
