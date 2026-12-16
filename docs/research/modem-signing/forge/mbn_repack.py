#!/usr/bin/env python3
"""mbn_repack: пересборка split-MBN (modem.mdt + modem.bXX) с пересчётом хэшей.
Формат подтверждён байт-в-байт против оригинала MDM9640 (VERIFIED 2026-12-16).
mbn v3: [ELF+phdrs][MBN hdr 0x28][33 x sha256][RSA-2048 sig][cert chain]"""
import struct, hashlib, pathlib, shutil, sys

IMG = pathlib.Path('/tmp/nonhlos/out/1271685307/modem/image')

def load():
    mdt = bytearray((IMG/'modem.mdt').read_bytes())
    e_phoff = struct.unpack_from('<I', mdt, 0x1c)[0]
    e_phnum = struct.unpack_from('<H', mdt, 0x2c)[0]
    entsz   = struct.unpack_from('<H', mdt, 0x2a)[0]
    bfiles = {f.name: bytearray(f.read_bytes()) for f in IMG.glob('modem.b*')}
    return mdt, e_phoff, e_phnum, entsz, bfiles

def seg_map(mdt, e_phoff, e_phnum, entsz, bfiles):
    """phdr index -> (filename, bytes). Сопоставление по размеру, в порядке phdr."""
    used = set(); mapping = {}
    for i in range(e_phnum):
        o = e_phoff + i*entsz
        t, off, va, pa, fsz, msz, fl, al = struct.unpack_from('<IIIIIIII', mdt, o)
        if t != 1 or fsz == 0: continue
        cands = [n for n, b in bfiles.items() if len(b) == fsz and n not in used]
        assert cands, f'нет файла для phdr{i} fsz={fsz:#x}'
        mapping[i] = cands[0]; used.add(cands[0])
    return mapping

def build(mdt, e_phoff, e_phnum, entsz, bfiles, patches=None):
    """patches: {phdr_index: bytes} — новое содержимое сегмента (ровно fsz)."""
    patches = patches or {}
    m = seg_map(mdt, e_phoff, e_phnum, entsz, bfiles)
    slots = []
    for i in range(e_phnum):
        o = e_phoff + i*entsz
        t, off, va, pa, fsz, msz, fl, al = struct.unpack_from('<IIIIIIII', mdt, o)
        if i == 0:
            slots.append(hashlib.sha256(bytes(mdt[0:e_phoff+e_phnum*entsz])).digest())
        elif t == 0 or fsz == 0:
            slots.append(b'\x00'*32)
        else:
            data = bytes(patches[i]) if i in patches else bytes(bfiles[m[i]])
            assert len(data) == fsz, f'patch phdr{i}: размер {len(data)} != fsz {fsz:#x}'
            slots.append(hashlib.sha256(data).digest())
    # MBN-заголовок: берём оригинальные 0x28 байт (размеры не меняются)
    mbn_hdr = bytes(mdt[0x454:0x454+0x28])
    sig = bytes(mdt[0x89c:0x89c+0x100])      # оригинальная подпись (невалидна после патча — заменить!)
    certs = bytes(mdt[0x99c:0x99c+0x1800])    # оригинальная цепочка
    new = bytearray(mdt)
    new[0x47c:0x47c+0x420] = b''.join(slots)
    new[0x454:0x454+0x28] = mbn_hdr
    new[0x89c:0x89c+0x100] = sig
    new[0x99c:0x99c+0x1800] = certs
    return new, m

if __name__ == '__main__':
    mdt, po, pn, es, bfiles = load()
    new, m = build(mdt, po, pn, es, bfiles)
    diff = [hex(i) for i in range(len(new)) if new[i] != mdt[i]]
    print(f'без патчей: размер {len(new)}, отличий от оригинала: {len(diff)} (должно быть 0)')
    assert bytes(new) == bytes(mdt), 'SELF-TEST FAILED: без патчей вывод должен совпадать байт-в-байт'
    print('SELF-TEST OK: репак оригинала байт-идентичен')
