#!/usr/bin/env bash
# Somente em um runner descartável, sem nenhuma cópia do Click instalada.
set -euo pipefail
version="${1:?version}"
package="${2:?path to deb}"
if [[ "${GITHUB_ACTIONS:-}" != true ]] || dpkg-query -W voges-click >/dev/null 2>&1; then
    echo "Use a clean CI runner" >&2
    exit 1
fi
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
chmod 755 "$work"
previous="$work/voges-click-1.2.1.deb"
curl -fsSL --retry 2 -o "$previous" \
    https://github.com/omanoloneto/voges-click/releases/download/v1.2.1/voges-click-linux-amd64.deb
echo "f04d2c9a1556a790af1496fdf5439436ebc55d90c8a3b4c9ca1bc7580b1454ba  $previous" | sha256sum -c -
sudo apt-get install -y "$previous"
test "$(dpkg-query -W -f='${Version}' voges-click)" = 1.2.1
# As bibliotecas gráficas já vêm no runner. O pacote precisa declará-las.
dpkg-deb -f "$package" Depends | tr ',' '\n' | grep -Ex '[[:space:]]*libgles2([[:space:]].*)?'
sudo apt-get install -y "$package"
test "$(dpkg-query -W -f='${Version}' voges-click)" = "$version"
test "$(readlink -f /usr/bin/voges-click)" = /usr/lib/voges-click/voges_click
test -x /usr/lib/voges-click/updater/voges_updater
desktop=/usr/share/applications/com.omanoloneto.voges_click.desktop
desktop-file-validate "$desktop"
grep -q 'image/vnd.adobe.photoshop;' "$desktop"
grep -qx 'Exec=voges-click %F' "$desktop"
export XDG_DATA_HOME="$work/share" XDG_CONFIG_HOME="$work/config"
prefs="$XDG_DATA_HOME/com.omanoloneto.voges_click"
mkdir -p "$prefs"
echo '{"flutter.app_language":"es"}' > "$prefs/shared_preferences.json"
cp assets/icon/icon.png "$work/upgrade.png"
cp assets/icon/icon_rounded.png "$work/second.png"
export LIBGL_ALWAYS_SOFTWARE=1 XDG_CACHE_HOME="$work/cache"
xvfb-run -a bash -euc '
    voges-click "$1/upgrade.png" "$1/second.png" &
    app=$!
    trap "kill $app 2>/dev/null || true" EXIT
    window=$(timeout 45 xdotool search --sync --onlyvisible --name "second.png" | head -1)
    test -n "$window"
    xdotool windowfocus --sync "$window"
    xdotool key ctrl+Tab
    timeout 20 xdotool search --sync --onlyvisible --name "upgrade.png" >/dev/null
    grep -qx "app_language=es" "$XDG_CONFIG_HOME/omanoloneto/Voges Click.conf"
' _ "$work"

# Simula outro atualizador aberto para verificar a janela sem baixar atualizações.
xvfb-run -a python3 - <<'PYTHON'
import fcntl, os, pathlib, subprocess

cache = pathlib.Path(os.environ["XDG_CACHE_HOME"]) / "voges"
cache.mkdir(parents=True, exist_ok=True)
with (cache / "updater.lock").open("a") as lock:
    fcntl.lockf(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    updater = subprocess.Popen(["/usr/lib/voges-click/updater/voges_updater", "--voges-updater"])
    try:
        subprocess.run(["xdotool", "search", "--sync", "--onlyvisible", "--name", "Voges Updater"],
                       check=True, timeout=45)
    finally:
        updater.terminate()
        updater.wait(timeout=10)
PYTHON
