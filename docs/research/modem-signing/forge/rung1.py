#!/usr/bin/env python3
"""rung1: dummy-подписанный modem.mdt (qtestsign-цепочка, stub-подпись).
Самопроверка: хэши сегментов пересчитаны и равны оригиналу (патчей нет)."""
import struct, pathlib, sys
sys.path.insert(0, '/tmp/qtestsign')
from mbn import cert as qcert

IMG = pathlib.Path('/tmp/nonhlos/out/1271685307/modem/image')
OUT = pathlib.Path('/tmp/forge/rung1'); OUT.mkdir(exist_ok=True)
mdt = bytearray((IMG/'modem.mdt').read_bytes())

# --- dummy-цепочка с OU оригинального листа
ou = [
    "01 0000000000000002 SW_ID",
    "02 0000000000000000 HW_ID",
    "04 0000 OEM_ID",
    "05 00000448 SW_SIZE",
    "06 0000 MODEL_ID",
    "07 0001 SHA256",
    "03 0000000000000002 DEBUG",
]
chain = qcert.generate_chain(ou)
print('dummy chain:', len(chain), 'байт (оригинал 0x1800)')

# --- stub-подпись 0x100
sig = b'\x00' * 0x100

# --- пересборка mdt
HDR_END = 0x454
HASH_OFF = 0x47c; HASH_SZ = 0x420
SIG_OFF = 0x89c; SIG_SZ = 0x100
CERT_OFF = 0x99c; CERT_SZ = 0x1800

# хэши пересчитываем (функция из mbn_repack)
sys.path.insert(0, '/tmp/forge')
from mbn_repack import load, build
m2, po, pn, es, bf = load()
new, _ = build(m2, po, pn, es, bf)
hashes = bytes(new[HASH_OFF:HASH_OFF+HASH_SZ])
assert hashes == bytes(mdt[HASH_OFF:HASH_OFF+HASH_SZ]), 'хэши должны совпасть (нет патча)'

# новый MBN-заголовок: image_id=0x0c, ver=3, 0, dest, total, hash_sz, sig_dest, sig_sz, cert_dest, cert_sz
total = 0x28 + HASH_SZ + SIG_SZ + len(chain)
mbn = struct.pack('<IIIIIIIIII',
    0x0c, 3, 0,
    0xc4bb5028, total,
    HASH_SZ,
    0xc4bb5448, SIG_SZ,
    0xc4bb5548, len(chain))

out = bytearray(mdt)
out[0x454:0x47c] = mbn
out[HASH_OFF:HASH_OFF+HASH_SZ] = hashes
out[SIG_OFF:SIG_OFF+SIG_SZ] = sig
# цепочка + паддинг до исходного размера
cert_region = chain + b'\x00' * (CERT_SZ - len(chain))
out[CERT_OFF:CERT_OFF+CERT_SZ] = cert_region
(OUT/'modem.mdt').write_bytes(bytes(out))
# сегменты — копии
import shutil
for f in IMG.glob('modem.b*'):
    shutil.copy2(f, OUT/f.name)
print('rung1 образ собран в', OUT)
print('mdt:', len(out), 'байт; sig=stub(zeros); chain=dummy qtestsign')
