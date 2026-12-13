#!/bin/bash
# ./sp.sh 'байты' сколько_ждать
dev=/dev/ttyACM0
stty -F $dev raw -echo
exec 3<>$dev
printf "$1" >&3
timeout 0.5 head -c "$2" <&3 | xxd
