# rx_cfg assert filter (lte_ml1_dlm_rx_cfg.c:16134) — DEPLOYED 2026-12-18

## Баг
Assert (rx_cfg_data_ptr->cur_rx_mask[scc_start_idx] & DLM_UE_RX_MOD_CH_EST) == 0
→ err_fatal → SSR restart_level=SYSTEM → ребут устройства под 3CA.

## Патч
err_fatal-обработчик FUN_c0c9fdb4 (b09 @0xc0c9fdb4):
- вход: трамплин r15=#cave; jumpr r15 (3 слова, вытеснили allocframe+2 combine)
- cave @ 0xc17feb30 (расширение b09 на 0x100 в зазор до b10; phdr9 fsz/msz 0xee1c30)
- фильтр (filter.s, llvm-mc -triple=hexagon): R0=struct{fmt,fname,line}
  * line (u32@4 ИЛИ u32@8) == 16134  + fmt-ptr sanity (0xb0000000..0xcfffffff)
  * match: r6=fmt, ctx=0xc38aeb30, level=0x39, call FUN_c0cb2830 (diag-log),
    jumpr LR → возврат в точку вызова ассерта (путь "assert пройден")
  * no match: ORIG — вытесненные инструкции + jumpr 0xc0c9fdc0 (handler+12)
- R0–R3 не трогаем до решения (ORIG проигрывает combine R3:R0/R1:R2)
- неверная раскладка struct = безвредный no-op

## Сборка
mbn_repack2.py (phdr fsz/msz патч + force_map), staging image/image/* (ВЕСЬ сток:
mba.*, wlan fw, qdsp6*.qdb + патченные modem.mdt/b09), UBI: mkfs.ubifs -m 2048
-e 126976 -c 344 -x lzo; ubinize -p 131072 -Q 1271685307.

## Статус
Прошито, PIL принял (MBA boot done / Brought out of reset), 3CA работает,
modem_lvl=SYSTEM (init blackbox форсирует). Полевой тест: метро/нагрузка.
