# Прошивка rung1 (dummy-signed) — ЧЕКЛИСТ

## Что проверяем
Примет ли PIL dummy-цепочку qtestsign (корень НЕ F4). Если да — кузница без ключа.
Если модем не стартует (dmesg: pil-q6v5-mss auth error) — откат (ниже), rung2 (реальный F4-ключ).

## Подготовка (мак)
1. Откатный образ готов: /Users/stacks/Movies/EE71_mod_final/NON-HLOS.ubi
   (текущий рабочий модем). Копия rung1: /tmp/forge/rung1/.

## Прошивка
2. Роутер в fastboot: подключить USB к маку, переключить композицию (ee71_switch_adb.py
   --comp с ADB) → adb reboot bootloader. ЛИМИТ РИСКА: fastboot доступен только
   пока целы sbl/aboot — мы их не трогаем.
3. fastboot flash modem <образ>. ВНИМАНИЕ: раздел modem = mtd7; на маке прошивать
   через собранный образ: fastboot flash modem modem-signed.mbn (single-file,
   собрать: cat modem.mdt modem.b02..b27? НЕТ — на устройстве /firmware монтируется
   из ubi-раздела; fastboot flash modem пишет RAW. Формат raw-раздела modem = ?
   ПРОВЕРИТЬ: как Flash-Firmware-Fastboot.cmd шьёт NON-HLOS → оттуда формат.
   (Скрипт шьёт ubi-образы напрямую fastboot'ом — modem-раздел, видимо, UBI-том.)

## Критерий результата
4. Загрузка → dmesg | grep pil-q6v5-mss:
   - "Brought out of reset" → ПРИНЯТ! Кузница без ключа.
   - auth/hash error → откат: fastboot flash modem <оригинал>, reboot.

## Откат (всегда доступен пока жив fastboot)
5. fastboot flash modem NON-HLOS-оригинал → reboot → всё как раньше.
   EDL нужен только если убиты sbl/tz/rpm/aboot — НЕ ТРОГАЕМ.

## Параметры UBI-тома modem (извлечены из оригинала)

peb 0x20000, leb 0x1f000, min_io 2048, image_seq 1271685307, vol modem.
Сборка на роутере (его ARM-сборки mtd-utils в /usr/sbin):
  mkfs.ubifs -m 2048 -e 0x1f000 -c 344 -r /tmp/forge/image modem.ubifs
  ubinize -p 131072 -m 2048 -O 2048 -s 2048 -x 1 -Q 1271685307 -o NON-HLOS.ubi ubi.ini
  ubi.ini: [modem_vol] mode=ubi image=modem.ubifs vol_type=dynamic
           vol_flags=autoresize vol_id=0 vol_name=modem vol_alignment=1
Папка image = дерево modem/image с заменой mdt/b00/b01 (rung1).

## ВХОД В FASTBOOT С МАКА — РЕШЁН (2026-12-16, репетиция пройдена)

Свитчер композиций на маке ВЕШАЕТ устройство (2/2, лечится батареей) — НЕ ИСПОЛЬЗОВАТЬ.
Рабочая цепочка (вся — с мака, проверена end-to-end):

1. SSH на роутер (ECM работает всегда): `ssh root@192.168.8.1 mac-adb`
   (скрипт /usr/bin/mac-adb.sh: android0 gadget += ffs, mount functionfs, adbd).
   Мак: `adb devices` → устройство в статусе device (авторизация не требуется!).
2. `adb reboot bootloader` → устройство уходит в fastboot (VID 18d1).
3. `fastboot devices` (platform-tools) — видит.
4. Прошивка/откат: `fastboot flash modem NON-HLOS.ubi` → `fastboot reboot`.
5. После перезагрузки гаджет сам возвращается к ecm,mass_storage — скрипт
   идемпотентен, запускать сколько угодно раз.

Кирпич-анализ (проверен на репетиции): п.1–4 работают даже если модем мёртв
(PIL отказ) — SSH живёт на AP. Единственный остаточный риск — одновременная
гибель aboot (не трогаем) — тогда EDL по доке edl-recovery.

## NON-HLOS-rung1.ubi СОБРАН И ПРОВЕРЕН (2026-12-16)

- Инструменты: mkfs.ubifs/ubinize 2.3.1 собраны под macOS arm64 (заглушки
  /tmp/compat; ОБЯЗАТЕЛЬНО: -include types.h, PKG_CONFIG_PATH openssl@3,
  порядок -L: openssl@3 раньше /opt/homebrew/lib, иначе libcrypto.4 без ENGINE).
- Сборка: mkfs.ubifs -m 2048 -e 126976 -c 344 -x lzo -r image; ubinize -p 131072
  -m 2048 -O 2048 -s 2048 -x 1 -Q 1271685307 (ubi.ini в forge/).
- Проверено ubireader: UBI# magic, modem.mdt и modem.b01 внутри = rung1,
  b09 = оригинал. Артефакт: release/NON-HLOS-rung1.ubi (~43 МБ).

## 🎉 ВЕРДИКТ RUNG-1 (2026-12-16): КУЗНИЦА РАБОТАЕТ БЕЗ КЛЮЧА

Прошит NON-HLOS-rung1.ubi (dummy-цепочка qtestsign + stub-подпись 0x00*256).
Результат: **PIL принял образ, модем загрузился ("Brought out of reset"),
регистрация Beeline LTE, CSQ 27, данные ходят.** Устройство НЕ проверяет
подпись RSA и НЕ требует рут F4 — принимает любую цепочку сертификатов
(подтвержден README qtestsign: «some platforms require chain but no valid
signature»). **Правка модемного образа теперь полностью открыта без ключей.**

Путь образа внутри тома: volume "modem" → **image/** (НЕ modem/image!).
Три флеша потребовали структуру image/*; mdt/b00/b01 в v3 = rung1,
остальные сегменты = оригинал.

Инструменты: mkfs.ubifs/ubinize 2.3.1 (macOS arm64, собраны с compat-заглушками
в forge/compat; критично: форс-инклуд types.h, PKG_CONFIG_PATH=openssl@3,
порядок -L: openssl@3 ДО /opt/homebrew/lib, иначе libcrypto.4 без ENGINE;
заглушки endian обязаны определять __BYTE_ORDER — иначе mtd_swab берёт
BE-ветку и пишет '#IBU' вместо 'UBI#').

Устройство сейчас работает на rung1 (функционально = оригинал, патчей нет).

## Следующие шаги (открытые возможности)
1. Пилотный патч: atcop-строки (bandpref) — тренировка правки payload в b13.
2. 3CA: патч ассертов LTE ML1 (b16 pool: cell_idx bitmask, HO RxD, vbuf).
3. Band/mode-контроль: разобрать NAS-слой (откуда {auto,4G}-whitelist).

## ПИЛОТНЫЙ ПАТЧ bandpref — ВЫВОДЫ (2026-12-17)

Три флеша за пилот:
1. patch1 (правильные хэши, bandpref "1.BC0_A"→"1.FORGE"): загрузился, но
   AT$QCBANDPREF=? вернул ОРИГИГИНАЛЬНУЮ строку → **mcfg-дефолты для atcop-строк
   EFS-затенены** (устройство зрелое, EFS-копия создана при первом буте и
   используется вместо дефолта). Патч доставлен в память модема, но не
   наблюдаем — класс «mcfg data records» для правок БЕСПОЛЕЗЕН.
2. patch1z (таблица хэшей = НУЛИ): «MBA metadata buffer allocation failed /
   Invalid firmware metadata» → **хэши сегментов ВЕРИФИЦИРУЮТСЯ** (внутренним
   MBA модема через hash-сегмент mdt). Хэши обязаны быть корректны —
   mbn_repack пересчитывает ✓. Откат на оригинал, всё восстановлено.
3. Подпись RSA НЕ верифицируется (rung1: dummy-цепочка + 0x00-подпись — бут ОК).

## Стратегический вывод для следующих патчей

Полезные правки = ИСПОЛНЯЕМЫЙ КОД (ассерты ML1/L1 в b09/b16-pool), НЕ данные
mcfg (EFS-тень) и НЕ NV (живёт вне образа). Пилот подтвердил: пайплайн
доставки патча в память модема работает end-to-end; наблюдаемость для кода-
патчей — через поведение (краш/не-краш, значения в ответах AT, где формирует
код, а не таблицы строк).
