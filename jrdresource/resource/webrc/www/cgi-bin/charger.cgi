#!/bin/sh
# charger.cgi — charger_limit settings (get/set). POST actions require CSRF.
echo "Content-Type: application/json"
echo "Cache-Control: no-store"
echo ""

. /jrd-resource/resource/webrc/www/cgi-bin/lib/cgi-common.sh

CONF=/etc/default/charger_limit
INIT=/etc/init.d/charger_limit

BODY=""
if [ "$REQUEST_METHOD" = "POST" ]; then
    csrf_check
    BODY=$(cat)
    ACTION=$(echo "$BODY" | jq -r '.action // empty')
else
    ACTION="${QUERY_STRING%%&*}"
    ACTION="${ACTION#action=}"
fi

_read_conf() {
    L=500; P=10; K=1
    [ -f "$CONF" ] && . "$CONF"
    L=${CHARGER_INPUT_LIMIT_MA:-500}
    P=${CHARGER_POLL_SECONDS:-10}
    K=${CHARGER_KEEP_CHARGING_ENABLED:-1}
}

case "$ACTION" in
get)
    _read_conf
    jq -n --argjson l "$L" --argjson p "$P" --argjson k "$K" \
        '{"ok":true,"limit_ma":$l,"poll_s":$p,"keep":$k}'
    ;;
set)
    L=$(echo "$BODY" | jq -r '.limit_ma // empty')
    P=$(echo "$BODY" | jq -r '.poll_s // empty')
    K=$(echo "$BODY" | jq -r '.keep // empty')
    case "$L" in *[!0-9]*|"") json_err "invalid limit_ma"; exit 0 ;; esac
    case "$P" in *[!0-9]*|"") json_err "invalid poll_s"; exit 0 ;; esac
    case "$K" in 0|1) ;; *) json_err "invalid keep" exit 0 ;; esac
    [ "$L" -lt 100 ] && L=100
    [ "$L" -gt 3200 ] && L=3200
    [ "$P" -lt 5 ] && P=5
    [ "$P" -gt 600 ] && P=600
    if [ -f "$CONF" ]; then
        sed -i "s/^CHARGER_INPUT_LIMIT_MA=.*/CHARGER_INPUT_LIMIT_MA=$L/" "$CONF"
        sed -i "s/^CHARGER_POLL_SECONDS=.*/CHARGER_POLL_SECONDS=$P/" "$CONF"
        sed -i "s/^CHARGER_KEEP_CHARGING_ENABLED=.*/CHARGER_KEEP_CHARGING_ENABLED=$K/" "$CONF"
    fi
    "$INIT" restart >/dev/null 2>&1 &
    jq -n --argjson l "$L" --argjson p "$P" --argjson k "$K" \
        '{"ok":true,"limit_ma":$l,"poll_s":$p,"keep":$k}'
    ;;
*)
    json_err "unknown action"
    ;;
esac
exit 0
