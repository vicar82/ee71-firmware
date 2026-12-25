#!/usr/bin/env python3
"""mcfg-таблица modem.b12: парсер 8 конфиг-слотов и diff EE71 vs MW70.

Структура (подтверждена 2026-12-25):
  Кластер = 0xA0 байт. EE71 @0x4599e0, MW70 @0x458de8, шаг 0xA0, 8 штук.
  +0x00..0x2F: 3 записи [u32 id][u32 len=8][u64 value] — id 0x1aac/0x1aad/0x10061,
               value = LTE band mask (bit19=B20; 0x080045 = {B1,B3,B7,B20}).
  +0x30..0x8F: 6 sub-записей фикс. шагом 0x10: [u32 type][u32 len][payload][pad]
               типы: 0x756(len1, индекс), 0x1b9(len2), 0x3b2(len2), 0xb8a(len4),
                     0x755(len8), 0x11c4(len8).
               0x3b2 = GSM band pref (0x0180 = GSM900+DCS1800), 0xb8a = 0x00020000
               у всех непустых (=флаг enable), 0x00000000 у пустого слота.
  +0x90..0x9F: нули.

ВЫВОДЫ:
- Активный слот EE71 = №7: main value 0x00000080044{5} = {B1,B3,B7,B20} — точное
  совпадение с реальным LTE-набором. У MW70 слот №7 = 0x000080800c5 = {B1,B3,B7,B8,B20}
  — тоже совпадает с его реальным набором. Оба активных слота БЕЗ sub-записей
  0x3b2/0xb8a (отсутствуют, не нулевые!).
- СЛЕДОВАТЕЛЬНО: mcfg-override таблица — НЕ вратарь 3G. Она несёт только
  LTE-варианты. Блок 3G кемпинга — в base-слое (b13 capability / RFNV / ssscr).
- Слоты 4-6 различаются между устройствами (swap значений 0x3b2/0xb8a/main),
  но на активацию не влияют.

b13 (RFNV/capability): размеры равны (6 759 136), diff 12.4% структурными
регионами (0x120a00..0x1cc200 и далее) — следующий кандидат.
"""
import struct, sys

PAIRS = {
    "EE71": ("/Users/stacks/Documents/project/kimi/ee71/live-mem/modem.b12", 0x4599e0),
    "MW70": ("/Users/stacks/Documents/project/kimi/ee71/mw70-donor/modem-image/modem.b12", 0x458de8),
}

def parse_cluster(d, off):
    rec = d[off:off + 0xa0]
    val = struct.unpack_from('<Q', rec, 8)[0]
    subs = {}
    for j in range(0x30, 0x90, 0x10):
        t, l = struct.unpack_from('<II', rec, j)
        if t == 0:
            continue
        subs[t] = rec[j + 8:j + 8 + l]
    return val, subs

if __name__ == "__main__":
    data = {k: open(v[0], "rb").read() for k, v in PAIRS.items()}
    print("slot | EE71: 0x3b2 0xb8a main_val | MW70: 0x3b2 0xb8a main_val")
    for i in range(8):
        row = f"[{i}]"
        for name in ("EE71", "MW70"):
            d = data[name]
            val, subs = parse_cluster(d, PAIRS[name][1] + i * 0xa0)
            gsm = subs.get(0x3b2)
            wcd = subs.get(0xb8a)
            row += f" | {name}: {(gsm.hex() if gsm else '--'):6} {(wcd.hex() if wcd else '--'):10} {val:#013x}"
        print(row)
