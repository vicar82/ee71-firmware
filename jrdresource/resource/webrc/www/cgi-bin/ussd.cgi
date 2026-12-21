#!/bin/sh
# ussd.cgi — USSD-запросы через AT+CUSD.
# POST {action:"send", cmd:"*102#"} -> {ok, response, dcs}
# Ответ сети может прийти через 1-5 с после OK — читаем окном 8 с.
echo "Content-Type: application/json"
echo ""

. /jrd-resource/resource/webrc/www/cgi-bin/lib/cgi-common.sh

AT_DEV=/dev/smd7
[ ! -c "$AT_DEV" ] && AT_DEV=/dev/smd11
[ ! -c "$AT_DEV" ] && { printf '{"ok":false,"error":"no AT device"}'; exit 0; }

case "$REQUEST_METHOD" in
GET)
    ACTION="${QUERY_STRING%%&*}"
    ACTION="${ACTION#action=}"
    ;;
POST)
    csrf_check
    read -r BODY
    ACTION=$(printf '%s' "$BODY" | jq -r '.action // empty')
    ;;
esac

case "$ACTION" in
send)
    CMD=$(printf '%s' "$BODY" | jq -r '.cmd // empty' | tr -d ' \r\n')
    case "$CMD" in
        *[!0-9*#]*|'') printf '{"ok":false,"error":"bad code: digits, * and # only"}'; exit 0 ;;
    esac
    [ "${#CMD}" -gt 24 ] && { printf '{"ok":false,"error":"code too long"}'; exit 0; }

    OUT=$(run_timeout 8 sh -c '
        exec 3<>"$1" || exit 1
        printf "AT+CUSD=1,\"%s\",15\r" "$2" >&3
        exec cat <&3
    ' ussd_at "$AT_DEV" "$CMD" 2>/dev/null | head -c 4096)

    LINE=$(printf '%s' "$OUT" | tr -d '\r' | grep '^+CUSD:' | head -1)
    if [ -z "$LINE" ]; then
        ERR=$(printf '%s' "$OUT" | tr -d '\r' | grep -E '^(ERROR|\+CMS ERROR|\+CME ERROR)' | head -1)
        if [ -n "$ERR" ]; then
            jq -n --arg e "$ERR" '{ok:false, error:$e}'
        else
            # нет ни ответа, ни ошибки в окне — сеть молчит
            jq -n '{ok:false, error:"no response within 8s"}'
        fi
        exit 0
    fi

    # +CUSD: <m>,"<payload>",<dcs>  (payload может отсутствовать)
    M=$(printf '%s' "$LINE" | sed -n 's/^+CUSD: \([0-9]\).*/\1/p')
    DCS=$(printf '%s' "$LINE" | sed -n 's/.*,\([0-9]\+\)$/\1/p')
    PAYLOAD=$(printf '%s' "$LINE" | sed -n 's/^+CUSD: [0-9],*"\(.*\)",[0-9]\+$/\1/p')

    # DCS 72/73 = UCS2 hex -> UTF-8 (русские ответы операторов)
    if [ "$DCS" = "72" ] || [ "$DCS" = "73" ]; then
        PAYLOAD=$(printf '%s' "$PAYLOAD" | awk '
            function h2d(s,  i,c,v){ s=tolower(s); v=0
                for(i=1;i<=length(s);i++){ c=index("0123456789abcdef",substr(s,i,1))
                    if(!c) return -1; v=v*16+c-1 } return v }
            { out=""
              for(i=1;i+3<=length($0);i+=4){
                  v=h2d(substr($0,i,4)); if(v<0) continue
                  if(v<128) out=out sprintf("%c",v)
                  else if(v<2048) out=out sprintf("%c%c",192+int(v/64),128+(v%64))
                  else out=out sprintf("%c%c%c",224+int(v/4096),128+(int(v/64)%64),128+(v%64))
              }
              printf "%s", out }' 2>/dev/null)
    fi

    jq -n --arg r "$PAYLOAD" --argjson m "${M:-0}" --argjson d "${DCS:-15}" \
        '{ok:true, response:$r, status:$m, dcs:$d}'
    ;;

cancel)
    OUT=$(run_timeout 4 sh -c '
        exec 3<>"$1" || exit 1
        printf "AT+CUSD=2\r" >&3
        exec cat <&3
    ' ussd_at "$AT_DEV" 2>/dev/null | head -c 512)
    printf '%s' "$OUT" | grep -q 'OK' \
        && jq -n '{ok:true}' \
        || jq -n '{ok:false, error:"cancel failed"}'
    ;;

*)
    printf '{"ok":false,"error":"unknown action"}'
    ;;
esac
exit 0
