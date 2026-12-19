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

## ВЕРДИКТ ТЕСТА (2026-12-16): ГИПОТЕЗА ОПРОВЕРГНУТА

Выполнено: killall core_app (мёртв, pid не возвращался) → CFUN=0 → QMI
`s h0000000000000000` (rc=0) → CFUN=1 → модем снова зарегистрировался на
**act 7 (LTE)**, CSQ 24. БЕЗ core_app реассерт сохранился → источник — внутри
модема (его собственный конфиг-конвейер: mcfg-at-boot / NAS NV-seed / QMI-shim
пишет вникуда). Единственный оставшийся рычаг — подписанный модемный образ
(тестовые ключи QPSA F4, см. FINDING.md).

Смежные находки теста:
- `busybox reboot` без -f НЕ перезагружает (блокировщик неизвестен) — только
  `busybox reboot -f`. Обёртка /sbin/reboot переписана на `exec busybox reboot -f`.
- Восстановление полной маски (s hffff...) после теста: COPS акт 7, сеть жива.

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

## Дополнение 2026-12-19 (Ghidra-проект /tmp/ghidra-coreapp)
- Вердикт железа: 3G ПОДДЕРЖИВАЕТСЯ (спеки EE71: UMTS 900/1800/2100 DC-HSPA+, живые
  WCDMA NV wl1_srch_rsb_cal и др., rfwcdma_msm+WTR4905 в образе). Софт-лок подтверждён.
- 40701=0x9EFD: константа в core_app, таблица ошибок VA 0x2ddc04 (запись: ptr msg, code,
  code, ptr "040701"); FUN_0008580c = конструктор ответа (итерирует 8 записей).
- Имена в rodata: jrd_qmi_nas_set_nw_sys_sel_pref @0x273424, jrd_nw_set_nw_sys_sel_pref_ext,
  jrd_get/set_nw_sys_sel_pref, fmt "p_jrd_nw_sys_para_s->nw_type: %d" @0x28a1d4.
- Xref на имена найден только в FUN_0005bb00 (4KB, без проверок) — основной обработчик,
  вероятно, инлайнен/табличный доступ; локализация требует следующего захода.
- Следующий шаг: декомпиляция кластера вокруг FUN_0005bb00 + поиск cmp с масками
  QMI mode_pref (WCDMA=0x02, GSM=0x01, LTE=0x0C) в соседних функциях.

## Сессия 2026-12-19: локализация 40701 + доказательство модемного энфорсмента

### Цепочка обработки SetNetworkSettings (локализована полностью)
webs маршрутизирует в core_app (module 6, act 0) → **FUN_00145014** (парсит TLV
0x23=nw_type / 0x24=nw_sel_mode / 0x25=band_conf из message) → **FUN_0016cd08**
(конвертер; старт с uVar10=0x9efd, сброс в 0 только при полном успехе) →
**FUN_00154f38** (ВАЛИДАТОР пары nw_type/band_conf) → **FUN_0014ca38**
(построитель TLV + **FUN_0005bb00** = jrd_qmi_nas_set_nw_sys_sel_pref, NAS 0x33).
Записи 0x9efd в бинарнике — ровно 3 (поиск MOVW #0x9EFD): FUN_00145014 (парсинг),
FUN_00145958 (сосед), FUN_0016cd08 (умолчание). Валидатор FUN_00154f38:
switch(nw_type): 1→band_conf∈[1..5]; 2→{6,7,8,9,26,27}; 3→{10..18,28,29,30};
6→{1..9,26,27}; 0→{0}; 4/5→отказ; band_conf=0xff→разрешено всегда.

### Живые тесты
- SetNetworkSettings{NetworkMode:2} → 040701 (NetworkBand присылается 0 — пара
  (2,0) не входит в разрешённые валидатором → отказ). {NetworkMode:3} → успех
  (webs шлёт band_conf=0xff для 4G → early-allow).
- Патч core_app: FUN_00154f38 → `MOV r0,#1; BX lr` (файл.офф 0x144f38, 8 байт,
  бэкап /usr/oem/core_app.bak-3g). **040701 остался** → валидатор не единственный
  фильтр; для mode=2 отказ происходит раньше/иначе (вероятно, ветка «все три
  FUN_0003eb5c != 0» — webs шлёт другой act/формат для 2). НЕ ИССЛЕДОВАНО до конца.
- **QMI NAS 0x33 напрямую (qnasvc `k h08`, WCDMA-only) → result=0x0** — модем
  ПРИНИМАЕТ mode_pref=0x08 даже зарегистрированным! Но GET через 6 с → снова 0x3f.
  Повтор без core_app (killall) → тот же сброс. CFUN=0 → k h08 → CFUN=1 → после
  загрузки mode_pref=0x3f, регистрация LTE (COPS act=7). **Энфорсмент живёт
  внутри модема, не в core_app.** Согласуется с тестом от 2026-12-16.
- Кандидаты внутри модема (строки образа): `policyman_phone_events.c: pref_update:
  mode_pref %d->%d` (policy engine переписывает pref при phone events);
  `oem_restore_setting.c` (jrdcfg backup/restore NV_PREF_MODE_I / NV_NET_SEL_MODE_PREF_I).
  Пути /jrdcfg/* в EFS не читаются (nvread через /dev/diag: write errno=5 — порту
  мешают DCI-клиенты; инструмент требует доработки или USB-DIAG с хоста).

### Вывод
3G-лок двухслойный: (1) AP-слой — валидатор 040701 (частично пропатчен, для
mode=2 есть ещё одна точка отказа в core_app); (2) модемный слой — policyman/
oem_restore_setting возвращает mode_pref=0x3f. Победа возможна только правкой
образа модема (тестовые ключи QPSA F4, см. FINDING.md) или рабочим NV-write
в policyman-конфиг (путь не найден: policyman-строк в образе без /nv-путей).

### Следующий заход (при желании)
- Точка отказа mode=2 после патча валидатора: логировать FUN_00145014-ветку
  (все-TLV-failed) — временно пропатчить else-ветку на return 0 и повторить
  mode=2: если «успех» — отказ был в парсинге; тогда смотреть, какой act шлёт webs.
- nvread: errno=5 на write(/dev/diag) — ядро msm 3.10 diagchar: разобрать формат
  (возможно, нужен регистрационный пакет/апплет прежде EFS), либо пользователю
  подключить USB и работать ee71-efs2.py с хоста.

## Сессия 2026-12-20: изоляция 040701 + матрица mode_pref — «LTE must be present»

### Диагностический метод
- Включение лога core_app: `echo 0 > /jrd-resource/bin/log_level` (читается
  jrd_get_log_level_from_file из /jrd-resource/bin/log_level), затем ручной запуск
  `/usr/oem/core_app > /tmp/ca2.log 2>&1 &` — весь jrd-трассировочный вывод с
  параметрами идёт в stdout (msg_sprintf дублирует в smem, но printf — в консоль).

### Результат лога для SetNetworkSettings{mode:2}
```
yoigo conn flag:0                      ← флаг выкл, ветка yoigo не активна
get paramter, nw_type ret(0), nw_sel_mode ret(0), band_conf ret(-1)
jrd_set_nw_sys_sel_pref nw_mode(2) sel_mode(0)
jrd_qmi_nas_set_nw_sys_sel_pref(248) set nw system sel pref failed
jrd_nw_set_nw_sys_sel_pref(3966) set json_nw_mode(2), nw_sel_mode(0) fail
```
Т.е. цепочка ДОХОДИТ до QMI-отправки (FUN_0005bb00), и модем ВОЗВРАЩАЕТ ОШИБКУ
QMI. 040701 ставится default-веткой FUN_0016cd08 (uVar10=0x9efd при !=0 из
FUN_0014ca38). Патч 0x16cdc8→0 маскирует отказ (вебморда показывает фейковый
success) — использовать ТОЛЬКО для диагностики.

### Честная матрица mode_pref (v3 = валидатор always-allow + NOP двух лишних
### valid-флагов в FUN_0014ca38, default-ветка НЕ тронута; success = реальный)
| mode | маска | результат |
|------|-------|-----------|
| 0 auto | 0x3f | OK |
| 1 2G | 0x04 | 040701 |
| 2 3G | 0x08 | 040701 |
| 3 4G | 0x10 | OK |
| 4 | 0x14 | OK |
| 5 LTE+WCDMA | 0x18 | OK |
| 6 GSM+WCDMA | 0x0c | 040701 |
| 8 | 0x13 | OK |

**Вывод: модем отвергает ЛЮБОЙ mode_pref без бита LTE (0x10)** — встроенная
политика «LTE must be present» (policyman/UE-usage на уровне QMI-валидации).
Отдельно: энфорсмент-сброс мгновенный (<1 с) — даже принятые маски (result=0x0)
немедленно читаются обратно как 0x3f. Голый k h08 через qnasvc даёт result=0x0,
но GET сразу показывает 0x3f — ранее «успешные» применения были иллюзией.

### USSD в LTE
AT+CUSD=1,"*100#" → +CME ERROR: no network service — CS-домена нет, IMS-USSD
не поддерживается. Фолбэк-режим 0x18 не помогает: сброс в 0x3f мгновенный.

### Текущее состояние
- Роутер на СТОКОВОМ core_app (восстановлен из /usr/oem/core_app.bak-3g, md5
  d024dd00…). log_level-файл удалён.
- Пропатченные бинарники сохранены локально: /tmp/core_app_v2 (валидатор+default0
  +2 NOP), /tmp/core_app_v3 (валидатор+2 NOP), /tmp/core_app_patched (валидатор),
  /tmp/core_app_debug3 (3 сайта 0x9efd→0), /tmp/core_app_dbg_B (валидатор+default0).

### Следующий заход (перед правкой образа!)
1. **EFS-доступ**: nvread через /dev/diag НЕ работает (write errno=5 на всех
   форматах; ядро msm 3.10 diagchar требует, видимо, ioctl-регистрации) — чинить
   nvread (RE diagchar) ИЛИ проще: подключить роутер USB к Mac и работать
   ee71-efs2.py с хоста.
2. Через EFS прочитать /policyman/* (policy XML) и /nv/item_files/modem/mmode/* —
   если политика «LTE must be present» живёт там, правка конфига решает задачу
   БЕЗ пересборки образа модема. Это главная надежда.
3. Если policy в образе — тогда эпоха QPSA F4 (FINDING.md).

## Сессия 2026-12-20 (вечер): EFS-разведка через USB-DIAG

### Доступ
`/sbin/usb_composition <ID>` переключает USB-композицию на лету (Wi-Fi при этом
падает до перезагрузки — вернуть: вытащить батарею). 9084 = diag,qdss,adb,rmnet
(вид 0x05C6:9084, DIAG=intf0 bulk, ADB=intf3 sub 0x42). 9063 = rndis_qc:ecm_qc,
9057 = diag,qdss,ffs,rmnet. Доступ с macOS: `pip install pyusb` (venv), adb shell
с root через ffs-интерфейс (brew adb), ee71-efs2.py — работает (usb:xxxx if0).

### Что прочитано из EFS (ИТОГ: политика НЕ в EFS)
- /nv/item_files/modem/mmode: lte_bandpref(45 00 08 00… = B1/B3/B7/B20),
  lte_bandpref_extn_65_256, mmode_1xsxlte_optimization, rpm_sys_time, sd/,
  sms_only=01, **ue_usage_setting=01 (data-centric!)**.
- /nv/item_files/modem/nas: pm_chg_plmn_rat=ffffffff (ПУСТО — policyman не
  принудил PLMN/RAT!), mm_rplmn_type=03, rplmn=ffffff, roam-статусы.
- /policyman, /nv/item_files/policyman, /nv/item_files/modem/mmode/qmi_nas,
  /jrdcfg/restore — ОТСУТСТВУЮТ или пусты.
- Числовые NV 70216/70217/70218 — не существуют в EFS.
- /nv/item_files/modem/lte/common: только lte_category + lte_fc_macul_target_rates.

### Ключевой факт
AT^SYSCONFIG? читается: `2,0,1,2` — NV mode_pref УЖЕ = 2 (WCDMA-only, остаток
старых экспериментов), а модем работает в LTE. Запись AT^SYSCONFIG=2,… → ERROR,
=13 → +CME ERROR: operation not allowed. Т.е. NAS игнорирует NV mode_pref=2,
а runtime-запись блокируется — «LTE must be present» захардкожен в коде модема
(или в mcfg-конфиге оператора EE внутри образа; в MCFG-инвентаре mode_pref не
находился, но policyman-policy в образе не искали).

### Вывод
Единственный путь к 3G/USSD: правка образа модема. Инфраструктура готова:
ModemRE (105K функций, Hexagon), mbn_repack2.py, forge, тестовые ключи QPSA F4
(FINDING.md). Точки для RE: валидация mode_pref в NAS (отвергает маски без
0x10), policyman pref_update, возможно mcfg SW_DEFAULT policy-таблицы.

### Побочная находка (ценная!)
ue_usage_setting = 01 (data-centric). Стоково на EE71 он должен быть 00
(voice-centric) — data-centric может быть причиной части странностей
(например, отсутствия эпохой CSFB-поведения). ПРОВЕРИТЬ: выставить 00 и
наблюдать сеть/поведение. Не трогать вместе с 3G-экспериментами.
