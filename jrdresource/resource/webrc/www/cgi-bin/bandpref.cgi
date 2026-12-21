#!/bin/sh
# bandpref.cgi — реально используемые LTE-диапазоны для страницы Bands.
# Данные берутся у signal.cgi (AT$QCRSRP? -> EARFCN -> band); схема ответа —
# контракт src/www/js/pages/bands.js: {ok, live[], ca, cells, cells_list[]}.
# GET-only, CSRF не нужен (как в signal.cgi).
echo "Content-Type: application/json"
echo ""

. /jrd-resource/resource/webrc/www/cgi-bin/lib/cgi-common.sh

ACTION="${QUERY_STRING%%&*}"
ACTION="${ACTION#action=}"

case "$ACTION" in
get)
    _out=$(QUERY_STRING="action=ca" /jrd-resource/resource/webrc/www/cgi-bin/signal.cgi </dev/null | sed -n '/^{/,$p')
    if ! printf '%s' "$_out" | jq -e . >/dev/null 2>&1; then
        printf '{"error":"CA data unavailable"}'
        exit 0
    fi
    printf '%s' "$_out" | jq '{ok:true, live:(.bands // []), ca:(.ca // false), cells:((.cells // []) | length), cells_list:(.cells // [])}'
    ;;
*)
    printf '{"error":"unknown action"}'
    ;;
esac
