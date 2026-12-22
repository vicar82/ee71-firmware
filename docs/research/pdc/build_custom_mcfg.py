#!/usr/bin/env python3
"""Сборщик кастомного MCFG sw-конфига для EE71 (PDC LOAD).
Версия v1: единственный item = NV 0x000a (DigitalAnalogModePreference) = 07 00 1f 00
(H3G-style, все режимы) вместо EE-шного 00 04 00 (LTE-only).
Трейлер клонируется из lg_k10_eu_ee.mbn (checksum в нём отсутствует — валидации нет).
"""
import struct, sys

SRC = '/tmp/mbn-mcfg-tools/testmbns/lg_k10_eu_ee.mbn'
OUT = sys.argv[1] if len(sys.argv) > 1 else '/tmp/pdc_cfg.bin'
VERSION = b'\x03\x22\x01\x77'   # идентичность конфига (config_id для PDC)

data = open(SRC, 'rb').read()
off = data.find(b'MCFG')
assert off >= 0

# --- парсим исходный трейлер (сырые байты после items) ---
p = off + 4
fmt, ctype, nitems, carrier, res, ver_id, ver_sz = struct.unpack_from('<HHIHHHH', data, p)
p += 16 + ver_sz
for i in range(nitems - 1):
    ilen = struct.unpack_from('<I', data, p)[0]
    p += ilen
tl_off = p
tl_len = struct.unpack_from('<I', data, tl_off)[0]
trailer = bytearray(data[tl_off:tl_off + tl_len])
assert trailer[4:6] == b'\x0a\x00' and struct.unpack_from('<H', trailer, 8)[0] == 0xA1
# clen @ +10, tag @ +12..+20, items @ +20
trl_clen_off = tl_off + 10 - tl_off  # 10
items_off = 20
# патчим version1 (op 1) и version2 (op 5) внутри трейлера
pos = items_off
end_items = len(trailer) - 4  # последние 4 байта — паддинг
while pos < end_items:
    op, ln = struct.unpack_from('<BH', trailer, pos)
    if op in (1, 5):
        assert trailer[pos+3:pos+3+ln] == b'\x03\x22\x01\x02', trailer[pos+3:pos+3+ln].hex()
        trailer[pos+3:pos+7] = VERSION
    pos += 3 + ln
assert pos == end_items, f"trailer walk misaligned: {pos} != {end_items}"
trailer = bytes(trailer)
# пересчитываем длину content (не менялась, т.к. длина версии та же)

# --- NV item 0x000a ---
nv_data = b'\x07\x00\x1f\x00'
nv_body = struct.pack('<HH', 0x000a, len(nv_data)) + nv_data
nv_item = struct.pack('<IBBH', 8 + len(nv_body), 1, 0x29, 0) + nv_body

# --- header ---
hdr = b'MCFG' + struct.pack('<HHIHHHH', fmt, 1, 2, carrier, res, 4995, len(VERSION)) + VERSION

blob = hdr + nv_item + trailer
open(OUT, 'wb').write(blob)
print(f"written {OUT}: {len(blob)} bytes (fmt={fmt} carrier={carrier} version={VERSION.hex()})")

# --- самопроверка: распарсить то, что собрали ---
d = open(OUT, 'rb').read()
o = d.find(b'MCFG')
p = o + 4
f2, c2, n2, car2, r2, vid2, vsz2 = struct.unpack_from('<HHIHHHH', d, p); p += 16
ver2 = d[p:p+vsz2]; p += vsz2
print(f"selfcheck: fmt={f2} ctype={c2} nitems={n2} ver_id={vid2} ver={ver2.hex()}")
ilen, ityp, iattr, ires = struct.unpack_from('<IBBH', d, p)
nvid, clen = struct.unpack_from('<HH', d, p+8)
print(f"selfcheck item: len={ilen} type={ityp} attr={iattr:#x} nv={nvid:#06x} data={d[p+12:p+12+clen].hex()}")
tl2 = p + ilen
tll2 = struct.unpack_from('<I', d, tl2)[0]
print(f"selfcheck trailer @+{tl2}: len={tll2} bytes, fits={tl2 + tll2 == len(d)}")
