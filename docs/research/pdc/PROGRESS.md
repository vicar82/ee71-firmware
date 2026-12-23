# QMI PDC — разведка 2026-12-22

## Инструмент
pdcsvc.so — LD_PRELOAD-клиент PDC (аналог qnasvc). Сборка:
zig cc -target arm-linux-musleabi -shared -nostdlib -fPIC -O1 -o pdcsvc.so pdcsvc.c \
  -L. -l:libqmi_cci.so.1 -l:libqmiservices.so.1 -Wl,--allow-shlib-undefined \
  -Wl,-z,norelro -Wl,-z,lazy ; затем e_flags &= ~0x200 @36.
Запуск: printf 'КОМАНДА\n' > /tmp/qnasvc.cmd; LD_PRELOAD=/tmp/pdcsvc.so timeout 20 qmi_test_service_clnt_test_0000 </dev/null

## Результаты (живой роутер)
- PDC-сервис СУЩЕСТВУЕТ: svc_list num=1, init rc=0.
- msg 0x1E (supported msgs): -41 (не поддержан).
- Fuzz 0x20-0x40: -43 (нет в таблице) на 0x21 и 0x2D-0x40; **-17 на 0x20,0x22-0x2C**
  (есть в таблице, но валидация отвергла 4-байтный payload).
- С ПУСТЫМ запросом (req_len=0) rc=0 на ВСЕХ: 0x22,0x24,0x25,0x26,0x27,0x28,0x29,
  0x2a,0x2b,0x2c. Полный рабочий набор PDC (кроме 0x21).
- LIST_CONFIGS (0x24): ответ все нули → **загруженных конфигов нет** (действует
  compiled default + mcfg).
- GET_SELECTED (0x22) и GET_DEFAULT_INFO (0x29): `01 00 00 00 11 00 00 00` + нули —
  требует декодировки (вероятно result=1/config_id пустой/len=0x11?).

## Вывод
Штатный канал PDC открыт и функционирует. Загрузка кастомного policy
(LOAD_CONFIG 0x25 + ACTIVATE 0x2B) теоретически возможна БЕЗ переподписи.
Следующий шаг: разобрать формат pdc_load_config_req (config_type + config_file
blob в формате MCFG policy XML) и декодировать resp-структуры pdc_v01.

---

## Сессия 2 (2026-12-22, офлайн-фаза): IDL раскодирован, формат MCFG изучен, blob собран

### Декодирование resp-загадки
Распарсен `pdc_qmi_idl_service_object_v01` из libqmiservices.so.1 парсером
`parse_pdc.py` (QMI IDL v6, раскладки из qmi_idl_lib_internal.h + encdec/qmi_idl_lib.c,
hades2013/qmi-framework). Все std-resp = `{enum2 result @0, enum2 error @4}` →
`01 00 00 00 11 00 00 00` = **result=1 FAILURE, error=0x11 (INVALID_TX_ID)** —
пустые req отклонялись сервисом (нет mandatory TLV), это не «пустые данные».
LIST (0x24) с пустым req = SUCCESS (все TLV optional) → конфигов действительно нет.

### Карта сообщений (vendor id → семантика по форме, публичный pdc v01 сдвинут)
- REQ: 0x1e supported-msgs (пуст), 0x1f supported-fields {u16}, 0x20 {u8 opt} = ind-register,
  0x22 {type mand, u32×2 opt} = GET_SELECTED, 0x23 {agg{type,id[124]}, u32×2},
  0x24 {u32×2 opt} = LIST, 0x25 {type, id_len opt, id[124] opt} = SET/ACT-кандидат,
  **0x26 = LOAD_CONFIG** (agg{type, id[124], file_len, file[32768]}, max_wire=32920),
  0x27 {type, u32×4 opt}, 0x28 {agg{type,id[124]}, u32 opt} = GET_CONFIG_INFO,
  0x29/0x2a {type, u32 opt}, 0x2b {type, u32×2 opt}, 0x2c {type, id[124], u32, u16[255]}.
- RESP: почти все = result/error only; 0x26 resp + opt bool@9.
- IND: 0x21 {type,id[124]} = config-change, 0x24 list-answer (agg[25]), 0x2c {…,file[32k]}.

### Формат MCFG (sbaresearch/mbn-mcfg-tools, FORMAT.md + mcfg.py)
Header: "MCFG", fmt u16, ctype u16 (0=hw,1=sw), nitems u32, carrier u16, res u16,
**version_id u16 = 4995 обязателен**, ver_sz u16, version. Item: `<IBBH` hdr;
NV(type1): nv_id u16 + clen u16 + data; FILE(type2/4): magic1=1,fnlen,path,magic2=2,clen,data.
Trailer: `<IHHH`(len,10,res,0xA1)+clen+"MCFG_TRL"+items+pad4; items op: 0 start{0001},
1/5 version, 2 mcc/mnc, 3 operator, 4 iccids, **checksum(8) в реальных конфигах НЕТ**.
PDC config_file = сырые байты MCFG-сегмента (magic→trailer).

### Дифф операторских конфигов (testmbns/*.mbn)
EE (lg_k10/g4s_eu_ee): **NV 0x000a DigitalAnalogModePreference = 00 04 00** (attr 0x29),
ue_usage=00, voice_domain=03, supp_ss_domain=02, sms_domain=01.
H3G и др.: 0x0a = `07 00 1f 00` (0x1f = все режимы) или `06 00 0d 00`.
→ дифф «LTE must be present» = NV 0x0a значение 4 у EE.

### Собрано
- `build_custom_mcfg.py` → /tmp/pdc_cfg.bin (112 Б): header(fmt3, sw, ver 03 22 01 77,
  ver_id 4995) + NV 0x0a = `07 00 1f 00` + трейлер клон EE (version1/2 пропатчены).
- pdcsvc.c: новые команды `i`(indreg 0x20) `g`(get_selected 0x22) `l`(list 0x24)
  `L`(load 0x26 из /tmp/pdc_cfg.bin) `a/b/c/e`(activate-кандидаты 0x25/0x2b/0x2a/0x29).
  Собрано /tmp/qmi-libs/pdcsvc.so (e_flags очищены).

### Следующий шаг (live, нужен роутер)
1. scp pdcsvc.so + pdc_cfg.bin → /tmp роутера.
2. `i` (indreg) → `L` (load) → смотреть resp {result,error} + IND 0x26/0x21.
3. `l` (list): конфиг должен появиться с id=03220177.
4. `a` (0x25 {type=1,id}) → result=0? Иначе `b`/`c`/`e`.
5. Проверка: CFUN-цикл → mode_pref держится не-LTE-only, COPS act=2 (UTRAN),
   USSD. Откат: удалить конфиг (delete-кандидат) или выбрать default.

---

## Сессия 3 (2026-12-22, live): PDC LOAD = тупик; NV10/NV352 = рабочий путь

### PDC LOAD не работает на этой прошивке
- Инфраструктура: ind_cb в qmi_client_init + атомарная печать (rx-поток!);
  сквозная команда `T` (indreg→load→sleep60→activate→sleep12→list→getsel).
- Сырой MCFG-сегмент (наш blob, мусор, type 0/1): **единый быстрый отказ —
  IND 0x26 result=0x5a** (90), не зависит от содержимого.
- ELF-обёртка (наш blob в mbn lg) и сам настоящий lg_k10_eu_ee.mbn (24КБ):
  **тишина 60с** — load не завершается (вероятно мёртвый config-bank /
  verification path; прошивка использует legacy mcfg, PDC вестигиален).
- ACTIVATE (0x25, result=0 sync) → IND 0x25 result=0x29; GET_SELECTED IND=0x10;
  LIST IND=0 с 0 конфигов — **конфиг-банк пуст и не пополняется**.
- Вывод: PDC-канал обхода не существует на 00028874. Не тратить время дальше.

### Революционный поворот: NV 10 и NV 352 через DIAG с хоста
- DIAG NV-read работает с хоста в композиции 9084 (инструмент /tmp/nv_rw.py,
  фрейминг из ee71-efs2.py; read=0x26 write=0x27 + nv u16 + 128 байт).
- **NV 10 (DigitalAnalogModePreference) = 00 04** — битовая маска RAT
  (0x04=LTE only; H3G=0x1f все; EE-конфиг mcfg содержит 00 04 00). Это и есть
  «LTE must be present» на уровне NV.
- **NV 352 (ServiceDomainPreference) = 00 02** (PS only).
- Записано: **NV10 = 00 07 (GSM+WCDMA+LTE), NV352 = 00 03 (CS+PS)** —
  read-back подтвердил. /jrdcfg/restore пуст (restore-механизм неактивен).
- После перезагрузки: mode_pref QMI = 0x3f (как было; маска QMI не зеркалит
  NV10 бит-в-бит), set mode 2 (WCDMA-only) через qnasvc k h02 → result=0.
- Проверяется: camping UTRAN / USSD / валидатор 040701 в webui.

---

## Сессия 4 (2026-12-22, вечер): band_pref=0 найден, но заперт на 3 уровнях

### Факты
- GET sys_sel (0x34) после ребута: mode_pref=0x3f, **band_pref (GSM/WCDMA u64) = 0,
  valid=1**; lte_band_pref unrestricted. lte_bandpref читается из EFS-файла
  /nv/item_files/modem/mmode/lte_bandpref (raw u64, у нас B1+B3+B7+B20=0x80045).
- SET 0x33 с band_pref (TLV 0x15, valid@32, u64@40) → result=1 **error=0x30**
  (тот же band-lock, что lte_band у зарегистрированных, но постоянный).
- В образе модема ровно 2 MCFG: def-sw (b13@0x2e4878: NV47 banner, NV352=2 PS-only,
  AT-strings) и def-hw. **Ни NV10, ни band_pref конфиги НЕ трогают.**
- NV10=7 после ребута → **снова 4** (реассерт на старте; NV352=3 пережил — его
  никто не пишет).
- /nv/item_files/modem/mmode/bandpref создан (u64 0x300700000FFF0380) — НЕ
  подхватился (строки модема: файла bandpref не существует; читается lte_bandpref).
- NV 0x1B (classic band pref): read = нули с обрамлением 0x14 (=отказ/пусто),
  write8 = без ответа. Путь мёртв.
- Битовая маска RAT NV10: 0x04=LTE only (EE), 0x1f=все (H3G); записанное 0x07
  переживает до ребута, потом core_app/модем возвращает 4.
- QMI-энфорсмент 0x30 = band settings not allowed (EE carrier-lock, модемный слой).

### Вывод
3G закрыт ТРЕМЯ независимыми замками: (1) band_pref=0 применяется при старте
(кто-то пишет — вероятно core_app как часть LTE-профиля); (2) NV10 реассертится=4;
(3) QMI set band_pref отклонён 0x30. PDC/EFS/NV-прямой обход не работают.
Единственный реальный путь: **патч core_app** (ARM, источник boot-профиля и
валидатора 040701) ± патч Hexagon (0x30). Оба делаемы (есть Ghidra-проекты и
кузница образа), но это отдельная RE-сессия.

---

## Сессия 5 (2026-12-22, ночь): патч модема — локализация 0x30

### Поворот: патчить надо Hexagon, не core_app
- band_pref SET отклонён 0x30 даже: незарегистрированным клиентом, минимальной
  маской (только B1+GSM), в любой комбинации → **безусловный модемный замок**;
  core_app физически не может записать band_pref через QMI (тот же 0x30).
- Найден NAS service-object в образе модема: modem.b13@0x26d098
  (lib=6 svc=3 max=0x8f23 n=134/134/40).
- Рядом таблица диспетчера: b13@0x175e98 (100 записей-указателей в b08).
  Подтверждено по соседству: [0x33]→0xc0785a00 (set_syspref), [0x34]→0xc0785b58
  (get), [0x36]→0xc0785cd0 (set_band_pref — реально существует!), остальное → default 0xc07857f0.
- Следующий шаг: декомпиляция 0xc0785a00, поиск ветки 0x30 → патч → кузница → flash.

---

## Сессия 6 (2026-12-22, поздно): вердикт — 3G заблокирован на уровне RF-конфига

### Решающие данные
- 0x30 (48) = QMI_PROTOCOL_ERROR_INVALID_ARGUMENT (libqmi qmi-errors.h) — НЕ замок,
  а валидация по списку поддерживаемых диапазонов.
- Любые биты band_pref (WCDMA2100 alone, GSM900/1800 alone, полная маска) → 0x30
  и в незарегистрированном состоянии → поддерживаемый список GSM/WCDMA пуст.
- В образе модема (все сегменты b00-b27): wcdma_rrc/l1-строки есть (стек есть),
  но **НЕТ НИ ОДНОЙ строки RF-драйверов**: rfm/rflm/rxlm/txlm/wtr/qfe/asm/pa/gsm_rf = 0.
  rfm=1 (мусор), ftm=2. LTE-RF строк тоже нет в apps-образе (RFLM исполняется
  отдельно, но DSP-образы на устройстве = 512-байтные заглушки qdb).
- /ds/atcop/strings/bandpref из def-config — общая строковая таблица (не конфиг).
- NAS 0x32 (get_capability?) → result=0, значение 2. 0x31/0x3d → 0x4a/0x5e.
- Таблица b13@0x175e98 НЕ диспетчер NAS (0xc0785a00 = memcpy-подобный хелпер);
  xref'ов на svc-obj 0xc26d098 в статике нет (рантайм-копия).

### Вердикт
EE71 (EE-вариант MW45V) — LTE-only **по RF-конфигурации прошивки**: поддерживаемый
список GSM/WCDMA пуст на уровне модема, band_pref=0 логичен. Стек UTRAN в прошивке
есть, RF-конфига под него нет. Включение 3G = патчить валидацию + RF band config
в Hexagon с негарантированным результатом (RF может физически не завестись) и
риском кирпича, либо искать прошивку 3G-варианта MW45.

### Открытые вопросы
- RF-cпособности железа (WTR-чип) не подтверждены ни в одну сторону.
- Существует ли 3G-прошивка для семейства MW45 — внешний ресёрч (4PDA).

---

## Сессия 7 (2026-12-23): КОРРЕКЦИЯ вердикта по 3G + анализ MW70

### Ошибка прошлого вердикта
- Вердикт «LTE-only по RF-конфигу, RF-драйверов нет» был АРТЕФАКТОМ grep: искалось
  по `modem.b0*` (только b00-b09). По полному набору сегментов (b04-b27) в модеме EE71
  ПОЛНЫЙ WCDMA RF-стек: rflm_wcdma_*, rfc_wcdma.cpp, rxlm/txlm, /rfdevice/qfe2340,
  ~2800 строк RF-инфраструктуры. 3G-блок = конфигурационный (band-enable таблицы),
  код на месте → патч проще, чем предполагалось.

### Анализ Alcatel MW70 (E1_02.00_10 P007, Download.img)
- QPST-пакет той же платформы (NPRG9x45, mdm9640-*). Модем внутри sysfs.ubi
  (том `modem`, /firmware/image/), извлечён ubi_reader.
- Ver_Info MW70 = **идентичен EE71**: MDM9640.LE.3.0-00204-STD.PROD-1.147565.3.
- RF-фронтенд тот же (/rfdevice/qfe2340); WCDMA-RFC код побайтово тот же (102 строки).
- Diff MW70↔EE71 = OEM-конфиг (b09: 11.3МБ), не код.
- **Вывод: MW70 не даёт ничего нового для band-unlock/3G — тот же билд.**
- Побочно: таблица смещений Download.img парсится с оффсетом на одну запись
  (off/size предшествуют имени следующего компонента).

---

## Сессия 8 (2026-12-23): rfnv инвентаризация — железо полностью мультимодное

### Расклад rfnv дампа (863 item'а, классы через EfsTools)
- **LTE: 20 band с калибровкой** — B1,2,3,4,5,7,8,13,18,19,20,21,25,26,27,28,32,38,40,41
- **WCDMA: 800, 900, 1800, 1900, 2100** (138 items: LnaRange, EptDpd и т.д.)
- **GSM: 850/900/1800/1900** (quad-band, 56 items)
- LteB1..B44 CaBcConfig (CA band-combo), EptDpdConfigParams для всех band.
- RF-тракт: WTR1605 (rfc_vreg_mgr_wtr1605_sv) + QFE2340 (qfe2340/qfe2340v3p0).
- **Вывод: EE71 = полный world-модем, залоченный конфигом под EE (LTE B1/3/7/20).
  3G/2G/все LTE band физически откалиброваны и готовы.**

### Что не удалось офлайн
- Таблица band-enable в Hexagon не локализована: конфиг ссылается на устройства
  рантайм-регистрацией (по именам, не указателям — xref'ов 0), diff с MW70
  размазан (тысячи мелких регионов, подписанные OEM-блобы).
- Кандидаты-таблицы в b12 (записи {1/2,4/6,band,0} @0x784960, 840 записей)
  не расшифрованы без декомпилятора.

### Следующие шаги (по возрастанию стоимости)
1. **Живые эксперименты (нужен роутер)**: QMI 0x33 с TLV 0x12 (lte_band u64) —
   пробуем маски шире 0x80045 → точная граница supported-сета; 0x2f
   (get_rf_band_info?) с большим буфером; band_pref посимвольно.
2. Ghidra-декомпиляция rfc-функций (потребителей таблиц {1/2,4/6,x,0}).
3. Триальные патчи кандидат-таблиц через кузницу.

---

## Сессия 9 (2026-12-23, ночь): LTE unlock достигнут; 3G — карта замков закрыта

### LTE band unlock — СДЕЛАНО (на уровне конфига)
- set_syspref TLV 0x12 (lte_band u64@8, valid@6) пишется БЕЗ ВАЛИДАЦИИ
  (приняты 0x80045, 0x80055, 0x10 и мусорная маска — всё result=0).
- Записана полная калиброванная маска 20 band: 0x0001A08F1E10DF
  (B1,2,3,4,5,7,8,13,18,19,20,21,25,26,27,28,32,38,40,41). GET подтверждает,
  пинг работает. Осталось: персистентность после reboot + полевой тест RX.
- Команда pdcsvc: `C h<mask>`.

### 3G/band_pref — все QMI-пути закрыты (эмпирическая карта)
- 0x33 с band_pref+mode (любая комбинация, любые значения) → **0x30
  (INVALID_ARGUMENT) категорически**. Даже band_pref=0.
- 0x33 band_pref ОДИН (без mode): валидация по битам → 0x19 (DEVICE_UNSUPPORTED)
  для GSM/WCDMA-битов; биты 0/2/6 (CDMA BC0_A/BC1/BC5) и 19 (GSM850) → error=0
  generic; bit 21 → 0x03 (INTERNAL). Но result=1 везде: без mode запись
  структурно не проходит.
- 0x36 → нет в локальном IDL (-43); хиджак не помогает (lookup в encdec).
- 0x37 (e4/u16/e4/u16[32]) → 0x30 на пустом тоже.
- NV 0x1B → silent reject (нет в NV-таблице билда).
- Вывод: EE-лок — ранний чек в обработчике 0x33: "band_pref_valid → 0x30".
  Патч-цель определена характером, функция не локализована (таблица b13@0x175e98
  не диспетчер NAS; полный автоанализ Ghidra готов).

### MW70 оригинал vs EE71 (b12)
- Таблицы {mode,class,band,0}: ИДЕНТИЧНЫ (3543 записи, те же enum'ы) —
  не SKU-конфиг, обхода от MW70-прошивки НЕТ (подтверждено).

### pdcsvc команды: C(lte_band) D(0x37) E(band_pref solo) F(mode+band_pref)

---

## Сессия 10 (2026-12-23): обход band_pref найден; эксперимент с таблицей = ОТКАТ

### Пробой обхода QMI-блока band_pref
- set_syspref с TLV 0x10 (duration/commit = PERMANENT, u8@1, valid@0) снимает
  категорический 0x30! band_pref+mode+permanent → result=0, запись проходит.
  E-путь (band только) после этого тоже пишется (result=0 на любые маски).
- Кемпинг на 2G/3G всё равно НЕ идёт (GSM900/1800 точно есть в эфире) →
  RF-слой (rfc supported list) — последний засов. Бисект E: «поддерживаемые»
  биты = {0,2,6,19,21,48,49,50,60,61} (CDMA/GSM850/1900/WCDMA-900/2600/1700J/850J/1500);
  обычные WCDMA2100/1900/900 и GSM900/1800 → DEVICE_UNSUPPORTED(0x19).
- Патч таблицы b12@{1,2,4,6,band,0} @0x784970 (12 групп × ~70 записей, enum'ы
  {0x11-0x14,0x1a,0x25-0x2a,0x3b-0x3e}): вписал 0x15/0x1c в хвосты групп →
  **MBA отверг образ (dmesg: "MBA returned error -19")** → модем не загрузился.
  Хэш b12 в mdt пересчитан (слот @0x5fc), но чего-то не хватило (подпись над
  hash-таблицей? неверный слот?). Откат из mtd7-бэкапа — роутер жив.

### Что теперь установлено о железе/прошивке
- Список supported (E-бисект) ≠ таблица в b12 (таблица одинакова у MW70,
  где 3G есть) → таблица не является источником supported-list.
- 3G остаётся закрыт на RF-уровне; путь только RE: найти источник supported
  list (что именно читает валидатор set_syspref) и правильную процедуру
  пересчёта mdt (RSA не проверяется по FINDING.md, но MBA -19 говорит о
  дополнительной проверке целостности).

### Оперативные выводы (были болью, зафиксированы навсегда)
- **mtdwriter и dd запрещены** (пользователь): NAND с бэд-блоками, raw-запись
  плывёт. Только fastboot/firehose (bad-block-aware).
- Запись в /firmware (ubifs «modem») возможна (remount,rw), НО: после правки
  modem-файлов обязателен пересчёт хэша в mdt ДО reboot; неудача = незагрузка
  модема; частичная запись при нехватке места = порча раздела.
- Полный бэкап mtd7 ОБЯЗАТЕЛЕН перед любыми операциями (выручил).
- EDL (1bbb:007a/05c6:9008) на этом экземпляре через recovery-кнопку не
  срабатывает; F000 (SBL-режим, MSC 8/6/80) не отвечает на CBW. Рабочий
  recovery = Windows (adb в recovery там есть) → fastboot flash.
- mtd7-backup-20261223.bin выложен в GitHub-релиз v1.6 (asset).

---

## Сессия 11 (2026-12-24): supported-list строится рантаймом; mdt имеет слой целостности над слотами

### Поиск источника supported-list (не найден статически)
- Маска {0,2,6,19,21,48,49,50,60,61} (QMI-биты) НЕ хранится литералом ни в одном
  сегменте (stock + live), ни как пара lo/hi immediate в коде. Строится рантаймом
  из rfc-конфига. b22@0x232b39 (0x02800045) — immediate в RFLM-datapath, не валидатор.
- Хранимый band_pref = 0x80045 (bits 0,2,6,19 = CDMA BC0A/BC1/BC5 + GSM850) —
  НЕ содержит ни одного RU-диапазона 2G/3G. Это и есть причина невозможности
  кемпинга: band_pref застрял на дефолте, записи не меняют его (интерсекция).
- E-паттерн бисекта переинтерпретирован: 0x19 = «не в supported-candidates»,
  0x03 = «в candidates, но нужен mode», 0x00 = «уже в текущем band_pref».
  Supported-candidates = {0,2,6,19,21,48,49,50,60,61} — без GSM900/1800 и
  WCDMA2100/1900/850US/800. Почему — только декомпилятор валидатора скажет.

### mdt: структура целостности (почему MBA -19)
- hash-hdr @0x454 (0x28 байт) = 3 кортежа (addr,len): (0xc4bb5028,0x1d20),
  (0xc4bb5448,0x420), (0xc4bb5548,0x1800) — регионы, покрываемые проверкой
  целостности (0x1800 = сигнатурная область). Похоже на ПОДПИСЬ над hash-таблицей:
  правка слота ломает её → MBA -19. Самой подписи в mdt нет (нулевой padding
  @0x81c..0x2100) — вероятно, в TPM/отдельном хранилище.
- Слоты посчитаны верно (линейно от phdr idx, stride 0x20, b12@0x5fc) —
  подтверждено совпадением хэшей неизменённых сегментов. Значит дело НЕ в слотах.
- Следующий шаг: RE загрузчика (mba.mbn, ARM) — найти, что именно он проверяет
  (какие регионы сверяет, откуда берёт подпись).

### sms_only ловушка (вне 3G, но важно)
- «SSH есть, сети нет» → /nv/item_files/modem/mmode/sms_only. 01 = блок data.
  Вылечено записью 00 (efs2, diag 9084). Записано в FLASHING-SAFETY.md §7.

---

## Сессия 12 (2026-12-24): разгадка MBA -19 — тестовые сертификаты кузницы

### Диф mdt live (грузится) vs stock (мой патч отвергнут)
- Хэш-слоты: у live обновлены под патченные сегменты (b09 slot MATCH live b09)
  → процедура пересчёта слотов ВАЛИДНА, мой слот был верен.
- phdr[9] filesz: live 0xa851d8 vs stock 0xa851c8 (+16B, кузница пересобрала b12).
- **СЕРТИФИКАТЫ**: live mdt содержит иную X.509-цепочку (даты 2044 vs 2042,
  регион 0x89c..0x99b обнулён, 0xbb6/0xd4b — другие серты) = ТЕСТОВЫЕ КЛЮЧИ
  кузницы (QPSA F4). Мой патч сохранил стоковую цепочку.
- Вывод: устройство, вероятно, имеет в eFuse root-хэши ТЕСТОВЫХ ключей (эпоха
  исследований) → стоковая подпись отвергается (MBA -19), тест-ключ принимается.
  Это объясняет и «RSA НЕ проверяется» FINDING.md (проверяется, но тест-ключом).

### Следующий эксперимент (только с согласия пользователя, откат готов)
1. Патч b12-таблицы (24 байта) в live-b12.
2. Пересчёт slot@0x5fc.
3. **Трансплант тест-сертов**: регион 0x81c..0x219c из live-mdt → в новый mdt.
4. b00/b01, запись в /firmware (remount,rw), проверка md5, reboot.
5. Откат при неудаче: mtd7-backup (asset на GitHub) через fastboot.
