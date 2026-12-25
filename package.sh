#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
image=zachetka:1.0.4
docker build -t "$image" .
arch=$(docker image inspect --format '{{.Architecture}}' "$image")
mkdir -p dist
work=$(mktemp -d)
trap 'rm -f -- "$work/zachetka.tar" "$work/start.sh" "$work/RUN.txt" "$work/bundle"; rmdir -- "$work"' EXIT
cp start.sh RUN.txt "$work/"
docker save --output "$work/zachetka.tar" "$image"
tar -C "$work" -czf "$work/bundle" start.sh RUN.txt zachetka.tar
file="dist/zachetka-linux-$arch.tar.gz"
mv "$work/bundle" "$file"
sha256sum "$file"
