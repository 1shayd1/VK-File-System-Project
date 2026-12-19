#!/usr/bin/env bash
set -uo pipefail

SEND=0
[ "${1:-}" = "--send" ] && SEND=1

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VKFS="$ROOT/vkfs"
MNT="$(mktemp -d /tmp/vkfs-test-mnt.XXXXXX)"
TMP="$(mktemp -d /tmp/vkfs-test-tmp.XXXXXX)"
PASS=0
FAIL=0
SKIP=0

[ -x "$VKFS" ] || { echo "Нет $VKFS — сначала выполните make" >&2; exit 1; }

cleanup() {
    fusermount3 -u "$MNT" 2>/dev/null
    [ -n "${PID:-}" ] && wait "$PID" 2>/dev/null
    rmdir "$MNT" 2>/dev/null
    rm -rf "$TMP"
}
trap cleanup EXIT

ok()   { printf '  ✅ %s\n' "$1"; PASS=$((PASS + 1)); }
bad()  { printf '  ❌ %s\n' "$1"; FAIL=$((FAIL + 1)); }
skip() { printf '  ⏭  %s\n' "$1"; SKIP=$((SKIP + 1)); }

check() {
    local desc=$1; shift
    if "$@" >/dev/null 2>&1; then ok "$desc"; else bad "$desc"; fi
}

check_fails() {
    local desc=$1; shift
    if "$@" >/dev/null 2>&1; then bad "$desc"; else ok "$desc"; fi
}

echo "Монтирую vkfs в $MNT …"
"$VKFS" -f -s "$MNT" 2>"$TMP/vkfs.log" &
PID=$!

for _ in $(seq 1 60); do
    [ -d "$MNT/messages" ] && break
    if ! kill -0 "$PID" 2>/dev/null; then
        echo "vkfs завершился при старте:"; cat "$TMP/vkfs.log"; exit 1
    fi
    sleep 1
done
[ -d "$MNT/messages" ] || { echo "vkfs не смонтировался за 60 секунд"; cat "$TMP/vkfs.log"; exit 1; }

if [ -n "${DIALOG:-}" ]; then
    D="$MNT/messages/$DIALOG"
else
    D="$MNT/messages/$(ls -1 "$MNT/messages" | head -n 1)"
fi
echo "Диалог для проверок: $(basename "$D")"
echo

echo "== Структура"
check "1. в корне есть папка messages"          test -d "$MNT/messages"
check "2. в корне есть папка wall"              test -d "$MNT/wall"
check "3. в messages есть хотя бы один диалог"  test -n "$(ls -A "$MNT/messages")"
check "4. в диалоге есть history.txt"           test -f "$D/history.txt"
check "5. в диалоге есть new.txt"               test -f "$D/new.txt"
check "6. в диалоге есть папка photos"          test -d "$D/photos"
check "7. в wall есть new.txt"                  test -f "$MNT/wall/new.txt"

echo "== Чтение"
check "8. history.txt читается и не пустой"     test -s "$D/history.txt"

size_stat=$(stat -c %s "$D/history.txt" 2>/dev/null || echo -1)
size_read=$(wc -c < "$D/history.txt" 2>/dev/null || echo -2)
if [ "$size_stat" = "$size_read" ]; then
    ok "9. размер history.txt в stat совпадает с прочитанным ($size_read байт)"
else
    bad "9. размер history.txt: stat=$size_stat, прочитано=$size_read"
fi

if [ "$(wc -c < "$D/new.txt" 2>/dev/null)" = "0" ]; then
    ok "10. new.txt при чтении пустой"
else
    bad "10. new.txt при чтении пустой"
fi

echo "== Ошибки и права"
check_fails "11. несуществующий диалог не находится"      test -e "$MNT/messages/__no_such_dialog__"
check_fails "12. несуществующий файл в диалоге не находится" test -e "$D/__no_such_file__"
check_fails "13. history.txt нельзя перезаписать"         sh -c 'echo test > "$1"' _ "$D/history.txt"
check_fails "14. в диалоге нельзя создать не-картинку"     sh -c 'echo test > "$1"' _ "$D/__test__.txt"

echo "== Фото"
check "15. папка photos читается" ls "$D/photos"
first_photo=$(ls -1 "$D/photos" 2>/dev/null | head -n 1)
if [ -n "$first_photo" ]; then
    if cp "$D/photos/$first_photo" "$TMP/photo.jpg" 2>/dev/null && [ -s "$TMP/photo.jpg" ]; then
        mime=$(file -b --mime-type "$TMP/photo.jpg")
        if [ "$mime" = "image/jpeg" ]; then
            ok "16. фото скачивается и это JPEG ($(stat -c %s "$TMP/photo.jpg") байт)"
        else
            bad "16. скачанный файл не JPEG: $mime"
        fi
    else
        bad "16. фото $first_photo не скачалось"
    fi
else
    skip "16. в диалоге нет фото — скачивание не проверить"
fi

echo "== Отправка"
if [ "$SEND" -eq 1 ]; then
    msg="vkfs test $(date +%s)"
    if sh -c 'echo "$1" > "$2"' _ "$msg" "$D/new.txt" 2>/dev/null; then
        ok "17. echo > new.txt завершился без ошибки"
        found=0
        for _ in 1 2 3; do
            grep -qF "$msg" "$D/history.txt" 2>/dev/null && { found=1; break; }
            sleep 2
        done
        if [ "$found" -eq 1 ]; then
            ok "18. отправленное сообщение появилось в history.txt"
        else
            bad "18. отправленное сообщение не появилось в history.txt"
        fi
    else
        bad "17. echo > new.txt вернул ошибку"
        skip "18. проверка истории пропущена"
    fi

    if sh -c 'echo "$1" > "$2"' _ "vkfs test post $(date +%s)" "$MNT/wall/new.txt" 2>/dev/null; then
        ok "19. пост на стену опубликован (удалите его вручную)"
    else
        bad "19. echo > wall/new.txt вернул ошибку"
    fi
else
    skip "17–19. отправка не проверялась (запустите с --send)"
fi

echo
echo "Итого: ✅ $PASS   ❌ $FAIL   ⏭  $SKIP"
if [ "$FAIL" -gt 0 ]; then
    echo "Лог vkfs:"; cat "$TMP/vkfs.log"
    exit 1
fi
exit 0