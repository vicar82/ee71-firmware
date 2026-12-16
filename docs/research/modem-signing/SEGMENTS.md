# Карта сегментов модема (из modem.mdt, PT_LOAD)

entry = 0x81c00000, e_machine = 0xa4 (EM_QDSP6, **Hexagon** — не ARM!).

| файл | vaddr | размер | права |
|---|---|---|---|
| modem.b02 | 0xc0000000 | 0x1554 | R-X |
| modem.b03 | 0xc0010000 | 0x30000 | RW- |
| modem.b04 | 0xc0040000 | 0x2ae254 | R-X |
| modem.b05 | 0xc0300000 | 0x322ec3 | R-X |
| modem.b06 | 0xc0640000 | 0x27e50 | RWX |
| modem.b07 | 0xc0668000 | 0xb3ac0 | R-X |
| modem.b08 | 0xc0720000 | 0x1fc564 | R-X |
| modem.b09 | 0xc091d000 | 0xee1b30 | R-X |
| modem.b10 | 0xc1800000 | 0x53e60 | RW- |
| modem.b11 | 0xc1880000 | 0x77400 | RW- |
| modem.b12 | 0xc1900000 | 0xa851d8 | R-- |
| modem.b13 | 0xc2388000 | 0x6722e0 | RW- |
| (bss) | 0xc29fb000 | 0x0 | RW- |
| modem.b15 | 0xc3fdc000 | 0x13f00 | RW- |
| modem.b16 | 0xc3ff0000 | 0x81025 | R-- |
| modem.b17 | 0xc4072000 | 0x997000 | R-- |
| modem.b18 | 0xc4a0a000 | 0x13000 | RW- |
| modem.b19 | 0xc4a1e000 | 0x140000 | RWX |
| modem.b20 | 0xc4b5f000 | 0x55120 | RW- |
| modem.b21 | 0xb0000000 | 0x1000 | R-X |
| modem.b22 | 0xb0001000 | 0x2a2000 | R-X |
| modem.b23 | 0xb02a3000 | 0x8edc8 | R-- |
| modem.b24 | 0xb0333000 | 0x16698 | RW- |
| (bss) | 0xb034a000 | 0x0 | RW- |
| modem.b26 | 0xb08a0000 | 0x348 | RW- |
| modem.b27 | 0xb08a1000 | 0xf40 | R-- |
| (bss) | 0x00000000 | 0x0 | --- |
| (bss) | 0x00000000 | 0x0 | --- |
| (bss) | 0xb08a2000 | 0x0 | R-- |
