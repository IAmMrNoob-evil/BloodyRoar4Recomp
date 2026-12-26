#!/bin/bash
# Prints part of a script listing in short form. usage: lst.sh SCRIPT FROM TO   (hex offsets, e.g. lst.sh g_title 07e58 08a44)
awk -v a="$2" -v b="$3" '{k=$1; sub(/^@/,"",k); sub(/:$/,"",k)} k ~ /^[0-9a-f]+$/ {while (length(k)<5) k="0" k; on=(k>=a && k<b)} on' "$(dirname "$0")/../../extracted/seqdis/$1.txt" |
 grep -v '^$' | cut -c1-${W:-125} | sed 's/0x7FFFFF/v/g; s/      00 00 |/ |/; s/  ; from.*//'
