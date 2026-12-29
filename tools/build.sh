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
idf.py -B "$dir" -D "MC_ATLAS=${MC_ATLAS:-}" -D "SDKCONFIG=$PWD/$dir/sdkconfig" -D "SDKCONFIG_DEFAULTS=$defaults" build
(cd "$dir" && esptool.py --chip esp32s3 merge_bin -o "esp-mc-$panel.bin" @flash_args)
# Fail CI on a stale panel profile or a silently ignored memory setting.
grep -qx CONFIG_SPIRAM_MODE_OCT=y "$dir/sdkconfig"
grep -qx CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y "$dir/sdkconfig"
if [ "$panel" = landscape ]; then
    grep -qx CONFIG_MC_LANDSCAPE=y "$dir/sdkconfig"
else
    grep -qx '# CONFIG_MC_LANDSCAPE is not set' "$dir/sdkconfig"
fi
