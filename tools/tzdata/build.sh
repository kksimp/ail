#!/bin/sh
# Regenerates tools/tzdata/zones from tzdata.zi (IANA tz database, public domain) as slim TZif files.
# Windows has no system zone files, so tz.offset reads these (std.tz.3, ADR 0448).
# To update: replace tzdata.zi with the new release's file, run this, commit both.
# Needs zic 2026b or newer: an older one keeps daylight time for America/Ojinaga from 2022-10-30 to 2022-11-06.
set -e
here=$(cd "$(dirname "$0")" && pwd)
rm -rf "$here/zones"
zic -b slim -d "$here/zones" "$here/tzdata.zi"
if zdump -v -c 2022,2023 "$here/zones/America/Ojinaga" | grep -q CDT; then
    echo "tzdata: this zic is too old (needs 2026b or newer); zones/ is wrong, restore it with git" >&2
    exit 1
fi
