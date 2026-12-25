#!/usr/bin/env python3
"""Восстановление modem-раздела EE71 на macOS через EDL (Sahara + streaming nandprg).

Полный цикл: подключение к 1BBB:007A -> Sahara (HELLO_RSP с mode=0) ->
загрузка NPRG9x45.mbn -> DMTP/streaming handshake (secure+qclose+ptable) ->
запись раздела 'modem' пакетами по 1KB (каждый с ACK).

Если запись оборвалась на адресе X, см. stream_tail.py — дозапись хвоста.

Зависимости:  git clone https://github.com/bkerler/edl  (нужен только edlclient),
              pip install pyusb.  Запуск: sudo python3 stream_write.py
"""
import sys, time, logging
sys.path.insert(0, "/tmp/edl")          # путь к клону bkerler/edl
from edlclient.Library.Connection.usblib import usb_class
from edlclient.Library.sahara import sahara
from edlclient.Library.streaming import Streaming

DUMP = "mtd7_modem.bin"                  # стоковый дамп раздела modem (54.8 МБ)
LOADER = "NPRG9x45.mbn"                  # streaming-программер из images/
PARTITION_MBN = "partition.mbn"
SECTION = "modem"

loglevel = logging.WARNING
logging.basicConfig(level=loglevel, format="%(message)s")

cdc = usb_class(loglevel=loglevel, portconfig=[(0x1BBB, 0x007A, 0)])
if not cdc.connect():
    print("device not found — роутер не в EDL (1BBB:007A)?"); sys.exit(1)
print(f"[usb] connected {cdc.vid:04x}:{cdc.pid:04x}", flush=True)

sh = sahara(cdc, loglevel)
sh.programmer = LOADER
info = sh.connect()
print("[sahara] hello:", info.get("mode") if isinstance(info, dict) else info, flush=True)
mode = sh.upload_loader(version=2)
print("[sahara] programmer uploaded, mode:", mode, flush=True)
if mode not in ("nandprg", "enandprg"):
    print("unexpected programmer mode:", mode); sys.exit(1)

st = Streaming(cdc, sh, loglevel)
if not st.connect(1):
    print("[streaming] connect failed"); sys.exit(1)
st.hdlc.receive_reply(5)
if st.streaming_mode == st.Patched:
    st.nand_init(0)
print(f"[streaming] connected (mode={st.streaming_mode})", flush=True)

parts = st.get_partitions(PARTITION_MBN)
if SECTION not in parts:
    print(f"[ptable] нет раздела '{SECTION}'"); sys.exit(1)
ptable = open(PARTITION_MBN, "rb").read()
if not st.enter_flash_mode(ptable=ptable):
    print("[write] enter_flash_mode failed"); sys.exit(1)
print("[write] flash mode entered (secure+qclose+ptable ok)", flush=True)

t0 = time.time()
ok = st.write_flash(0, SECTION, DUMP)
print(f"[write] RESULT: {'OK' if ok else 'FAIL'} in {time.time()-t0:.0f}s", flush=True)
if not ok:
    print("Если оборвался на адресе X — запусти stream_tail.py с TAIL_START=X")
    sys.exit(1)
print("[done] Передерни питание роутера и проверь загрузку.", flush=True)
