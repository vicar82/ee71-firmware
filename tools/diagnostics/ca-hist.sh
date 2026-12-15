#!/bin/sh
# ca-history: минутный снимок CA-агрегации -> /cache/logs/ca-history.csv
# Формат: ts,ncarriers,bands(3+7+20),rsrp_pcc,rsrp_scc1,rsrp_scc2
L=/cache/logs/ca-history.csv
J=/cache/logs/ca.json
[ -f "$J" ] || exit 0
[ -f "$L" ] && [ "$(wc -c < "$L" 2>/dev/null)" -gt 800000 ] && rm -f "$L"
sleep 20
line=$(/usr/bin/jq -r "[(.cells|length),(.cells|map(.band|tostring)|join(\"+\")),(.cells[0].rsrp // \"na\"),(.cells[1].rsrp // \"na\"),(.cells[2].rsrp // \"na\")]|map(tostring)|join(\",\")" "$J" 2>/dev/null)
case "$line" in
  *,*,*,*,*,*) echo "$(date +%s),$line" >> "$L" ;;
esac
exit 0
