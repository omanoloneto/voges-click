#!/usr/bin/env bash
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
bundle="${1:?path to voges-click.app}"
helper="${2:?path to Voges Updater.app}"
output="${3:?output dmg}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
app="$work/Voges Click.app"
ditto "$bundle" "$app"
chmod u+w "$app/Contents/Info.plist"
python3 - "$app/Contents/Info.plist" "$root/macos/Runner/Info.plist" <<'PY'
import pathlib, plistlib, sys
path, previous = map(pathlib.Path, sys.argv[1:])
info = plistlib.loads(path.read_bytes())
if info.get('CFBundleIconFile') != 'Click.icns' or not (path.parent / 'Resources/Click.icns').is_file():
    raise SystemExit('The Qt bundle is missing Click.icns. Rebuild voges-click before packaging.')
info['CFBundleDisplayName'] = 'Voges Click'
info['CFBundleLocalizations'] = ['en', 'pt', 'es']
info['CFBundleDocumentTypes'] = plistlib.loads(previous.read_bytes())['CFBundleDocumentTypes']
if not info.get('LSMinimumSystemVersion'):
    info.pop('LSMinimumSystemVersion', None)
path.write_bytes(plistlib.dumps(info))
PY
plugins="$(qtpaths --query QT_INSTALL_PLUGINS)"
args=()
# O Qt instalado pode ter módulos opcionais sem uso no Click, como PDF e QML.
for plugin in platforms/qcocoa styles/qmacstyle tls/qsecuretransportbackend \
    imageformats/q{jpeg,gif,ico,tiff,webp}; do
    relative="${plugin%/*}/lib${plugin##*/}.dylib"
    mkdir -p "$app/Contents/PlugIns/${plugin%/*}"
    target="$app/Contents/PlugIns/$relative"
    cp -L "$plugins/$relative" "$target"
    chmod u+w "$target"
    args+=("-executable=$target")
done
printf '[Paths]\nPlugins = PlugIns\n' > "$app/Contents/Resources/qt.conf"
macdeployqt "$app" -no-plugins "${args[@]}"
# macdeployqt muda as referências das bibliotecas em cada arquitetura.
# Assina os binários modificados antes de selar o editor e o helper.
for binary in "$app/Contents/PlugIns"/*/*.dylib "$app/Contents/Frameworks"/*.dylib \
    "$app/Contents/Frameworks"/*.framework; do
    if [[ -e "$binary" && ! -L "$binary" ]]; then
        codesign --force --sign - "$binary"
    fi
done
"$root/packaging/macos/embed_updater.sh" "$helper" "$app" "$root/macos/Runner/Release.entitlements"
"$root/packaging/macos/build_dmg.sh" "$app" "$output"
