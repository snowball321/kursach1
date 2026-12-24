#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
image="zachetka:1.0.3"
volume="${ZACHETKA_VOLUME:-zachetka-data-$(id -u)}"

fail() { printf '%s\n' "$*" >&2; exit 1; }
command -v docker >/dev/null || fail 'Установите Docker Engine.'
docker info >/dev/null || fail 'Запустите Docker и проверьте доступ к нему для текущего пользователя.'
command -v xauth >/dev/null || fail 'Установите xauth (sudo apt install xauth).'
[[ ${DISPLAY:-} =~ ^(unix)?:([0-9]+)(\.[0-9]+)?$ ]] || fail 'Откройте терминал на рабочем столе Linux с X11 или XWayland.'
socket="/tmp/.X11-unix/X${BASH_REMATCH[2]}"
[[ -S $socket ]] || fail "Нет графического сокета $socket. Проверьте X11 или XWayland."
[[ $volume =~ ^[[:alnum:]][[:alnum:]_.-]+$ ]] || fail 'Некорректное имя тома Docker.'

if ! docker image inspect "$image" >/dev/null 2>&1; then
    if [[ -f zachetka.tar ]]; then
        docker load --input zachetka.tar
    elif [[ -f Dockerfile ]]; then
        docker build -t "$image" .
    else
        fail 'Поместите zachetka.tar рядом со start.sh.'
    fi
fi

# Одна сессия X11. Не передаём в контейнер домашнюю папку и весь файл Xauthority.
umask 077
tmp=$(mktemp -d)
trap 'rm -f -- "$tmp/cookie"; rmdir -- "$tmp"' EXIT
touch "$tmp/cookie"
xauth nlist "$DISPLAY" | sed 's/^..../ffff/' | xauth -f "$tmp/cookie" nmerge -
[[ -s $tmp/cookie ]] || fail 'Не найден ключ X11. Запускайте скрипт из своего графического сеанса без sudo.'
# Каталог доступен только владельцу. Контейнер читает единственный файл от другого UID.
chmod 0444 "$tmp/cookie"

docker run --rm --init --pull=never --network none --read-only \
    --security-opt no-new-privileges --cap-drop ALL \
    --tmpfs /tmp:rw,nosuid,nodev,mode=1777 \
    --mount "type=volume,src=$volume,dst=/data" \
    --mount "type=bind,src=$socket,dst=$socket,readonly" \
    --mount "type=bind,src=$tmp/cookie,dst=/home/journal/.Xauthority,readonly" \
    -e DISPLAY -e XAUTHORITY=/home/journal/.Xauthority -e QT_QPA_PLATFORM=xcb \
    "$image"
