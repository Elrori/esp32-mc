#!/usr/bin/env bash
set -eu
panel=${1:-square}
case "$panel" in
    square) defaults=sdkconfig.defaults ;;
    landscape) defaults="sdkconfig.defaults;sdkconfig.landscape" ;;
    *) echo "usage: bash tools/build.sh square|landscape" >&2; exit 2 ;;
esac
dir="build-$panel"
mkdir -p "$dir"
idf.py -B "$dir" -D "SDKCONFIG=$PWD/$dir/sdkconfig" -D "SDKCONFIG_DEFAULTS=$defaults" build
(cd "$dir" && esptool.py --chip esp32s3 merge_bin -o "esp-mc-$panel.bin" @flash_args)
