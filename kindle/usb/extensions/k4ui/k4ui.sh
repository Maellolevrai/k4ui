#!/bin/sh
# Installs, removes or checks k4ui as the home screen of Revive on the Kindle 4.
# From KUAL (k4ui menu) or over SSH: sh /mnt/us/extensions/k4ui/k4ui.sh install
#
# k4ui replaces /mnt/us/revive/bin/home with a tiny launcher for
# /mnt/us/k4ui/bin/k4ui and keeps Revive's original home as home.revive.
# Revive's checksum list is updated for that one file, so "Revive: Install or
# update" still works; remove puts the original home and list back.
# Nothing in /mnt/us/documents is ever touched, and the k4ui save file,
# downloads and wallpapers stay in /mnt/us/k4ui when k4ui is removed.

ROOT="${REVIVE_ROOT:-}"
US="$ROOT/mnt/us"
REVIVE="$US/revive"
HOME_BIN="$REVIVE/bin/home"
HOME_BAK="$REVIVE/bin/home.revive"
MD5="$REVIVE/install/md5"
MD5_BAK="$REVIVE/install/md5.k4ui-orig"
K4UI_DIR="$US/k4ui"
BIN="$K4UI_DIR/bin/k4ui"
[ -n "$ROOT" ] || PATH="$PATH:/usr/sbin:/sbin"

say() {
    echo "$1"
    # Amazon's own tool for text on the screen; keep its last lines under KUAL.
    if [ -z "$ROOT" ] && [ -x /usr/sbin/eips ]; then
        /usr/sbin/eips 1 "${LINE:-36}" "$1                              " > /dev/null 2>&1
        LINE=$((${LINE:-36} + 1))
    fi
}

fail() {
    say "k4ui: $1"
    exit 1
}

is_ours() {
    [ -f "$HOME_BIN" ] && grep -q '/mnt/us/k4ui/bin/k4ui' "$HOME_BIN" 2>/dev/null
}

[ "$(id -u)" = 0 ] || [ -n "$ROOT" ] || fail "needs root"

case "$1" in
    install)
        [ -f "$BIN" ] || fail "k4ui binary missing in k4ui/bin. Copy the k4ui folder again."
        [ -d "$REVIVE/bin" ] && [ -f "$HOME_BIN" ] || fail "Revive is not installed. Install Revive first."
        if is_ours; then
            : # already installed: keep the original home backup
        else
            cp "$HOME_BIN" "$HOME_BAK.new" && mv "$HOME_BAK.new" "$HOME_BAK" || fail "cannot back up Revive home"
            if [ -f "$MD5" ]; then
                cp "$MD5" "$MD5_BAK.new" && mv "$MD5_BAK.new" "$MD5_BAK" || fail "cannot back up Revive md5 list"
            fi
        fi
        [ -f "$HOME_BAK" ] || fail "Revive home backup missing"
        if grep -q '/mnt/us/k4ui/bin/k4ui' "$HOME_BAK" 2>/dev/null; then
            fail "backup is a launcher, not Revive home. Re-copy Revive first."
        fi
        cat > "$HOME_BIN.new" <<'EOF'
#!/bin/sh
exec /mnt/us/k4ui/bin/k4ui "$@"
EOF
        chmod 755 "$HOME_BIN.new" && mv "$HOME_BIN.new" "$HOME_BIN" || fail "cannot install k4ui launcher"
        if [ -f "$MD5" ]; then
            sum="$(md5sum "$HOME_BIN")"
            sum="${sum%% *}"
            : > "$MD5.new"
            while read -r s n; do
                [ -n "$s" ] || continue
                if [ "$n" = "bin/home" ]; then
                    echo "$sum bin/home" >> "$MD5.new"
                else
                    echo "$s $n" >> "$MD5.new"
                fi
            done < "$MD5"
            grep -q ' bin/home$' "$MD5.new" || echo "$sum bin/home" >> "$MD5.new"
            mv "$MD5.new" "$MD5" || fail "cannot update Revive md5 list"
        fi
        sync
        say "k4ui is installed. Restart the Kindle to start on k4ui."
        say "Books in documents stay untouched; remove puts Revive back."
        ;;
    remove)
        if [ ! -f "$HOME_BAK" ] && ! is_ours; then
            fail "k4ui is not installed"
        fi
        if [ -f "$HOME_BAK" ]; then
            cp "$HOME_BAK" "$HOME_BIN.new" && chmod 755 "$HOME_BIN.new" && mv "$HOME_BIN.new" "$HOME_BIN" || fail "cannot restore Revive home"
            rm -f "$HOME_BAK"
        fi
        if [ -f "$MD5_BAK" ]; then
            mv "$MD5_BAK" "$MD5" || fail "cannot restore Revive md5 list"
        fi
        sync
        say "Revive home restored. k4ui saves and books are kept. Restart the Kindle."
        ;;
    status)
        if is_ours; then
            say "k4ui is installed as Revive home."
        elif [ -f "$HOME_BAK" ]; then
            say "k4ui backup present but home is not k4ui: run Install."
        else
            say "k4ui is not installed (Revive home is the original)."
        fi
        say "k4ui binary: $([ -f "$BIN" ] && echo present || echo MISSING)"
        if [ -d "$US/documents" ]; then
            n="$(find "$US/documents" -type f 2>/dev/null | grep -E -i '\.(epub|mobi|azw|azw3|pdf|txt|fb2|djvu|cbz|md)$' | grep -v -i '/My Clippings\.txt$' | wc -l)"
            say "Books in documents: ${n:-0} (kept as they are)."
        fi
        ;;
    *)
        echo "usage: k4ui.sh install|remove|status"
        exit 64
        ;;
esac
exit 0
