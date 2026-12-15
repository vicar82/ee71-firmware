/**
 * i18n.js — минимальный слой локализации (ru/en).
 *
 * Словари покрывают навигацию и затронутые страницы (dashboard, login,
 * at-terminal, ussd, bands, common). Страницы, не переведённые явно,
 * продолжают показывать английские строки — fallback на ключ.
 *
 * API:
 *   I18n.t('nav.dashboard')        — перевод
 *   I18n.locale()                  — текущая локаль
 *   I18n.setLocale('ru'|'en')      — переключить (сохраняет в localStorage)
 *   App.t(...)                     — алиас, доступен после загрузки модуля
 */
;(function() {
    'use strict';

    var DICTS = {
        en: {
            'nav.status': 'STATUS', 'nav.mobile': 'MOBILE', 'nav.network': 'NETWORK', 'nav.system': 'SYSTEM',
            'nav.dashboard': 'Dashboard', 'nav.clients': 'Clients', 'nav.connection': 'Connection',
            'nav.apn': 'APN', 'nav.at-terminal': 'AT Terminal', 'nav.mobile-settings': 'Settings',
            'nav.sms': 'SMS', 'nav.ussd': 'USSD', 'nav.bands': 'Bands', 'nav.wifi': 'WiFi',
            'nav.lan': 'LAN', 'nav.firewall': 'Firewall', 'nav.upnp': 'UPnP', 'nav.ttl-fix': 'TTL Fix',
            'nav.power': 'Power', 'nav.diagnostics': 'Diagnostics', 'nav.speedtest': 'Speed Test',
            'nav.settings': 'Settings', 'nav.ssh': 'SSH', 'nav.backup': 'Backup', 'nav.about': 'About',

            'login.title': 'Sign in', 'login.password': 'Password', 'login.submit': 'Sign in',
            'login.error': 'Wrong password',

            'common.save': 'Save', 'common.apply': 'Apply', 'common.cancel': 'Cancel',
            'common.close': 'Close', 'common.send': 'Send', 'common.loading': 'Loading…',
            'common.error': 'Error', 'common.refresh': 'Refresh', 'common.enabled': 'Enabled',
            'common.disabled': 'Disabled', 'common.on': 'On', 'common.off': 'Off',
            'common.confirm': 'Are you sure?',

            'dash.operator': 'Operator', 'dash.technology': 'Technology', 'dash.signal': 'Signal',
            'dash.band': 'Band', 'dash.connection': 'Connection', 'dash.uptime': 'Uptime',
            'dash.clients': 'Clients', 'dash.traffic': 'Traffic', 'dash.ca.title': 'Carrier Aggregation',
            'dash.ca.none': 'No aggregation — single carrier',
            'dash.ca.cell': 'Cell', 'dash.ca.earfcn': 'EARFCN', 'dash.ca.band': 'Band',
            'dash.ca.pci': 'PCI', 'dash.ca.rsrp': 'RSRP', 'dash.sig-history': 'Signal history (5 min)',

            'at.quick': 'Quick commands', 'at.quick.signal': 'Signal', 'at.quick.cells': 'Cells',
            'at.quick.ca': 'CA info', 'at.quick.bands': 'Band pref', 'at.quick.reg': 'Registration',

            'ussd.title': 'USSD requests', 'ussd.hint': 'Balance and service codes straight to the modem.',
            'ussd.input': 'USSD code', 'ussd.send': 'Send', 'ussd.response': 'Response',
            'ussd.balance': 'Balance', 'ussd.traffic': 'Traffic left', 'ussd.number': 'My number',

            'bands.title': 'LTE band lock',
            'bands.hint2': 'Change applies right away when the modem accepts it; otherwise it is stored and takes effect after a reboot. If the selected bands have no coverage, the device loses service until you revert to "All bands".',
            'bands.pending': 'Applying…',
            'bands.read': 'Read current', 'bands.lock': 'Apply lock', 'bands.auto': 'All bands',
            'bands.current': 'Current preference', 'bands.select': 'Allowed bands',
            'bands.appliedLive': 'Applied immediately.',
            'bands.needReboot': 'The modem rejected a live change (it is registered). The mask is stored — power-cycle to apply it.',
            'bands.coldboot': 'To apply:\n1. Power off the router.\n2. Remove the battery for 30 seconds.\n3. Re-insert the battery and power on.\nThe mask applies during boot.',
            'bands.rebooting': 'Rebooting… wait a minute and refresh the page.',

            'power.source': 'Source', 'power.current': 'Current', 'power.voltage': 'Voltage',
            'power.power': 'Power', 'power.charge': 'Charge', 'power.battery': 'Battery',
            'power.hint': 'Unplug USB to measure battery draw. Logger writes every minute (12 h).',
            'power.hist': 'Current history (12 h)',
            'power.hist-wait': 'History appears after a few minutes of logger work.',
            'power.charger': 'Charging',
            'power.chg-limit': 'Input current limit, mA (100–3200)',
            'power.chg-poll': 'Recheck interval, s',
            'power.chg-keep': 'Keep charging (no permanent top-up at 100%)',
            'power.chg-note': 'Raise above 500 mA only on a charger that can supply it. Without a battery Wi-Fi may need 1500 mA.',
            'power.chg-saved': 'Saved. Charger daemon restarting…',
            'power.cl-title': 'Battery charge limit',
            'power.cl-en': 'Hold battery within the window (slower wear)',
            'power.cl-hi': 'Upper limit, % (charging stops)',
            'power.cl-lo': 'Lower limit, % (charging resumes)',
            'power.cl-note': 'On external power the battery stays between the limits — slower ageing, and always some charge for going out. Applies immediately.',
            'power.cl-saved': 'Saved. Applies immediately.',
            'power.cl-off': 'charging OFF'
        },
        ru: {
            'nav.status': 'СТАТУС', 'nav.mobile': 'СОТОВАЯ СЕТЬ', 'nav.network': 'СЕТЬ', 'nav.system': 'СИСТЕМА',
            'nav.dashboard': 'Дашборд', 'nav.clients': 'Клиенты', 'nav.connection': 'Соединение',
            'nav.apn': 'APN', 'nav.at-terminal': 'AT-терминал', 'nav.mobile-settings': 'Настройки',
            'nav.sms': 'SMS', 'nav.ussd': 'USSD', 'nav.bands': 'Диапазоны', 'nav.wifi': 'WiFi',
            'nav.lan': 'LAN', 'nav.firewall': 'Файрвол', 'nav.upnp': 'UPnP', 'nav.ttl-fix': 'TTL-фикс',
            'nav.diagnostics': 'Диагностика', 'nav.power': 'Питание', 'nav.speedtest': 'Тест скорости',
            'nav.settings': 'Настройки', 'nav.ssh': 'SSH', 'nav.backup': 'Бэкап', 'nav.about': 'О программе',

            'login.title': 'Вход', 'login.password': 'Пароль', 'login.submit': 'Войти',
            'login.error': 'Неверный пароль',

            'common.save': 'Сохранить', 'common.apply': 'Применить', 'common.cancel': 'Отмена',
            'common.close': 'Закрыть', 'common.send': 'Отправить', 'common.loading': 'Загрузка…',
            'common.error': 'Ошибка', 'common.refresh': 'Обновить', 'common.enabled': 'Включено',
            'common.disabled': 'Выключено', 'common.on': 'Вкл', 'common.off': 'Выкл',
            'common.confirm': 'Вы уверены?',

            'dash.operator': 'Оператор', 'dash.technology': 'Технология', 'dash.signal': 'Сигнал',
            'dash.band': 'Диапазон', 'dash.connection': 'Соединение', 'dash.uptime': 'Аптайм',
            'dash.clients': 'Клиенты', 'dash.traffic': 'Трафик', 'dash.ca.title': 'Агрегация несущих (CA)',
            'dash.ca.none': 'Агрегации нет — одна несущая',
            'dash.ca.cell': 'Ячейка', 'dash.ca.earfcn': 'EARFCN', 'dash.ca.band': 'Диапазон',
            'dash.ca.pci': 'PCI', 'dash.ca.rsrp': 'RSRP', 'dash.sig-history': 'История сигнала (5 мин)',

            'at.quick': 'Быстрые команды', 'at.quick.signal': 'Сигнал', 'at.quick.cells': 'Ячейки',
            'at.quick.ca': 'Инфо CA', 'at.quick.bands': 'Диапазоны', 'at.quick.reg': 'Регистрация',

            'ussd.title': 'USSD-запросы', 'ussd.hint': 'Баланс и сервисные коды — напрямую через модем.',
            'ussd.input': 'USSD-код', 'ussd.send': 'Отправить', 'ussd.response': 'Ответ',
            'ussd.balance': 'Баланс', 'ussd.traffic': 'Остаток трафика', 'ussd.number': 'Мой номер',

            'bands.title': 'Блокировка LTE-диапазонов',
            'bands.hint2': 'Изменение применяется сразу, если модем принимает его; иначе маска сохраняется и вступит в силу после перезагрузки. Если выбранные диапазоны не ловятся в вашей зоне, связь пропадёт, пока не вернёте «Все диапазоны».',
            'bands.pending': 'Применяю…',
            'bands.read': 'Прочитать текущее', 'bands.lock': 'Применить блокировку', 'bands.auto': 'Все диапазоны',
            'bands.current': 'Текущие предпочтения', 'bands.select': 'Разрешённые диапазоны',
            'bands.appliedLive': 'Применено сразу.',
            'bands.needReboot': 'Модем отклонил смену «на лету» (зарегистрирован). Маска сохранена — применится при перезапуске.',
            'bands.coldboot': 'Для применения:\n1. Выключи роутер.\n2. Вытащи батарею на 30 секунд.\n3. Вставь батарею и включи роутер.\nМаска применится при загрузке.',
            'bands.rebooting': 'Перезагрузка… подождите минуту и обновите страницу.',

            'power.source': 'Источник', 'power.current': 'Ток', 'power.voltage': 'Напряжение',
            'power.power': 'Мощность', 'power.charge': 'Заряд', 'power.battery': 'Батарея',
            'power.hint': 'Вытащи USB-кабель для замера разряда батареи. Логгер пишет раз в минуту (12 ч).',
            'power.hist': 'История тока (12 ч)',
            'power.hist-wait': 'История появится через несколько минут работы логгера.',
            'power.charger': 'Зарядка',
            'power.chg-limit': 'Лимит тока, мА (100–3200)',
            'power.chg-poll': 'Интервал контроля, с',
            'power.chg-keep': 'Поддерживать заряд (без постоянного дотягивания)',
            'power.chg-note': 'Поднимать выше 500 мА безопасно только на мощной зарядке. Без батареи Wi-Fi может требовать 1500 мА.',
            'power.chg-saved': 'Сохранено. Демон зарядки перезапускается…',
            'power.cl-title': 'Лимит заряда батареи',
            'power.cl-en': 'Держать батарею в окне (медленный износ)',
            'power.cl-hi': 'Верхний порог, % (зарядка стоп)',
            'power.cl-lo': 'Нижний порог, % (зарядка старт)',
            'power.cl-note': 'На внешнем питании батарея держится в окне — износ минимальный, и всегда есть заряд для выхода. Применяется сразу.',
            'power.cl-saved': 'Сохранено. Применяется сразу.',
            'power.cl-off': 'зарядка выключена'
        }
    };

    var _locale = localStorage.getItem('ee71-lang');
    if (!_locale) {
        var nav = (navigator.language || navigator.userLanguage || 'en').toLowerCase();
        _locale = nav.indexOf('ru') === 0 ? 'ru' : 'en';
    }

    function t(key) {
        var d = DICTS[_locale] || {};
        if (Object.prototype.hasOwnProperty.call(d, key)) return d[key];
        return Object.prototype.hasOwnProperty.call(DICTS.en, key) ? DICTS.en[key] : key;
    }

    function setLocale(l) {
        if (l !== 'ru' && l !== 'en') return;
        _locale = l;
        localStorage.setItem('ee71-lang', l);
        document.documentElement.setAttribute('lang', l);
    }

    function toggle() { setLocale(_locale === 'ru' ? 'en' : 'ru'); }

    document.documentElement.setAttribute('lang', _locale);

    window.I18n = { t: t, setLocale: setLocale, toggle: toggle, locale: function() { return _locale; } };
    // Алиас для страниц
    if (window.App) window.App.t = t;
})();
