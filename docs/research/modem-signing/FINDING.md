# Находка: модемный образ подписан ТЕСТОВЫМИ ключами Qualcomm (QPSA F4)

Статус: **зафиксировано, работа не начата** (паркинг). Дата: 2026-12-15.

## Суть

`modem.mdt` (NON-HLOS, MDM9640.LE.3.0-00204-STD.PROD) содержит подпись и
цепочку сертификатов. Цепочка — не производственная TCL, а тестовая ключница
Qualcomm:

```
leaf:  CN=SecTools Test User, O=SecTools, L=San Diego
       OU=01 ...0002 SW_ID, OU=07 0001 SHA256, OU=03 ...0002 DEBUG
   ← QPSA F4 TEST CA  (O=QUALCOMM, OU=CDMA Technologies)
   ← QPSA F4 TEST ROOT (OU=General Use Test Key (for testing only))
```

`notBefore` листа: 2024-07-09 (это наша пересборка 38-го апдейта шла с
тестовой подписью).

## Доказательства

- Парсинг MBN-заголовка: signature_size и cert_chain_size ненулевые (SHA256).
- Два DER-сертификата извлечены из modem.mdt (рядом: cert0.der, cert1.der).
- Secure boot активен: `androidboot.authorized_kernel=true` в cmdline;
  `pil-q6v5-mss` загружает modem/mba без ошибок аутентификации → устройство
  ДОВЕРЯЕТ этому корню (иначе модем не стартовал бы).
- Следствие: образ, переподписанный тем же тестовым ключом, пройдёт
  аутентификацию на этом устройстве.

## Что это открывает (если когда-либо возьмёмся)

1. Патч mcfg/таблиц выбора сети → форс 3G (USSD), свои band-пресеты.
2. Прямая правка ассертов → потенциальное лечение 3CA-крашей.
3. Любая модификация модемного поведения, которую мы считали недостижимой.

## Что потребуется (оценка)

- Тестовый приватный ключ QPSA F4 (циркулирует в EDL/embedded-сообществе) +
  открытый mbn-signer.
- RE 15-МБ сегментов modem.bXX: локализация таблиц (недели, не вечера).
- Риск окирпичивания модемного тракта; подстраховка — EDL (edl-recovery).
- Эталонная среда для сравнения: md5 сегментов нашего образа vs пакета
  v3.04 уже зафиксировано (14 файлов отличаются при той же версии).

## Зафиксировано по смежной теме (для будущего)

- Выбор сети принадлежит операторскому конфигу: runtime-QMI и холодная загрузка
  перезаписываются; веб-API валидирует режимы по списку от модема (040701);
  CFUN-данс с пустым LTE band pref не помогает. Единственный непроверенный
  рычаг именно правка образа.

## Дополнение от разведки этапа 1 (2026-12-16)

- Архитектура модемного кода — **Hexagon (Q6)**, e_machine=0xa4. ARM-инструменты
  не подходят; нужен Ghidra+Hexagon-плагин или llvm-objdump --triple=hexagon.
- Якорь AT-парсера: строка `dsatcmdp.c` (Qualcomm DS AT command parser) в
  modem.b12 по vaddr **0xc1d492ac** — отсюда искать таблицу команд/dispatch.
- **modem.b16 — zlib-сжатый пул строк** (~3 МБ после распаковки): ассерты
  LTE RRC/ML1 (включая кандидатов 3CA-крашей: `LTE_ML1_SCHDLR_*`, assert'ы
  cell/bitmask). Для этапа 3 распакованная копия: /tmp/modem_b16.dec.
- AT-строки (CUSD/CME ERROR/QCRSRP/"no network service") **отсутствуют в образе
  в plaintext** (raw и распакованные пулы) — таблица команд atcop хранится в
  нераскрытом формате (обфускация/паковка). Поиск через строки тупиков; путь —
  реверс парсера от якоря dsatcmdp.c в Ghidra.
- Инфраструктура: Ghidra 12.2 скачивается; Hexagon-поддержку проверить после
  установки (нет — ставить ghidra-hexagon-плагин или llvm-objdump).

## Дополнение 2026-12-20: кузница подписи — РАЗВЕДАНА ПОЛНОСТЬЮ

### Ключи QPSA F4 (публично доступны, ключница Qualcomm SecTools)
Репозиторий basehub/sectools, набор
`resources/data_prov_assets/Signing/Local/qc_presigned_certs-key2048_exp65537/`:
- qpsa_rootca.key/cer — CN="QPSA F4 TEST ROOT", O=QUALCOMM, OU="General Use Test Key"
- qpsa_attestca.key/cer — CN="QPSA F4 TEST CA"
- Публичные ключи root/CA СОВПАДАЮТ с прошитой цепочкой (проверено побайтово).
- Локальная копия: /tmp/qpsa_keys/f4_*
- Leaf (CN="SecTools Test User", O=SecTools) генерируется OEM (attest_pre=False),
  его приватный ключ НЕ нужен.

### Главный вывод: RSA-ПОДПИСЬ НЕ ПРОВЕРЯЕТСЯ
Проверено на железе (2026-12-20): образ с пересчитанными хэшами сегментов,
оригинальной F4-цепочкой и **stub-подписью (256 нулей)** — ПРИНЯТ загрузчиком
("modem: Brought out of reset", модем работает в сети). Т.е. PIL проверяет
только хэши сегментов и цепочку сертификатов. Для патча образа достаточно:
1. править байты в сегменте (modem.b09),
2. пересчитать хэши в mdt (логика mbn_repack2: slot0=sha256(ehdr+phdrs),
   слот i=sha256(сегмент) для PT_LOAD),
3. занулить подпись (0x89c..0x99c), цепочку (0x99c..0x219c) НЕ трогать,
4. синхронизировать modem.b00 = mdt[:0x454], modem.b01 = mdt[0x454:],
5. собрать UBI: корень тома = ПАПКА image/ (42 файла! mba*, bdwlan30.bin,
   nvm_tlv, otp30, qdsp6*, qwlan30, rampatch, utf30, Ver_Info — НЕ забывать),
   mkfs.ubifs -m 2048 -e 126976 -c 406 -x lzo; ubinize -m 2048 -p 131072 -s 2048,
   том: vol_id=0, dynamic, vol_name=modem, vol_size=51552256, autoresize,
6. fastboot: adb reboot bootloader (нужна композиция с ffs — 9084),
   fastboot flash modem <ubi>; fastboot reboot.
   ОТКАТ: /tmp/forge/live/NON-HLOS-live-backup.img (md5 df18162d72c76dc751d55a7d1fe782b0)
   + копия в firmware-tree/flash/images/NON-HLOS.ubi.

### Почему ноябрьский патч (2026-11-09) отвергся «MBA error -19»
Тогда патчили b13 и НЕ пересчитывали хэши. Хэши — единственная реально
проверяемая величина. С пересчитанными хэшами патч b09 проходит даже с нулевой
подписью.

### Пайплайн патча (скрипт для переиспользования)
/tmp/forge/stubtest/ содержит рабочий пример (mdt rebuilt + rootfs/image +
ubi.ini). Автоматизировать в tools/forge/ при следующем патче.
