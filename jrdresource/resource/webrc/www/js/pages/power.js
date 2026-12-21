;(function() {
    'use strict';
    var $ = App.$, $$ = App.$$, icon = App.icon, escHtml = App.escHtml;
    var t = function(k) { return (window.I18n && I18n.t(k)) || k; };
    var _timer = null;

    // Простейший SVG-график истории тока (без uPlot — точек мало, ось времени
    // нелинейная после перезагрузки, честнее рисовать сами).
    function renderGraph(points) {
        if (!points || points.length < 2) return '<p class="text-muted">' + t('power.hist-wait') + '</p>';
        var w = 640, h = 140, pad = 8;
        var mas = points.map(function(p) { return p[1]; });
        var max = Math.max.apply(null, mas.concat([50]));
        var min = Math.min.apply(null, mas.concat([0]));
        var span = (max - min) || 1;
        var step = (w - 2 * pad) / (points.length - 1);
        var pts = points.map(function(p, i) {
            var x = pad + i * step;
            var y = h - pad - ((p[1] - min) / span) * (h - 2 * pad);
            return x.toFixed(1) + ',' + y.toFixed(1);
        }).join(' ');
        return '<svg viewBox="0 0 ' + w + ' ' + h + '" style="width:100%;height:auto">' +
            '<polyline points="' + pts + '" fill="none" stroke="currentColor" stroke-width="1.5"/>' +
            '<text x="' + pad + '" y="' + (pad + 8) + '" font-size="9">' + max + ' mA</text>' +
            '<text x="' + pad + '" y="' + (h - pad) + '" font-size="9">' + min + ' mA</text>' +
            '</svg>';
    }

    function loadHist() {
        return API.cgiGet('power.cgi', { action: 'hist' }).then(function(r) {
            var el = $('#power-graph');
            if (el) el.innerHTML = renderGraph(r.points || []);
        }).catch(function() {});
    }

    function loadSnap() {
        return API.cgiGet('power.cgi', { action: 'snap' }).then(function(s) {
            function set(id, v) { var e = $(id); if (e) e.textContent = v; }
            set('#power-ma', s.ma + ' mA');
            set('#power-mv', (s.mv / 1000).toFixed(3) + ' V');
            set('#power-mw', s.mw + ' mW');
            set('#power-cap', (s.cap || '—') + '%');
            set('#power-status', s.on_battery ? t('power.battery') : (s.status || 'USB'));
            var badge = $('#power-src');
            if (badge) badge.className = 'badge ' + (s.on_battery ? 'badge-warn' : 'badge-ok');
        }).catch(function() {});
    }

    function loadCharger() {
        return API.cgiGet('charger.cgi', { action: 'get' }).then(function(c) {
            var e;
            e = $('#chg-limit'); if (e) e.value = c.limit_ma;
            e = $('#chg-poll'); if (e) e.value = c.poll_s;
            e = $('#chg-keep'); if (e) e.checked = !!c.keep;
        }).catch(function() {});
    }

    function saveCharger() {
        var msg = $('#chg-msg');
        if (msg) msg.textContent = t('common.loading');
        API.cgiPost('charger.cgi', {
            action: 'set',
            limit_ma: parseInt(($('#chg-limit') || {}).value || '500', 10),
            poll_s: parseInt(($('#chg-poll') || {}).value || '10', 10),
            keep: ($('#chg-keep') && $('#chg-keep').checked) ? 1 : 0
        }).then(function(r) {
            if (msg) msg.textContent = r.ok ? t('power.chg-saved') : ('Error: ' + (r.error || '?'));
            loadCharger();
        }).catch(function(e) {
            if (msg) msg.textContent = 'Error: ' + (e.message || e);
        });
    }

    function loadCl() {
        return API.cgiGet('power.cgi', { action: 'clget' }).then(function(c) {
            var e;
            e = $('#cl-en'); if (e) e.checked = !!c.enabled;
            e = $('#cl-hi'); if (e) e.value = c.hi;
            e = $('#cl-lo'); if (e) e.value = c.lo;
            e = $('#cl-state');
            if (e) e.textContent = c.cap + '% · ' + c.status + (c.ch_off ? ' · ' + t('power.cl-off') : '');
        }).catch(function() {});
    }

    function saveCl() {
        var msg = $('#cl-msg');
        if (msg) msg.textContent = t('common.loading');
        API.cgiPost('power.cgi', {
            action: 'clset',
            enabled: ($('#cl-en') && $('#cl-en').checked) ? 1 : 0,
            hi: parseInt(($('#cl-hi') || {}).value || '80', 10),
            lo: parseInt(($('#cl-lo') || {}).value || '70', 10)
        }).then(function(r) {
            if (msg) msg.textContent = r.ok ? t('power.cl-saved') : ('Error: ' + (r.error || '?'));
            loadCl();
        }).catch(function(e) {
            if (msg) msg.textContent = 'Error: ' + (e.message || e);
        });
    }

    function renderPower(container) {
        container.innerHTML =
            '<h2>' + t('nav.power') + '</h2>' +
            '<div class="card"><div class="stat-grid">' +
            '<div class="stat-row"><span class="label">' + t('power.source') + '</span><span class="value" id="power-src"><span id="power-status">—</span></span></div>' +
            '<div class="stat-row"><span class="label">' + t('power.current') + '</span><span class="value text-mono" id="power-ma">—</span></div>' +
            '<div class="stat-row"><span class="label">' + t('power.voltage') + '</span><span class="value text-mono" id="power-mv">—</span></div>' +
            '<div class="stat-row"><span class="label">' + t('power.power') + '</span><span class="value text-mono" id="power-mw">—</span></div>' +
            '<div class="stat-row"><span class="label">' + t('power.charge') + '</span><span class="value text-mono" id="power-cap">—</span></div>' +
            '</div>' +
            '<p class="text-small text-muted" style="margin-top:8px">' + t('power.hint') + '</p>' +
            '</div>' +
            '<div class="card"><h3>' + t('power.hist') + '</h3><div id="power-graph">…</div></div>' +
            '<div class="card"><h3>' + t('power.charger') + '</h3>' +
            '<div class="stat-row"><span class="label">' + t('power.chg-limit') + '</span>' +
            '<input type="number" id="chg-limit" min="100" max="3200" step="100" style="width:120px"></div>' +
            '<div class="stat-row"><span class="label">' + t('power.chg-poll') + '</span>' +
            '<input type="number" id="chg-poll" min="5" max="600" step="5" style="width:120px"></div>' +
            '<div class="switch-row"><span class="switch-row-label">' + t('power.chg-keep') + '</span>' +
            '<label class="switch"><input type="checkbox" id="chg-keep"><span class="slider"></span></label></div>' +
            '<p class="text-small text-muted">' + t('power.chg-note') + '</p>' +
            '<div class="form-actions"><button id="chg-save">' + t('common.save') + '</button>' +
            '<span id="chg-msg" class="text-small" style="margin-left:10px"></span></div>' +
            '</div>' +
            '<div class="card"><h3>' + t('power.cl-title') + '</h3>' +
            '<div class="switch-row"><span class="switch-row-label">' + t('power.cl-en') + '</span>' +
            '<label class="switch"><input type="checkbox" id="cl-en"><span class="slider"></span></label></div>' +
            '<div class="stat-row"><span class="label">' + t('power.cl-hi') + '</span>' +
            '<input type="number" id="cl-hi" min="35" max="100" step="5" style="width:100px"></div>' +
            '<div class="stat-row"><span class="label">' + t('power.cl-lo') + '</span>' +
            '<input type="number" id="cl-lo" min="30" max="95" step="5" style="width:100px"></div>' +
            '<p class="text-small text-muted">' + t('power.cl-note') + '</p>' +
            '<p class="text-small text-mono" id="cl-state" style="margin:6px 0">—</p>' +
            '<div class="form-actions"><button id="cl-save">' + t('common.save') + '</button>' +
            '<span id="cl-msg" class="text-small" style="margin-left:10px"></span></div>' +
            '</div>';

        loadSnap();
        loadHist();
        loadCharger();
        loadCl();
        var sv = $('#chg-save');
        if (sv) sv.addEventListener('click', saveCharger);
        var clsv = $('#cl-save');
        if (clsv) clsv.addEventListener('click', saveCl);
        if (_timer) clearInterval(_timer);
        _timer = setInterval(function() {
            if (!$('#power-ma')) { clearInterval(_timer); _timer = null; return; }
            loadSnap();
        }, 5000);
    }

    App.registerPage('power', renderPower);
    App.setCleanup(function() {
        if (_timer) { clearInterval(_timer); _timer = null; }
    });
})();
