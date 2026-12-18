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

## v2 (2026-12-18) — семейный фильтр + LR-лог
Метро-тест v1: rx_cfg:16134 подавлен (как задумано), но каскад:
несогласованный Rx → rflte_mc_rx.c:5337 fatal → ребут; + 2× "Exception detected" (CPU-исключение, путь мимо err_fatal).
v2: подавление ВСЕГО семейства ML1/RF по префиксу fname ("_ml1_" @+4 / "rflt" @+0,
обе кандидатные позиции ptr с range-check), LR-логging (fmt "@%08x"/"@%s" в хвосте cave).
Строки cave: 0xc17fec24 "@%08x", 0xc17fec2a "@%s". Прошито, работает.
Следующий шаг: по LR из diag-лога — сайт-ассерты, патч «сброс бита» (v3).

## Diag-capture pipeline (2026-12-18) — для сбора LR
mdlog ищет маску в /sdcard/diag_logs/Diag.cfg (список путей в .data бинарника).
OEM Diag.cfg найден в jrdresource/bin/Diag.cfg — формат: HDLC-пакеты, разделённые ~ (0x7E).
Развёрнуто: Diag.cfg -> /media/card/diag_logs/, mdlog -o /cache/logs/mdcap (oem_watch
пропатчен на тот же -o), mdcap-guard.sh (S96): strings->grep "@c[01].../cur_rx_mask/"
-> /cache/logs/markers.log + truncate >8МБ + чистка /cache.
Поток ~1МБ/с (весь диаг-стрим). LR-маркеры v2-фильтра попадают в markers.log.
