#!/usr/bin/env bash
# GitHub Ubuntu runners only. All engine packages are provided by Ubuntu.
set -euo pipefail
LSG_APT_SOURCES="${RUNNER_TEMP:?}/lsg-apt-sources"
mkdir -p "$LSG_APT_SOURCES"
for LSG_APT_SOURCE in /etc/apt/sources.list /etc/apt/sources.list.d/ubuntu.sources /etc/apt/sources.list.d/ubuntu.list; do
    if [[ -f "$LSG_APT_SOURCE" ]]; then
        cp "$LSG_APT_SOURCE" "$LSG_APT_SOURCES/$(basename "$LSG_APT_SOURCE")"
    fi
done
# Preserve signature verification and fail on missing official sources.
test -n "$(find "$LSG_APT_SOURCES" -type f -print -quit)"
LSG_APT_OPTIONS=(-o "Dir::Etc::sourcelist=/dev/null" -o "Dir::Etc::sourceparts=$LSG_APT_SOURCES")
sudo apt-get "${LSG_APT_OPTIONS[@]}" update -qq
sudo apt-get "${LSG_APT_OPTIONS[@]}" install -y "$@"
