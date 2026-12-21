#!/usr/bin/env bash
set -euo pipefail
version="${1:?version}"
image="${2:?dmg}"
work="$(mktemp -d)"
trap 'hdiutil detach "$work/mount" -quiet 2>/dev/null || true; rm -rf "$work"' EXIT
mkdir "$work/mount"
previous="${3:-$work/previous.dmg}"
if [[ $# -lt 3 ]]; then
    curl -fsSL --retry 2 -o "$previous" \
        https://github.com/omanoloneto/voges-click/releases/download/v1.2.1/VogesClick-macos.dmg
fi
echo "5cb39e37004a60d707f6d176150fa9054b634337a53bf61e6b7dc3158c212014  $previous" | shasum -a 256 -c -
app="$work/Voges Click.app"
for disk in "$previous" "$image"; do
    hdiutil attach -readonly -nobrowse -mountpoint "$work/mount" "$disk" -quiet
    ditto "$work/mount/Voges Click.app" "$app"
    hdiutil detach "$work/mount" -quiet
    codesign --verify --deep --strict "$app"
    info="$app/Contents/Info.plist"
    test "$(plutil -extract CFBundleIdentifier raw "$info")" = com.omanoloneto.vogesClick
    if [[ "$disk" = "$previous" ]]; then
        test "$(plutil -extract CFBundleShortVersionString raw "$info")" = 1.2.1
        cp "$info" "$work/previous.plist"
        mv "$app" "$work/previous.app"
    fi
done
test "$(plutil -extract CFBundleShortVersionString raw "$info")" = "$version"
test -x "$app/Contents/Helpers/Voges Updater.app/Contents/MacOS/Voges Updater"
test -f "$app/Contents/PlugIns/platforms/libqcocoa.dylib"
python3 - "$work/previous.plist" "$info" <<'PY'
import pathlib, plistlib, sys
before, after = (plistlib.loads(pathlib.Path(p).read_bytes()) for p in sys.argv[1:])
assert before['CFBundleDocumentTypes'] == after['CFBundleDocumentTypes']
assert all(d['LSHandlerRank'] == 'Alternate' for d in after['CFBundleDocumentTypes'])
PY
# Nenhuma dependência do Homebrew ou do SDK pode sobrar no pacote.
find "$app/Contents/MacOS" "$app/Contents/PlugIns" "$app/Contents/Frameworks" \
    -type f -perm -111 -exec otool -L {} + > "$work/links"
if grep -E '^[[:space:]]+/(opt/|Users/|usr/local/)' "$work/links"; then exit 1; fi
if [[ -n "${UPDATER_DIR:-}" ]]; then
    # O teste da suíte é fixado no Word. A cópia roda só contra a 1.2.1 temporária
    # e serve o DMG local em loopback com uma chave descartável.
    mkdir "$work/Applications"
    mv "$work/previous.app" "$work/Applications/Voges Click.app"
    python3 - "$UPDATER_DIR/tool" <<'PY'
from pathlib import Path
import sys
path = Path(sys.argv[1])
test = (path / "e2e.dart").read_text()
def replace_once(before, after):
    global test
    if test.count(before) != 1:
        raise SystemExit(f"Updater test changed at {before}")
    test = test.replace(before, after)
replace_once("static const _app = vogesWord;", "static const _app = vogesClick;")
replace_once("SuitePlatform.current(host: vogesWord, relaunch: options.app)",
    """MacosPlatform(applications: Platform.environment['CLICK_TEST_APPS']!,
        environment: const {}, temp: Directory(Platform.environment['CLICK_TEST_ROOT']!))""")
replace_once("runner.run('/usr/bin/open', [copy.location])",
             "runner.run('/usr/bin/open', ['-n', '-g', copy.location])")
replace_once("runner.run('/usr/bin/open', [helper])",
             "runner.run('/usr/bin/open', ['-n', '-g', helper])")
(path / "click_e2e.dart").write_text(test)
PY
    CLICK_TEST_APPS="$work/Applications" CLICK_TEST_ROOT="$work" \
        dart --packages="$UPDATER_DIR/.dart_tool/package_config.json" \
        "$UPDATER_DIR/tool/click_e2e.dart" macos --old 1.2.1 --new "$version" --installer "$image"
    codesign --verify --deep --strict "$work/Applications/Voges Click.app"
fi
