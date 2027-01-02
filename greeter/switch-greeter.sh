#!/bin/bash
# Switch LightDM between any staged win4wine logon screens (win7, vista, xp, win2k, reactos).
set -euo pipefail

share=/usr/local/share/win4wine/greeter
seat=/etc/lightdm/lightdm.conf.d/95-xp-greeter.conf
sudo_cmd() { if [[ $EUID -eq 0 ]]; then "$@"; else command sudo "$@"; fi; }

installed=()
[[ -d $share/win7    && -x /usr/local/libexec/win4wine-win7-greeter    ]] && installed+=(win7)
[[ -d $share/vista   && -x /usr/local/libexec/win4wine-win7-greeter    ]] && installed+=(vista)
[[ -d $share/assets  && -x /usr/local/libexec/win4wine-xp-greeter      ]] && installed+=(xp)
[[ -d $share/win2k   && -x /usr/local/libexec/win4wine-win2k-greeter   ]] && installed+=(win2k)
[[ -d $share/reactos && -x /usr/local/libexec/win4wine-reactos-greeter ]] && installed+=(reactos)

current() {
    local g=""
    [[ -f $seat ]] && g=$(awk -F= '/^greeter-session=/{print $2}' "$seat" | tr -d '[:space:]')
    case "$g" in
        win7-greeter)
            if [[ -f /etc/win4wine/win7-greeter.json ]] && grep -q '"/vista"' /etc/win4wine/win7-greeter.json; then
                echo vista
            else
                echo win7
            fi
            ;;
        xp-greeter)      echo xp ;;
        win2k-greeter)   echo win2k ;;
        reactos-greeter) echo reactos ;;
        *)               echo none ;;
    esac
}

if [[ ${#installed[@]} -eq 0 ]]; then
    echo "No win4wine greeters are staged in $share yet." >&2
    exit 1
fi

cur=$(current)
target=${1:-}

if [[ -z $target ]]; then
    echo "Active greeter: $cur"
    echo "Installed greeters: ${installed[*]}"
    echo "Usage: win4wine-switch-greeter [win7|vista|xp|win2k|reactos|next]"
    exit 0
fi

if [[ $target == next ]]; then
    idx=0
    for i in "${!installed[@]}"; do
        if [[ ${installed[$i]} == "$cur" ]]; then
            idx=$(( (i + 1) % ${#installed[@]} ))
            break
        fi
    done
    target=${installed[$idx]}
fi

case "$target" in
    win7)
        [[ -d $share/win7 ]] || { echo "win7 greeter assets not installed" >&2; exit 1; }
        printf '{"assets": "%s/win7", "fallback": "lightdm-gtk-greeter", "cursor_theme": "win4wine-win7"}\n' "$share" |
            sudo_cmd install -Dm644 /dev/stdin /etc/win4wine/win7-greeter.json
        printf '[Seat:*]\ngreeter-session=win7-greeter\nuser-session=windows7-shell\n' |
            sudo_cmd install -Dm644 /dev/stdin "$seat"
        ;;
    vista)
        [[ -d $share/vista ]] || { echo "vista greeter assets not installed" >&2; exit 1; }
        printf '{"assets": "%s/vista", "fallback": "lightdm-gtk-greeter", "cursor_theme": "win4wine-vista"}\n' "$share" |
            sudo_cmd install -Dm644 /dev/stdin /etc/win4wine/win7-greeter.json
        printf '[Seat:*]\ngreeter-session=win7-greeter\nuser-session=windowsvista-shell\n' |
            sudo_cmd install -Dm644 /dev/stdin "$seat"
        ;;
    xp)
        [[ -d $share/assets ]] || { echo "xp greeter assets not installed" >&2; exit 1; }
        printf '[Seat:*]\ngreeter-session=xp-greeter\nuser-session=xp-shell\n' |
            sudo_cmd install -Dm644 /dev/stdin "$seat"
        ;;
    win2k)
        [[ -d $share/win2k ]] || { echo "win2k greeter assets not installed" >&2; exit 1; }
        printf '[Seat:*]\ngreeter-session=win2k-greeter\nuser-session=win2k-shell\n' |
            sudo_cmd install -Dm644 /dev/stdin "$seat"
        ;;
    reactos)
        [[ -d $share/reactos ]] || { echo "reactos greeter assets not installed" >&2; exit 1; }
        printf '[Seat:*]\ngreeter-session=reactos-greeter\nuser-session=reactos-shell\n' |
            sudo_cmd install -Dm644 /dev/stdin "$seat"
        ;;
    *)
        echo "Unknown greeter '$target'. Choose: win7, vista, xp, win2k, reactos, or next" >&2
        exit 1
        ;;
esac

echo "Switched LightDM logon screen to: $target"
