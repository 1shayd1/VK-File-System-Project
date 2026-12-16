#!/usr/bin/env bash
# Проверка, какие методы VK API доступны с токеном сообщества.
# Запуск:  ./scripts/probe_api.sh           — только чтение
#          ./scripts/probe_api.sh --write   — ещё и запись (создаёт/правит/удаляет тестовый пост,
#                                              отправляет тестовое сообщение)
#
# set -e намеренно НЕ стоит: ошибка одного метода не должна останавливать остальные проверки.
set -uo pipefail

TOKEN_FILE="${VKFS_GROUP_TOKEN:-$HOME/.config/vkfs/group_token}"
API="https://api.vk.ru/method"
V="5.199"
WRITE=0
[ "${1:-}" = "--write" ] && WRITE=1

command -v jq >/dev/null || { echo "Нужен jq: sudo pacman -S jq" >&2; exit 1; }
[ -r "$TOKEN_FILE" ]     || { echo "Нет файла с токеном: $TOKEN_FILE" >&2; exit 1; }
TOKEN=$(<"$TOKEN_FILE")

# call METHOD [ключ=значение ...] — POST-запрос; токен идёт в теле, а не в URL
call() {
    local method=$1; shift
    local args=()
    for kv in "$@"; do args+=(--data-urlencode "$kv"); done
    curl -s "$API/$method" "${args[@]}" \
        --data-urlencode "v=$V" --data-urlencode "access_token=$TOKEN"
}

PASS=0; FAIL=0; LAST=""

# check "описание" METHOD [ключ=значение ...] — вызвать метод и напечатать результат
check() {
    local desc=$1; shift
    local resp err
    resp=$(call "$@")
    LAST="$resp"

    if [ -z "$resp" ]; then
        printf '  ❌ %-30s нет ответа (сеть?)\n' "$desc"; FAIL=$((FAIL+1)); return
    fi
    if ! err=$(jq -r '.error.error_code // empty' <<<"$resp" 2>/dev/null); then
        printf '  ❌ %-30s ответ не JSON\n' "$desc"; FAIL=$((FAIL+1)); return
    fi
    if [ -n "$err" ]; then
        printf '  ❌ %-30s код %s: %s\n' "$desc" "$err" "$(jq -r '.error.error_msg' <<<"$resp")"
        FAIL=$((FAIL+1))
    else
        printf '  ✅ %s\n' "$desc"
        PASS=$((PASS+1))
    fi
}

echo "== Группа"
check "groups.getById" groups.getById
GID=$(jq -r '.response.groups[0].id // empty' <<<"$LAST" 2>/dev/null)
[ -n "$GID" ] || { echo "Не удалось узнать ID группы — дальше проверять нет смысла"; exit 1; }
echo "     ID группы: $GID"

echo "== Сообщения"
check "messages.getConversations" messages.getConversations count=5
PEER=$(jq -r '.response.items[0].conversation.peer.id // empty' <<<"$LAST" 2>/dev/null)
if [ -n "$PEER" ]; then
    check "messages.getHistory" messages.getHistory peer_id="$PEER" count=3
else
    echo "  ⏭  messages.getHistory — диалогов нет, напиши группе со своего аккаунта"
fi

echo "== Стена"
check "wall.get"              wall.get     owner_id="-$GID" count=1
check "wall.getById (пост 1)" wall.getById posts="-${GID}_1"

echo "== Фото"
check "photos.getAlbums"           photos.getAlbums           owner_id="-$GID"
check "photos.getWallUploadServer" photos.getWallUploadServer group_id="$GID"

echo "== Long Poll"
check "groups.getLongPollServer" groups.getLongPollServer group_id="$GID"

if [ "$WRITE" -eq 1 ]; then
    echo "== Запись (создаёт и удаляет тестовые данные)"
    check "wall.post" wall.post owner_id="-$GID" from_group=1 message="vkfs probe $(date +%T)"
    POST=$(jq -r '.response.post_id // empty' <<<"$LAST" 2>/dev/null)
    if [ -n "$POST" ]; then
        echo "     создан пост $POST"
        check "wall.edit"   wall.edit   owner_id="-$GID" post_id="$POST" message="vkfs probe (edited)"
        check "wall.delete" wall.delete owner_id="-$GID" post_id="$POST"
    fi
    if [ -n "$PEER" ]; then
        check "messages.send" messages.send peer_id="$PEER" random_id="$RANDOM$RANDOM" message="vkfs probe"
    else
        echo "  ⏭  messages.send — некому отправить, нет диалогов"
    fi
else
    echo "== Запись пропущена (запусти с --write, чтобы проверить wall.post/edit/delete и messages.send)"
fi

echo
echo "Итого: ✅ $PASS   ❌ $FAIL"
