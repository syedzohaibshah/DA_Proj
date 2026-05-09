#!/usr/bin/env bash
# Download FIMI benchmark datasets: connect, chess, accidents.
# Source: http://fimi.uantwerpen.be/data/
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DATA="$HERE/../data"
mkdir -p "$DATA"
cd "$DATA"

BASE="http://fimi.uantwerpen.be/data"

fetch() {
    local name="$1"
    local archive="$2"
    if [ -f "$name.dat" ]; then
        echo "[skip] $name.dat already present"
        return
    fi
    echo "[fetch] $archive"
    curl -fLO "$BASE/$archive"
    case "$archive" in
        *.gz) gunzip -f "$archive" ;;
        *.zip) unzip -o "$archive" && rm -f "$archive" ;;
    esac
}

fetch chess     chess.dat
fetch connect   connect.dat
fetch accidents accidents.dat

ls -lh "$DATA"
