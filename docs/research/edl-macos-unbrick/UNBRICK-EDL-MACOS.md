# Восстановление modem-раздела EE71 на macOS (EDL → Sahara → streaming nandprg)

> Проверено 25.12.2026: полный unbrick модема EE71 **без Windows/QPST**.
> Состояние «кирпича»: LED горят ~10с и гаснут / бегут по кругу, Wi-Fi нет,
> webui недоступна — после прошивки чужого/битого образа в раздел modem.

## Кратко

NPRG9x45.mbn — это **legacy streaming-программер (nandprg)**, НЕ firehose.
Поэтому весь путь: recovery (F000) → переключение в EDL (007A) → Sahara-
загрузка программера → DMTP/streaming-запись раздела `0:modem` пакетами
по 1 КБ. Рабочие скрипты: `stream_write.py` (полный цикл) и `stream_tail.py`
(дозапись хвоста при обрыве). Оба используют низкоуровневые модули
bkerler/edl (usb_class, sahara, Streaming) — полноценный QPST не нужен.

## Что понадобится

- `NPRG9x45.mbn`, `partition.mbn` — из `images/` пакета прошивки
- стоковый дамп раздела modem, 54 788 096 байт (`mtd7_modem.bin`)
- `git clone https://github.com/bkerler/edl` (нужен только импортируемый
  пакет `edlclient`; зависимости: `pyusb pycryptodome pyserial capstone
  lxml colorama docopt pycryptodomex`; keystone опционален)
- Python 3.12, запуск через `sudo`
- В `usb_class(...)` bkerler'а: `loglevel=DEBUG` пишет в `logs/log.txt`
  относительно CWD — при DEBUG запускать из каталога, где есть `logs/`,
  иначе FileNotFoundError (баг под 3.12: в `seriallib.py` нужен
  `from types import ModuleType`, в свежем клоне может быть уже починено)

## Шаг 0 — войти в EDL

1. Роутер выключен (без батареи достаточно выдернуть USB).
2. Зажать кнопку под крышкой (рядом с SIM), не отпуская включить/USB —
   LED побегут по кругу → recovery `1BBB:F000` (только Mass Storage).
3. Переключить в EDL SCSI-командой (CDB `16 F5` — проба, ответ должен
   содержать 0x55; затем `E0 09 …` с **байтом 0xC0 на позиции 9** —
   без него не работает):
   `sudo python3 scsi_switch.py 9` → устройство переперечислится как
   `1BBB:007A` (Sahara). Реализация: `/tmp/scsi_switch.py` в истории
   сессии / см. `ee71_switch_adb.py` в репозитории.
4. После каждого неудачного прогона заливки — **выдернуть и воткнуть USB**
   (Sahara шлёт HELLO один раз; EDL-режим переживает перетыкание, батарея
   не нужна — питание от USB).

## Шаг 1 — залить раздел (stream_write.py)

```
cd <клон bkerler/edl>          # важно: отсюда идёт импорт edlclient
sudo python3 stream_write.py   # пути к файлам задать в шапке скрипта
```

Этапы внутри (всё уже автоматизировано):

1. **Sahara**: девайс шлёт HELLO (cmd 1, обычно mode=2). Хост отвечает
   HELLO_RSP (cmd 2) — **переключение режима делается полем mode=0 в самом
   HELLO_RSP, отдельной команды SWITCH (0x0C) не требуется**. Дальше девайс
   шлёт READ_DATA (cmd 3): `[cmd,len,image_id,off,size]` (32- или 64-бит),
   хост отвечает **сырыми данными без заголовка**; в конце END_TRANSFER
   (cmd 4, status=0), хост шлёт DONE_REQ (cmd 5, НЕ cmd 7!), девайс
   DONE_RSP (cmd 6). Заголовок пакета Sahara — **8 байт** (cmd+len),
   не 16.
2. Программер NPRG9x45 запускается в RAM и говорит по DMTP/streaming.
3. **Streaming handshake** (порядок важен):
   `Streaming.connect(1)` → `hdlc.receive_reply(5)` → (Patched: `nand_init(0)`)
   → `get_partitions(partition.mbn)` → `enter_flash_mode(ptable)` внутри:
   `secure_mode()` (0x17 0x01) → `qclose(0)` → `send_ptable()` (cmd 0x19).
   Без secure_mode+ptable section-header (0x1B 0x0E "0:modem") отвергается.
4. **Запись**: `write_flash(0, "modem", dump)` — section-заголовок, затем
   пакеты `07 <u32 adr> + 1KB`, адрес = смещение внутри раздела,
   каждый пакет ACK'ается (0x08), финал — `qclose(1)`. Скорость ~0.54 МБ/с,
   весь раздел ~101 сек.

## Шаг 2 — если оборвалось (stream_tail.py)

При обрыве (например `Error on sending data at address 0x3400400` на
99.5%): переткнуть USB, прогнать `stream_tail.py` с `TAIL_START = <адрес>`.
Дамп пишется с того же места; остальное не трогается.
Наблюдение: обрыв на последних ~255 КБ (0x3400400 из 0x3440000) **не
мешает загрузке** — роутер ожил и без дозаписи (регион, видимо, не
используется boot-цепочкой, либо там остались оригинальные байты, т.к.
чужой образ был меньше и не затирал хвост).

## Проверка

Передернуть питание. Норма: LED не гаснут, Wi-Fi поднимается, webui 200 на
`http://192.168.8.1`, регистрация в сети. USB-энумерация нормального
режима: `1BBB:0908`, у хоста появляется 192.168.8.x на интерфейсе.

## Грабли, которые уже обойдены (не наступать повторно)

- **«macOS глючит с USB» — миф.** Все «сталлы записи» были NAK'ами девайса
  на неправильный протокольный шаг. С корректным Sahara стек pyusb/libusb
  на macOS пишет 88936-байт чанки без сбоев.
- Firehose-клиенты (свой `ee71_edl.py`, QFIL-style XML) к NPRG9x45 **не**
  подходят — на configure XML программер молчит. Только DMTP/streaming.
- После DONE не закрывать/переоткрывать USB (dispose handle) — на macOS
  это даёт port reset и валит девайс обратно в Sahara. Сессия держится
  на одном подключении.
- HELLO с mode=2 (memory debug) — норма при software-входе в EDL; это не
  «баг». Не слать 0x0C, если протокол версии 2: достаточно HELLO_RSP.
- `usb_class` bkerler'а: `portconfig=[(vid, pid, interface)]`; при
  `loglevel=DEBUG` нужен каталог `logs/` в CWD.
- Правка под Python 3.12+: `from types import ModuleType` в
  `edlclient/Library/Connection/seriallib.py`.
- Имя раздела для section-header — с префиксом из таблицы: `0:modem`
  (bkerler подставляет сам; raw-вид: `"0:" + name`).

## Файлы

- `stream_write.py` — полный цикл восстановления
- `stream_tail.py` — дозапись хвоста после обрыва
- Дамп: `dumps-intermediate/mtd7_modem.bin` (54 788 096 байт, md5
  `45cb3c681e6c554583b5531a54eaf3f1`)
- Адреса: modem start_sector **49152** (0x1800000), размер 0x3440000
  (проверено по `rawprogram0.xml` стокового пакета и `/proc/mtd`)
