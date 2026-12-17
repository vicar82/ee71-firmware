#!/usr/bin/env python3
"""mbn_repack2: расширение mbn_repack — поддержка патча phdr (fsz/msz) и
сегментов с изменённым размером (code cave в зазоре между сегментами).
SELF-TEST сохранён: без патчей вывод байт-идентичен оригиналу."""
import struct, hashlib, pathlib, sys

IMG = pathlib.Path('/tmp/nonhlos/out/1271685307/modem/image')

def load():
    mdt = bytearray((IMG/'modem.mdt').read_bytes())
    e_phoff = struct.unpack_from('<I', mdt, 0x1c)[0]
    e_phnum = struct.unpack_from('<H', mdt, 0x2c)[0]
    entsz   = struct.unpack_from('<H', mdt, 0x2a)[0]
    bfiles = {f.name: bytearray(f.read_bytes()) for f in IMG.glob('modem.b*')}
    return mdt, e_phoff, e_phnum, entsz, bfiles

def phdr_fields(mdt, e_phoff, entsz, i):
    o = e_phoff + i*entsz
    return struct.unpack_from('<IIIIIIII', mdt, o)

def set_phdr_sizes(mdt, e_phoff, entsz, i, fsz, msz):
    o = e_phoff + i*entsz
    struct.pack_into('<II', mdt, o + 0x10, fsz, msz)

def seg_map(mdt, e_phoff, e_phnum, entsz, bfiles, new_sizes=None, force_map=None):
    """new_sizes: {phdr_i: fsz}; force_map: {phdr_i: filename}. Остальное — по размеру."""
    new_sizes = new_sizes or {}
    used = set(); mapping = {}
    force_map = force_map or {}
    for i in range(e_phnum):
        o = e_phoff + i*entsz
        t, off, va, pa, fsz, msz, fl, al = struct.unpack_from('<IIIIIIII', mdt, o)
        if t != 1 or fsz == 0: continue
        if i in force_map:
            mapping[i] = force_map[i]; used.add(force_map[i]); continue
        want = new_sizes.get(i, fsz)
        cands = [n for n, b in bfiles.items() if len(b) == want and n not in used]
        assert cands, f'нет файла для phdr{i} want={want:#x}'
        mapping[i] = cands[0]; used.add(cands[0])
    return mapping

def build(mdt, e_phoff, e_phnum, entsz, bfiles, patches=None, phdr_patches=None, force_map=None):
    """patches: {i: bytes} (ровно fsz после phdr_patches); phdr_patches: {i:(fsz,msz)}."""
    patches = patches or {}
    phdr_patches = phdr_patches or {}
    new_sizes = {i: v[0] for i, v in phdr_patches.items()}
    # 1) сопоставление файлов по ОРИГИНАЛЬНЫМ размерам (до phdr-патчей)
    m = seg_map(mdt, e_phoff, e_phnum, entsz, bfiles, force_map=force_map)
    # 2) phdr-патчи ДО хэширования (slot0 покрывает ehdr+phdrs)
    for i, (fsz, msz) in phdr_patches.items():
        set_phdr_sizes(mdt, e_phoff, entsz, i, fsz, msz)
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
    mbn_hdr = bytes(mdt[0x454:0x454+0x28])
    sig = bytes(mdt[0x89c:0x89c+0x100])
    certs = bytes(mdt[0x99c:0x99c+0x1800])
    new = bytearray(mdt)
    new[0x47c:0x47c+0x420] = b''.join(slots)
    new[0x454:0x454+0x28] = mbn_hdr
    new[0x89c:0x89c+0x100] = sig
    new[0x99c:0x99c+0x1800] = certs
    return new, m

if __name__ == '__main__':
    mdt, po, pn, es, bfiles = load()
    if '--selftest' in sys.argv or len(sys.argv) == 1:
        orig = bytes(mdt)
        new, m = build(mdt, po, pn, es, bfiles)
        diff = sum(1 for a, b in zip(new, orig) if a != b)
        print(f'selftest: отличий {diff} (должно быть 0), размер {len(new)}')
        assert bytes(new) == orig
        print('SELF-TEST OK')
        sys.exit(0)
    print("использование: --selftest | импортируй build() из другого скрипта")
