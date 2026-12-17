#!/bin/bash
# ./sp.sh 'байты' сколько_ждать_максимум
# Пример: ./sp.sh '\x82\x16\x20' 20
dev=/dev/ttyACM0
stty -F $dev raw -echo
exec 3<>$dev
printf "$1" >&3
# dd bs=1 пишет каждый байт сразу (без stdio-буфера), поэтому если
# ответ короче запрошенного и timeout убивает чтение — принятое не теряется.
timeout 0.5 dd bs=1 count="$2" <&3 2>/dev/null | xxd
