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

## Сессия 2026-12-21: кузница подтверждена на железе, 3G-энфорсмент не локализован

### Подтверждено прошивкой
- Образ со stub-подписью (256×0x00) + пересчитанными хэшами + F4-цепочкой ПРИНЯТ
  загрузчиком, модем работает (beeline LTE, инет ок). Откат: flash/images/NON-HLOS.ubi.
- Пайплайн: патч сегмента → пересчёт хэшей (slot0=sha256(ehdr+phdr), слот=sha256(seg))
  → b00=mdt[:0x454], b01=mdt[0x454:] → UBI (корень=image/, 42 файла, mkfs.ubifs
  -m 2048 -e 126976 -c 406 -x lzo; ubinize -m 2048 -p 131072 -s 2048; том vol_id=0,
  vol_size=51552256, autoresize) → fastboot flash modem.

### Новые факты о 3G-блоке (эмпирика)
- set sys_sel_pref (0x33) ОТ qnasvc-клиента ПОЛНОСТЬЮ игнорируется: любая маска
  (0x04/0x08/0x0c/0x10) → result=0x0, но pref остаётся 0x3f (даже k h10, валидный
  LTE-only). Т.е. валидатор не отвергает, а set от qnasvc — no-op.
- Применение k h08 в НЕзарегистрированном состоянии (@reboot до сети): result=0x0,
  эффекта нет → энфорсмент/игнор не зависит от регистрации.
- Фильтр RE «assign #0x3f + memh» = 761 функций (шум). Строки mode_pref в b20
  загружаются через imm (immext+assign ##addr), но НИ ОДНА функция во всех
  code-сегментах их не загружает → qmi_nas/cm логи идут через msg-id (QXDM-словарь),
  строковые якоря для RE недоступны. Полный скан декомпиляции 56674 функций на
  «mode_pref» = 0 хитов (переменные анонимны, строки не подставлены).
- Готовые скачанные материалы: qmi-bandlock/PROTOCOL.md (полный протокол QMI
  AF_IB + архитектура send tx-thread), ключи /tmp/qpsa_keys (в репо), zig 0.17.1
  (brew) для сборки клиентов.

### Нерешено (следующий заход)
- Локализация энфорсера mode_pref (policyman pref_update / SDSS). Пути:
  а) fuzz-патч по 761 кандидату (патч→прошивка~4 мин) — дорого, но железо — оракул;
  б) поиск записи 0x3f в mcfg-таблицах b12 по сигнатуре (записи 0x1aac/0x1aad
     band; для mode_pref искать payload 0x3f u16 рядом с mcfg-идентификатором);
  в) trace QMI-обработчика 0x33 через таблицу msg-handlers в b24/b13.

### LTE bands (пользовательская задача, след. этап)
- Разблокировка ВСЕХ band чипа: правка band-оверрайдов mcfg в modem.b12
  (записи 0x1aac/0x1aad, стоковая маска B1/B3/B7/B20) + хэши + прошивка.
  Подпись решена → задача стала инженерной, без глубокого RE.

## Сессия 2026-12-21 (утро): LTE bands — NV lte_bandpref ДЕКОРАТИВЕН

### Эксперимент (efs2 по USB-DIAG, композиция 9084)
- NV /nv/item_files/modem/mmode/lte_bandpref сток = 45 00 08 00 (B1/B3/B7/B20).
- Записана маска B3-only (04 00 00 00 00 00 00 00), read-back ок.
- Кэмпинг НЕ изменился: $QCRSRP earfcn 525 (B1!) + 1301 (B3), CA B1+B3 активно.
- ВЫВОД: lte_bandpref NV не управляет кэмпингом (подтверждено эмпирически, согласуется
  с PROTOCOL.md «ДЕКОРАТИВЕН»). NV возвращён в сток (45 00 08 00).
- AT$QCBANDPREF — запись не принимается (legacy bandpref для BC, не LTE; «46.Any» —
  перечисление, не команда разблокировки).

### Где реальный band-набор (гипотезы, требуют RE)
1. RF band config (rflte_bc_config) — RF-драйвер строит список bands при старте из
   NV rfnv (калибровки) +/или compiled tables. Строки rflte_* в образе: rflte_core_txpl,
   rflte_dm_rx (asdiv), rfcommon_nv. RFNV дамп: /Users/stacks/Documents/project/kimi/ee71/rfnv
   (862 числовых файла; карта id→band не разобрана).
2. mcfg-записи b13 @0xc259ea02/0xc259e982/0xc259ea12 (маски 0x44/0x44/0x45 = B3+B7 /
   B3+B7 / B1+B3+B7, runtime-указатели в нули до загрузки) — кандидаты на band config
   (совпадение с B3/B7/B1 косвенное, B20 нет). НЕ патчить вслепую без понимания.
3. prune_ca_combos / CA combo tables (00028874) — влияют на CA, не на первичный кэмпинг.

### Следующий заход (LTE bands)
- RE rfcommon_nv / rflte band-config: найти таблицу {band → nv_container_id} в b09/b16
  (искать строки "rflte" + структуру с count=4 и band enum 1,3,7,20).
- Затем: расширить таблицу до нужных band (B8/B28/B38/B40) или пропатчить NV-container
  маску; проверить кэмпинг на B38/B40 (Beeline Москва TDD 2.6/2.3).
- Ограничение железа: FE/антенны EE71 заточены под B1/B3/B7/B20 — прочие bands
  могут работать со слабым сигналом или не работать вовсе; B38/B40 — кандидаты.

## Сессия 2026-12-21 (день): fuzz-патч b13 — ОТРИЦАТЕЛЬНЫЙ результат

### Что сделано
- Пропатчены 4 band-записи в b13 (0xc259e900/0xc259e988/0xc259ea10/0xc259ea98):
  маски 0x44/0x45 → 0x080880c5 (добавлены B8/B20/B28). Кузница: пересчёт хэшей,
  stub-подпись, UBI. Прошивка ПРИНЯТА, модем работает (LTE B1+B3 CA).
- Результат: кэмпинг НЕ изменился (всё ещё B1+B3, новых band нет). Записи 0x44/0x45
  — НЕ band-lock; по набору (B3+B7, B1+B3+B7) это похоже на CA-combo таблицу.
- Побочно: модем с патченными CA-записями работает стабильно (CA B1+B3 активен).

### Выводы о band-set
- lte_bandpref NV — декоративен (подтверждено 2 способами).
- b13-записи 0x44/0x45 — CA combos, не band config.
- Реальный band-set чипа в RF-слое: rfnv дамп (862 item'ов, 16 групп; карта
  id→band не разобрана) + скомпилированный RF card config (rflte/rfcommon_nv).
- Одиночный NV 0x21004 = 01 00 e1 00 — не band config.

### Реалистичная оценка «все band чипа»
- MDM9640 умеет B38/B40 и др., но:
  1. RF-калибровки (rfnv) EE71 — только под B1/B3/B7/B20 (FE антенный UK);
  2. добавление band требует band-set entry + калибровочных данных (можно
     попробовать generic/чужой rfnv — рискованно, TX может работать плохо);
  3. антенные фильтры под B38/B40 — неизвестно, насколько пригодны.
- Следующий заход: RE rfcommon_nv/rflte таблицы NV-id→band (Ghidra, строки b20
  через GP-адресацию) + определить, есть ли NV-container маска band-set.

## Сессия 2026-12-21 (3G): обработчик 0x33 разобран — валидация в QuRT-слое

### Найдено (Ghidra, ModemRE)
- Таблица NAS cmd-handlers: b13 @0xc25f2c38, записи {handler_ptr(b09), msg_id, rodata_ptr(b12)}
  по 12 байт. SET Sys Sel Pref = msg **0x33** → handler **FUN_c14863bc** (@c14863bc, b09;
  в таблице он последний, за ним нули). GET 0x34 → FUN_c146129c.
- nas_set_syspref_handler (FUN_c14863bc): decode TLV → FUN_c147fd3c (парсер в буфер 0x600),
  apply → **FUN_c147fc48**. Она вызывает **thunk_EXT_FUN_d033d6a8(param_7, 0x40000024,
  buf, &resp)** — RPC с control-id 0x40000024. Отказ = **0x51** (QMI error path).
- **0xd033d6a8 — вне всех LOAD-сегментов модема** (не b02-b27, не MBA 0x04417000) → вызов
  в QuRT kernel/сервис. Валидация «LTE must be present» живёт ТАМ, недосягаемо для патча
  через образ modem. Return codes по пути: 0xf, 0x29, 0x5a, 0x51.
- fuzz .data (5 сайтов 0x3f→0x08 в b13/b10) — pref не изменился: 0x3f не берётся
  из этих мест (живёт в CM/QuRT-структуре). Патчи безвредны (модем работает).

### Вывод по 3G
- Все обычные рычаги исчерпаны: AP (core_app), NV (EFS полностью разведён), QMI-доступ
  (qnasvc set = no-op), образ модема (handler разобран, валидация за границей сегментов).
- Оставшиеся идеи: (1) fuzz CM-слоя (1056 кандидатов с imm 0x51 — дорого);
  (2) SDSS-скрипты (ssscr_*_mode_pref_* в b12, rodata доступен) — System Selection
  Scripts определяют поведение выбора сети, потенциально можно переключить приоритет;
  (3) патч band_conf через RE rfcommon_nv (та же GP-стена).

### Статус роутера
- Прошит образ: live (v2-фильтр) + fuzz-патчи b13 (CA-combo masks c5 80 08 08, безвредны)
  + fuzz 0x3f→0x08 (b13/b10, безвредны). LTE B1+B3 CA работает. Все фиксации в git.

## Сессия 2026-12-21 (вечер): 3G — ПУТЬ ИСЧЕРПАН, вердикт

### Патч проверки прав в handler 0x33 (НЕ сработал)
- Точка: nas_set_syspref_handler (FUN_c14863bc) @0xc1486554: `cmp.eq P0,R0,R3 ;
  jump.if(!P0.new):t 0xc14865bc` — проверка прав (iVar7==iVar10 из таблиц доступа
  DAT_c25f3670/DAT_c25f3418). Патч: байт 0xe3→0xe0 (Rt R3→R0) = cmp всегда истина.
- Прошито, md5 b09 совпадает (d1a5df25), модем работает. Результат: SetNetworkSettings
  mode=2 → всё ещё 040701. Значит core_app-запрос идёт по apply-ветке (iStack_20==0),
  и отказ 0x51 возвращает RPC-слой (thunk_EXT_FUN_d033d6a8, control 0x40000024).
- 0xd033d6a8 вне всех LOAD-сегментов и MBA → QuRT/TCM-область, патчуемого образа нет.

### Вердикт по 3G/USSD
Исчерпаны ВСЕ рычаги:
1. AP-слой: core_app (валидатор/патчи) — отказ ниже.
2. QMI от test-клиента (qnasvc): no-op (result=0, pref не меняется).
3. NV/EFS: полная разведка — политики нет.
4. Образ модема: handler 0x33 разобран до RPC-границы; валидация в QuRT/TCM (0xd0xxxxxx),
   недосягаемо для патча.
5. SDSS-скрипты: dispatch по enum, связь имя→скрипт только через debug-массивы;
   скрипты выполняются ПОСЛЕ установки pref, не влияют на валидатор.
Единственный теоретический путь: RE QuRT-образа (если он грузится отдельно и доступен
для модификации — не подтверждено) или fuzz 1056 CM-кандидатов (недели).

### Рекомендация
Тему 3G/USSD закрыть как технически нереализуемую на текущем уровне доступа.
Стоимость дальнейших попыток (недели fuzz без гарантии) не оправдывает ценность
(3G в РФ выключается операторами; USSD редко нужен).

## 2026-12-21: ue_usage_setting -> 00 (voice-centric)
- Было 01 (data-centric), записано 00 через efs2, read-back ок.
- После перезагрузки: сеть работает как прежде (LTE B1+B3 CA, CEREG 0,1, beeline,
  интернет ок). Видимых изменений для data-only режима нет — ожидаемо: параметр
  влияет на attach-сигнализацию (combined EPS+IMSI attach через SGs) и декларацию
  voice-domain-preference, что для MiFi нейтрально.
- Оставлено 00: штатнее для устройства с SIM-телефонией, потенциально лучше
  совместимость в некоторых сетях/роуминге. Откат: efs2 push 01 обратно.

## 2026-12-21 (вечер): LTE bands — дешёвые динамические эксперименты исчерпаны

### Что проверено
- lte_bandpref_extn_65_256 (24B) — все нули, не band-set.
- rfnv дамп (862 файла, 16 групп): квадруплеты одинакового размера (0x25004-07,
  0x25044-47, 0x25116-19, 0x27508-11) — идентичные копии (4 RF paths/instances),
  НЕ per-band данные. Кластеры похожих файлов (size=131: 0x27157-59, 0x27473-82) —
  калибровочные константы без явного band-id поля.
- Шаги id во всех группах = 1 (плотные), равномерных band-блоков нет.

### Вердикт по LTE bands
band-set чипа зашит в КОДЕ RF-драйвера (compiled RF card config), а не в NV.
rfnv содержит только калибровки для сконфигурированных band (B1/B3/B7/B20).
Добавление новых band требовало бы: RE RF-драйвера с runtime-отладкой (Q6, нет
JTAG/GDB) + калибровки для новых band (источника нет) + рабочие фильтры FE
(сомнительно). Задача закрыта как нерентабельная.

### Итоговое состояние роутера
- LTE B1/B3/B7/B20, CA B1+B3 стабилен, интернет/Wi-Fi/USB-ECM ок.
- ue_usage_setting=00, usb-comp-fix в cron, стоковый core_app.

## 2026-12-21: 3CC при Cat 7 — наблюдение

Факт: при NV cat7 реально агрегируются 3 несущих DL (PCC B3 + SCC B7 + SCC B1,
beeline). Cat 7 по 3GPP = max 2 CC, но реальное число CC определяет сеть по
CA-combo таблицам модема; скорость обрезается до cat7-лимита (300 Мбит/с).

Кандидаты-причины:
1. Вчерашний fuzz-патч b13 (0x44/0x45 → 0x080880c5; стоковая 0x45 = B1+B3+B7 —
   сама по себе 3-band запись) — снял ограничение комбо.
2. Сеть стала выдавать 3CC в этой точке (раньше не давала).

Решение пользователя: ОСТАВИТЬ, наблюдать за стабильностью (краши 3CA прошлых
эпох были на cat12 с полными таблицами; при cat7 нагрузка ниже). Если появятся
ребуты — откатить fuzz-патч b13 (4 записи, см. коммит 2bef7af7-эпоху).

Текущий прошитый образ содержит: fuzz-патч b13 (band/combo c5 80 08 08) +
fuzz 0x3f→0x08 (b13/b10) + патч cmp R3→R0 в handler 0x33 (b09) — все
зафиксированы, откат: flash/images/NON-HLOS.ubi (сток) + повторная сборка.

## 2026-12-24 (вечер): MW70 — донор с работающим 3G (ТОТ ЖЕ ЧИП MDM9640)

Alcatel MW70 (Download.img разобран): чип **MDM9640** (те же строки загрузчика),
cust_model_name в efs.mbn = **"4GEE_WiFi_"** — тоже EE-устройство! 3G (UMTS 900/2100)
у MW70 работает штатно. Тот же QuRT RPC 0x40000024 присутствует (b05=37 ссылок),
policyman_phone_events/pref_update на месте (b20), ssscr в b12 (481).
ВЫВОД: «LTE must be present» — модельная конфигурация (mcfg), НЕ аппаратное
ограничение чипа и НЕ политика оператора EE. ПУТЬ: перенос 3G-разрешающих
mcfg-записей MW70 → EE71 (b12/b13 патч + подпись F4). Осторожно: RF-наборы
моделей различаются — переносить ТОЛЬКО mode_pref/3G-записи, не band'и.
Донор: ~/ee71/mw70-donor/modem-image/ (извлечён из mdm9640-sysfs.ubi том «modem»).
