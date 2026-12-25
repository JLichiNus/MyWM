#!/usr/bin/env bash
set -euo pipefail

wm=$1
ctl=$2
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT

export HOME="$scratch/home"
export XDG_CONFIG_HOME="$scratch/config"
export XDG_CONFIG_DIRS="$scratch/config-system"
export XDG_RUNTIME_DIR="$scratch/runtime"
unset MYWM_CONFIG MYWM_INSTANCE_SIGNATURE

mkdir -p "$HOME/.config/mywm" "$XDG_CONFIG_HOME"/{hypr,mywm} "$XDG_CONFIG_DIRS/mywm"
mkdir -m 700 "$XDG_RUNTIME_DIR"
printf 'hl.config({})\n' > "$HOME/.config/mywm/mywm.lua"
cp "$HOME/.config/mywm/mywm.lua" "$XDG_CONFIG_DIRS/mywm/mywm.lua"
export HYPRLAND_CONFIG="$XDG_CONFIG_HOME/hypr/hyprland.lua"
printf 'invalid lua config\n' > "$HYPRLAND_CONFIG"
export HYPRLAND_INSTANCE_SIGNATURE=hyprland_1_1

mkdir -p "$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE"
printf '%s\nwayland-1\n' "$$" > "$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/hyprland.lock"

"$wm" --verify-config
cp "$HYPRLAND_CONFIG" "$XDG_CONFIG_HOME/mywm/mywm.lua"
if "$wm" --verify-config; then
    echo 'MyWM accepted an invalid config in XDG_CONFIG_HOME' >&2
    exit 1
fi
MYWM_CONFIG="$HOME/.config/mywm/mywm.lua" "$wm" --verify-config
MYWM_CONFIG="$HYPRLAND_CONFIG" "$wm" --verify-config --config "$HOME/.config/mywm/mywm.lua"
rm -- "$XDG_CONFIG_HOME/mywm/mywm.lua"
cp "$HYPRLAND_CONFIG" "$XDG_CONFIG_DIRS/mywm/mywm.lua"
env -u XDG_CONFIG_HOME "$wm" --verify-config
[[ ! -e "$HOME/.config/.config" ]]

[[ "$("$ctl" -j instances)" == $'[\n]' ]]
mkdir -p "$XDG_RUNTIME_DIR/mywm/mywm_2_2"
printf '%s\nwayland-mywm-1\n' "$$" > "$XDG_RUNTIME_DIR/mywm/mywm_2_2/mywm.lock"
instances=$("$ctl" instances)
[[ "$instances" == *'instance mywm_2_2:'* && "$instances" != *"$HYPRLAND_INSTANCE_SIGNATURE"* ]]
