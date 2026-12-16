# Инвентаризация mcfg-региона b13 (полная)

Группы записей по адресам:

## 1. atcop-строки (полноценные MCFG-записи с payload)
| vaddr | путь | payload |
|---|---|---|
| 0xc266c878 | /ds/atcop/strings/bandpref | 741 Б ("1.BC0_A",\n...) |
| 0xc266cbe5 | /ds/atcop/strings/mru | 560 Б |
| 0xc266ce3b | /ds/atcop/strings/mru_lte | 541 Б |

Формат подтверждён: [заголовок MCFG v3][path с u16-префиксом (len+NUL)][u16 enc=2][u16 paylen][payload].

## 2. Реестр NV-дефолтов (плотный список путей, без payload в строках)
- 0xc25e29c0..0xc25e2d37: /nv/item_files/data/dsd/* (hysteresis-таймеры LTE/1x/HDR/WLAN), /nv/item_files/modem/data/dsmgr/* (PDN, **suppress_gsm_on_srvcc_csfb**), data/3gpp2, data/common/ds_ml1_latency_ind, modem/data/3gpp/lteps/attach_profile
- 0xc24db008..: /nv/item_files/modem/utils/a2/* (dbg masks, bam), /nv/item_files/modem/datamodem/ipa/* (9 штук)
- 0xc2651e2f: /sw_default_config (корневой маркер)

Значения дефолтов — в параллельной бинарной таблице (по индексу пути).

## 3. КРИТИЧЕСКИЙ ВЫВОД

**lte_band_pref / mode_pref / prune_ca_combos в mcfg-дефолтах ОТСУТСТВУЮТ.**
Список покрывает только data/dsd/dsmgr/ipa/a2. Значит «реассерт» выбора сети
делает НЕ mcfg. В core_app (AP) есть jrd_qmi_nas_set_nw_sys_sel_pref — новая
ведущая гипотеза: **core_app переприменяет свой sys_sel_pref после нашего
cron-записи** (отсюда все провалы: runtime-QMI, холодная загрузка, CFUN-данс).

## 4. Следствие — точки атаки (обновлены)

1. **core_app — пользовательский бинарник, подпись НЕ проверяется** (цепочка
   secure boot покрывает SBL→TZ→RPM→aboot→kernel→modem; userspace-приложения
   не верифицируются). Патч core_app (отключить/изменить его set_nw_sys_sel_pref)
   — проще и безопаснее, чем пересборка модема!
2. Найти в core_app источник его band/mode-конфига (hardcoded vs jrd-resource).
3. mcfg-патчи (atcop-строки) остаются валидной первой «тренировочной» правкой
   образа модема (визимый эффект, низкий риск).

## Проверка гипотезы (при живом роутере)
- тайминг: bandlock-apply пишет ~50 с; проверять sys_sel эффект сразу и через
  2 мин — если эффект «откатывается» без ребута → core_app виновен.
