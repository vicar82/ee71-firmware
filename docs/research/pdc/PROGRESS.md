# QMI PDC — разведка 2026-12-22

## Инструмент
pdcsvc.so — LD_PRELOAD-клиент PDC (аналог qnasvc). Сборка:
zig cc -target arm-linux-musleabi -shared -nostdlib -fPIC -O1 -o pdcsvc.so pdcsvc.c \
  -L. -l:libqmi_cci.so.1 -l:libqmiservices.so.1 -Wl,--allow-shlib-undefined \
  -Wl,-z,norelro -Wl,-z,lazy ; затем e_flags &= ~0x200 @36.
Запуск: printf 'КОМАНДА\n' > /tmp/qnasvc.cmd; LD_PRELOAD=/tmp/pdcsvc.so timeout 20 qmi_test_service_clnt_test_0000 </dev/null

## Результаты (живой роутер)
- PDC-сервис СУЩЕСТВУЕТ: svc_list num=1, init rc=0.
- msg 0x1E (supported msgs): -41 (не поддержан).
- Fuzz 0x20-0x40: -43 (нет в таблице) на 0x21 и 0x2D-0x40; **-17 на 0x20,0x22-0x2C**
  (есть в таблице, но валидация отвергла 4-байтный payload).
- С ПУСТЫМ запросом (req_len=0) rc=0 на ВСЕХ: 0x22,0x24,0x25,0x26,0x27,0x28,0x29,
  0x2a,0x2b,0x2c. Полный рабочий набор PDC (кроме 0x21).
- LIST_CONFIGS (0x24): ответ все нули → **загруженных конфигов нет** (действует
  compiled default + mcfg).
- GET_SELECTED (0x22) и GET_DEFAULT_INFO (0x29): `01 00 00 00 11 00 00 00` + нули —
  требует декодировки (вероятно result=1/config_id пустой/len=0x11?).

## Вывод
Штатный канал PDC открыт и функционирует. Загрузка кастомного policy
(LOAD_CONFIG 0x25 + ACTIVATE 0x2B) теоретически возможна БЕЗ переподписи.
Следующий шаг: разобрать формат pdc_load_config_req (config_type + config_file
blob в формате MCFG policy XML) и декодировать resp-структуры pdc_v01.
