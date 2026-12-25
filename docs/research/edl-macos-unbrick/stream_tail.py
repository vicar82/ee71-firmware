#!/usr/bin/env python3
"""Дозапись хвоста modem-раздела, если stream_write.py оборвался на адресе X.

Записывает DUMP[X:] (пакетами по 1KB, до конца файла). Два прогона подряд
не нужны — перед запуском устройство должно быть в свежем EDL (переткнуть USB).
"""
import sys, time, logging
from struct import pack
sys.path.insert(0, "/tmp/edl")
from edlclient.Library.Connection.usblib import usb_class
from edlclient.Library.sahara import sahara
from edlclient.Library.streaming import Streaming

DUMP = "mtd7_modem.bin"
LOADER = "NPRG9x45.mbn"
PARTITION_MBN = "partition.mbn"
SECTION = "modem"
TAIL_START = 0x3400400      # ← адрес обрыва из лога stream_write.py
CHUNK = 1024

loglevel = logging.WARNING
logging.basicConfig(level=loglevel, format="%(message)s")

cdc = usb_class(loglevel=loglevel, portconfig=[(0x1BBB, 0x007A, 0)])
if not cdc.connect():
    print("device not found"); sys.exit(1)
sh = sahara(cdc, loglevel)
sh.programmer = LOADER
info = sh.connect()
print("[sahara] hello:", info.get("mode") if isinstance(info, dict) else info, flush=True)
mode = sh.upload_loader(version=2)
print("[sahara] uploaded:", mode, flush=True)
if mode not in ("nandprg", "enandprg"):
    sys.exit(1)

st = Streaming(cdc, sh, loglevel)
if not st.connect(1):
    print("[streaming] connect failed"); sys.exit(1)
st.hdlc.receive_reply(5)
if st.streaming_mode == st.Patched:
    st.nand_init(0)

ptable = open(PARTITION_MBN, "rb").read()
if not st.enter_flash_mode(ptable=ptable):
    print("[write] enter_flash_mode failed"); sys.exit(1)
if not st.send_section_header(SECTION):
    print("[write] section header rejected"); sys.exit(1)
print("[write] writing tail from", hex(TAIL_START), flush=True)

data = open(DUMP, "rb").read()
end = len(data)
ok_count = 0
adr = TAIL_START
t0 = time.time()
while adr < end:
    chunk = data[adr:adr + CHUNK]
    if len(chunk) < CHUNK:
        chunk += b"\xFF" * (CHUNK - len(chunk))
    done = False
    for attempt in range(4):
        resp = st.send(b"\x07" + pack("<I", adr) + chunk)
        if len(resp) > 0 and resp[0] == 0x8:
            done = True
            break
        print(f"  retry {attempt+1} @ {adr:#x}: resp={resp.hex() if resp else '(empty)'}", flush=True)
        time.sleep(0.5)
    if not done:
        print(f"[write] FATAL at {adr:#x}"); sys.exit(1)
    ok_count += 1
    adr += CHUNK

if not st.qclose(1):
    print("[write] qclose failed"); sys.exit(1)
print(f"[done] tail written ({ok_count} packets, {time.time()-t0:.0f}s)", flush=True)
print("[done] Передерни питание роутера.", flush=True)
