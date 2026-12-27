;(function() {
    'use strict';
    var $ = App.$, escHtml = App.escHtml, icon = App.icon;

    var SEC_REV = {'OPEN':0,'WEP':1,'WPA-PSK':2,'WPA2-PSK':3,'WPA/WPA2-PSK':4};
    var DEFAULT_SSID = { '2g': 'Alcatel_EE71_24GHz', '5g': 'Alcatel_EE71_5GHz' };
    var SEC_FWD = {0:'OPEN',1:'WEP',2:'WPA-PSK',3:'WPA2-PSK',4:'WPA/WPA2-PSK'};

    var _settings = null;   // GetWlanSettings
    var _cgiStatus = null;  // wifi.cgi status (conf_2g/conf_5g/wlan_mode)
    var _band = '5g';       // выбранный в UI диапазон
    var _activeBand = '';   // диапазон, который реально работает (на момент загрузки)

    function renderWifi(container) {
        container.innerHTML =
            '<h2>WiFi</h2>' +
            '<div id="wifi-ap-card"><div class="card"><div class="page-loading"><div class="spinner"></div> Loading...</div></div></div>' +
            '<div id="wifi-sleep-card"></div>';
        _load();
        _loadWifiSleep();
    }

    function _load() {
        var card = $('#wifi-ap-card');
        if (card) card.innerHTML = '<div class="card"><div class="page-loading"><div class="spinner"></div> Loading...</div></div>';
        Promise.all([
            API.webapi('GetWlanSettings').catch(function() { return null; }),
            API.cgiGet('wifi.cgi', { action: 'status' }).catch(function() { return null; })
        ]).then(function(r) {
            _settings = r[0] || {};
            _cgiStatus = r[1] || {};
            // v1.6 core_app отдаёт настройки ТОЛЬКО вложенными объектами AP2G/AP5G —
            // плоских WlanSSID/WlanAPPwd в ответе нет. Маппим, иначе поля пустые.
            var s2 = _settings.AP2G || {}, s5 = _settings.AP5G || {};
            if (!_settings.WlanSSID && s2.Ssid) _settings.WlanSSID = s2.Ssid;
            if (!_settings.WlanAPPwd && s2.WpaKey) _settings.WlanAPPwd = s2.WpaKey;
            if (!_settings.WlanAuthMode && s2.SecurityMode != null) _settings.WlanAuthMode = SEC_FWD[s2.SecurityMode] || 'WPA2-PSK';
            if (!_settings.WlanSSID_5G && s5.Ssid) _settings.WlanSSID_5G = s5.Ssid;
            if (!_settings.WlanAPPwd_5G && s5.WpaKey) _settings.WlanAPPwd_5G = s5.WpaKey;
            if (!_settings.WlanAuthMode_5G && s5.SecurityMode != null) _settings.WlanAuthMode_5G = SEC_FWD[s5.SecurityMode] || 'WPA2-PSK';
            // Активный диапазон — из wifi.cgi status (честный conf_2g по hw_mode hostapd).
            if (_cgiStatus && 'conf_2g' in _cgiStatus) {
                _band = _cgiStatus.conf_2g ? '2g' : '5g';
            } else {
                _band = s2.ApStatus ? '2g' : '5g';
            }
            _activeBand = _band;
            _render();
        }).catch(function(e) {
            var c = $('#wifi-ap-card');
            if (c) c.innerHTML = '<div class="card"><p class="text-danger">' + escHtml(App.errorText(e)) + '</p></div>';
        });
    }

    function _secOptions(current) {
        // Только WPA2-PSK и OPEN: WPA/TKIP этот hostapd генерирует битым.
        return ['WPA2-PSK', 'OPEN'].map(function(s) {
            return '<option value="' + s + '"' + (current === s ? ' selected' : '') + '>' + s + '</option>';
        }).join('');
    }

    // Все известные SSID (плоские + вложенные). core_app в band-switch режиме
    // зеркалит имя активного band'а в оба поля БД — одно уникальное имя = зеркало.
    function _allSsids(s) {
        var set = {};
        [s.WlanSSID, s.WlanSSID_5G, (s.AP2G || {}).Ssid, (s.AP5G || {}).Ssid].forEach(function(v) {
            if (v) set[v] = 1;
        });
        return Object.keys(set);
    }
    function _currentSsid() {
        var s = _settings || {};
        if (_allSsids(s).length <= 1) return DEFAULT_SSID[_band];
        var v = _band === '2g' ? (s.WlanSSID || (s.AP2G || {}).Ssid || '') : (s.WlanSSID_5G || (s.AP5G || {}).Ssid || '');
        return v || DEFAULT_SSID[_band];
    }
    function _currentPass() {
        var s = _settings || {};
        return _band === '2g' ? (s.WlanAPPwd || s.WlanAPPwd_5G || '') : (s.WlanAPPwd_5G || s.WlanAPPwd || '');
    }
    function _currentSec() {
        return (_settings && _settings.WlanAuthMode) || 'WPA2-PSK';
    }
    // Ширина канала: 0=auto(->40), 1=20, 2=40, 3=80 МГц. Источник — GetWlanSettings
    // (AP2G/AP5G.Bandwidth), запасной вариант — bw_2g/bw_5g из wifi.cgi status.
    function _currentBw() {
        var s = _settings || {};
        var raw = _band === '2g' ? (s.AP2G || {}) : (s.AP5G || {});
        var v = parseInt(raw.Bandwidth, 10);
        if (!isNaN(v)) return v;
        var st = _cgiStatus || {};
        return _band === '2g' ? (parseInt(st.bw_2g, 10) || 0) : (parseInt(st.bw_5g, 10) || 0);
    }
    function _bwOptions(band, current) {
        var opts = band === '2g'
            ? [[1, '20 MHz'], [2, '40 MHz']]
            : [[1, '20 MHz'], [2, '40 MHz'], [3, '80 MHz']];
        var eff = current === 1 ? 1 : (band === '5g' && current === 3 ? 3 : 2);
        return opts.map(function(o) {
            return '<option value="' + o[0] + '"' + (eff === o[0] ? ' selected' : '') + '>' + o[1] + '</option>';
        }).join('');
    }

    function _render() {
        var card = $('#wifi-ap-card');
        if (!card) return;
        var st = _cgiStatus || {};
        card.innerHTML =
            '<div class="card">' +
                '<h3>Точка доступа</h3>' +
                '<p class="text-small text-muted">Одна сеть Wi-Fi. Выберите диапазон — роутер работает на нём одном (одновременно 2.4+5 не поддерживаются).</p>' +
                '<div class="radio-row">' +
                    '<span class="radio-label">Диапазон</span>' +
                    '<label class="radio-opt"' + (_activeBand === '2g' ? ' style="font-weight:600"' : '') + '><input type="radio" name="wifi-band" value="2g"' + (_band === '2g' ? ' checked' : '') + '> 2.4 GHz' + (_activeBand === '2g' ? ' &#9679;' : '') + '</label>' +
                    '<label class="radio-opt"' + (_activeBand === '5g' ? ' style="font-weight:600"' : '') + '><input type="radio" name="wifi-band" value="5g"' + (_band === '5g' ? ' checked' : '') + '> 5 GHz' + (_activeBand === '5g' ? ' &#9679;' : '') + '</label>' +
                    '<span class="text-small text-muted">Работает сейчас: <b>' + (_activeBand === '2g' ? '2.4' : '5') + ' GHz</b></span>' +
                '</div>' +
                '<div class="float-field">' +
                    '<label>Имя сети (SSID)</label>' +
                    '<input type="text" id="w-ssid" value="' + escHtml(_currentSsid()) + '" maxlength="32">' +
                '</div>' +
                '<div class="float-field pass-field">' +
                    '<label>Пароль</label>' +
                    '<input type="password" id="w-pass" value="' + escHtml(_currentPass()) + '">' +
                    '<button class="pass-eye" id="w-eye" title="Показать пароль">' + icon('ic-eye-off') + '</button>' +
                '</div>' +
                '<div class="float-field">' +
                    '<label>Защита</label>' +
                    '<select id="w-sec">' + _secOptions(_currentSec()) + '</select>' +
                '</div>' +
                '<div class="float-field">' +
                    '<label>Ширина канала</label>' +
                    '<select id="w-bw">' + _bwOptions(_band, _currentBw()) + '</select>' +
                '</div>' +
                '<div class="form-actions">' +
                    '<button class="btn-primary" id="w-save">Сохранить</button>' +
                    '<span id="w-msg" class="text-small" style="margin-left:.6rem"></span>' +
                '</div>' +
            '</div>';

        var eye = $('#w-eye');
        if (eye) eye.addEventListener('click', function() {
            var inp = $('#w-pass'); if (!inp) return;
            var show = inp.type === 'password';
            inp.type = show ? 'text' : 'password';
            eye.innerHTML = icon(show ? 'ic-eye' : 'ic-eye-off');
        });
        var save = $('#w-save');
        if (save) save.addEventListener('click', _save);

        // При смене диапазона перечитываем поля под этот band (SSID/пароль хранятся отдельно).
        var radios = document.querySelectorAll('input[name="wifi-band"]');
        radios.forEach(function(r) {
            r.addEventListener('change', function() {
                _band = this.value;
                var ssidEl = $('#w-ssid'), passEl = $('#w-pass'), secEl = $('#w-sec'), bwEl = $('#w-bw');
                // Форма показывает ВЫБРАННЫЙ диапазон: поля переключаются всегда,
                // внесённый вручную текст сбрасывается (детерминированное поведение).
                if (ssidEl) ssidEl.value = _currentSsid();
                if (passEl) passEl.value = _currentPass();
                if (secEl) secEl.innerHTML = _secOptions(_currentSec());
                if (bwEl) bwEl.innerHTML = _bwOptions(_band, _currentBw());
            });
        });
    }

    function _save() {
        var msg = $('#w-msg');
        var ssid = ($('#w-ssid') || {}).value || '';
        var pass = ($('#w-pass') || {}).value || '';
        var sec = ($('#w-sec') || {}).value || 'WPA2-PSK';
        var bandEl = document.querySelector('input[name="wifi-band"]:checked');
        var band = bandEl ? bandEl.value : _band;

        if (ssid.length < 1 || ssid.length > 32) {
            if (msg) { msg.textContent = 'Имя сети — 1–32 символа.'; msg.className = 'text-small text-danger'; }
            return;
        }
        if (sec !== 'OPEN' && (pass.length < 8 || pass.length > 63)) {
            if (msg) { msg.textContent = 'Пароль — 8–63 символа.'; msg.className = 'text-small text-danger'; }
            return;
        }

        var secNum = SEC_REV[sec] != null ? SEC_REV[sec] : 3;
        var bw = parseInt((($('#w-bw') || {}).value) || '2', 10);
        if (bw !== 1 && bw !== 2 && bw !== 3) bw = 2;
        // SSID выключенного диапазона: его имя, если оно достоверно отлично от
        // активного; при зеркале (одно уникальное имя) — дефолт того диапазона.
        var s = _settings || {};
        var otherDefault = DEFAULT_SSID[band === '2g' ? '5g' : '2g'];
        var otherStored = band === '2g' ? (s.WlanSSID_5G || (s.AP5G || {}).Ssid || '') : (s.WlanSSID || (s.AP2G || {}).Ssid || '');
        var otherSsid = (otherStored && _allSsids(s).length > 1 && otherStored !== ssid) ? otherStored : otherDefault;
        var apOn = { ApStatus: 1, Ssid: ssid, WpaKey: pass, SecurityMode: secNum, WpaType: 1, max_numsta: 32, Bandwidth: bw };
        var apOff = { ApStatus: 0, Ssid: otherSsid, WpaKey: pass, SecurityMode: secNum, WpaType: 1, max_numsta: 32, Bandwidth: bw };
        // Одинаковый SSID/пароль в обоих диапазонах — чтобы смена band'а сохраняла имя сети.
        var params = band === '2g'
            ? { action: 'apply', mode: '2g', AP2G: apOn, AP5G: apOff, AP2G_guest: { ApStatus: 0 }, AP5G_guest: { ApStatus: 0 } }
            : { action: 'apply', mode: '5g', AP2G: apOff, AP5G: apOn, AP2G_guest: { ApStatus: 0 }, AP5G_guest: { ApStatus: 0 } };

        if (msg) { msg.textContent = 'Применение… Wi-Fi перезапустится.'; msg.className = 'text-small'; }
        API.cgiPost('wifi.cgi', params).then(function() {
            if (msg) { msg.textContent = 'Сохранено. Переподключитесь к сети.'; msg.className = 'text-small text-success'; }
            setTimeout(_load, 9000);   // conf уже новый
            setTimeout(_load, 22000);  // после отложенного перезапуска hostapd (~15с): маркер актуализируется
        }).catch(function(e) {
            if (msg) { msg.textContent = 'Ошибка: ' + App.errorText(e); msg.className = 'text-small text-danger'; }
        });
    }

    // --- Расписание сна Wi-Fi (wifisleep.sh, ifconfig wlan0 down/up) ---
    function _loadWifiSleep() {
        var el = document.getElementById('wifi-sleep-card');
        if (!el) return;
        el.innerHTML = '<div class="card"><div class="page-loading"><div class="spinner"></div> Loading...</div></div>';
        API.cgiGet('wifi.cgi', { action: 'sleepget' }).then(function(r) {
            if (!el) return;
            el.innerHTML =
                '<div class="card">' +
                    '<h3>Расписание сна Wi-Fi</h3>' +
                    '<p class="text-small text-muted">В заданный интервал радио отключается (клиенты отваливаются, hostapd живёт). Экономия батареи в нерабочие часы.</p>' +
                    '<label style="display:flex;align-items:center;gap:.5rem;margin-bottom:.75rem">' +
                        '<input type="checkbox" id="ws-enable"' + (r.enabled ? ' checked' : '') + '> Включено' +
                    '</label>' +
                    '<div style="display:flex;gap:.5rem;align-items:center;flex-wrap:wrap">' +
                        '<span>с</span><input type="time" id="ws-start" value="' + escHtml(r.start || '01:00') + '">' +
                        '<span>до</span><input type="time" id="ws-end" value="' + escHtml(r.end || '07:00') + '">' +
                        '<button class="btn-primary" id="ws-save">Сохранить</button>' +
                    '</div>' +
                    '<div id="ws-status" style="margin-top:.5rem;font-size:.9rem"></div>' +
                '</div>';
            var btn = el.querySelector('#ws-save');
            if (btn) btn.addEventListener('click', function() {
                var st = el.querySelector('#ws-status');
                if (st) st.textContent = 'Сохранение…';
                API.cgiPost('wifi.cgi', {
                    action: 'sleepset',
                    enabled: el.querySelector('#ws-enable').checked ? 1 : 0,
                    start: el.querySelector('#ws-start').value || '01:00',
                    end: el.querySelector('#ws-end').value || '07:00'
                }).then(function() {
                    if (st) st.textContent = 'Сохранено.';
                }).catch(function(e) {
                    if (st) st.textContent = 'Ошибка: ' + App.errorText(e);
                });
            });
        }).catch(function(e) {
            if (el) el.innerHTML = '<div class="card"><p class="text-danger">' + escHtml(App.errorText(e)) + '</p></div>';
        });
    }

    App.registerPage('wifi', renderWifi);
})();
