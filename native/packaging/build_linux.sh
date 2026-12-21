#!/usr/bin/env bash
set -euo pipefail
version="${1:?version}"
editor="${2:?path to the Qt executable}"
updater="${3:?Voges Updater release bundle}"
qt="${4:?Qt prefix}"
output="${5:?output deb}"
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
bundle="$work/voges-click"
if [[ $(dpkg --print-architecture) != amd64 ]] || ! readelf -h "$editor" | grep -q 'X86-64'; then
    echo 'Expected the Linux amd64 editor' >&2
    exit 1
fi
test -x "$updater/voges_updater"
install -Dm755 "$editor" "$bundle/voges_click"
cp -a "$updater" "$bundle/updater"
mkdir -p "$bundle/lib"
printf '[Paths]\nPrefix=.\nPlugins=plugins\nLibraries=lib\n' > "$bundle/qt.conf"
plugin_dir="$qt/plugins"
if [[ ! -d "$plugin_dir" ]]; then plugin_dir="$qt/lib/x86_64-linux-gnu/qt6/plugins"; fi
for plugin in platforms/qxcb xcbglintegrations/qxcb-{glx,egl}-integration \
    imageformats/q{gif,ico,jpeg,tiff,webp} tls/qopensslbackend; do
    install -Dm644 "$plugin_dir/${plugin%/*}/lib${plugin##*/}.so" \
        "$bundle/plugins/${plugin%/*}/lib${plugin##*/}.so"
done
# O ldd inclui dependências transitivas, por exemplo Qt6XcbQpa e ICU.
LD_LIBRARY_PATH="$qt/lib" ldd "$bundle/voges_click" "$bundle"/plugins/*/*.so > "$work/libs"
if grep 'not found' "$work/libs"; then exit 1; fi
awk '/lib(Qt6|icu)[^ ]*\.so/ && $2 == "=>" {print $1, $3}' "$work/libs" | sort -u |
while read -r soname file; do
    install -m644 "$file" "$bundle/lib/$soname"
    patchelf --set-rpath '$ORIGIN' "$bundle/lib/$soname"
done
test -f "$bundle/lib/libQt6Widgets.so.6"
patchelf --set-rpath '$ORIGIN/lib' "$bundle/voges_click"
for plugin in "$bundle"/plugins/*/*.so; do
    patchelf --set-rpath '$ORIGIN/../../lib' "$plugin"
done
# As bibliotecas que não fazem parte do pacote vêm do sistema.
mkdir "$work/debian" "$bundle/DEBIAN"
printf 'Source: voges-click\n\nPackage: voges-click\nArchitecture: amd64\n' > "$work/debian/control"
dependencies=$(cd "$work" && dpkg-shlibdeps -O --ignore-missing-info \
    -lvoges-click/lib -lvoges-click/updater/lib \
    voges-click/voges_click voges-click/plugins/*/*.so voges-click/lib/*.so.* \
    voges-click/updater/voges_updater voges-click/updater/lib/libflutter_linux_gtk.so \
    voges-click/updater/lib/*plugin.so | sed -n 's/^shlibs:Depends=//p')
rmdir "$bundle/DEBIAN"
test -n "$dependencies"
# O Flutter do atualizador abre GLES com dlopen e consulta as preferências
# do GTK. dpkg-shlibdeps não detecta essas dependências em um Debian mínimo.
"$here/../../packaging/linux/build_deb.sh" "$version" "$bundle" "$output" \
    "$dependencies, libgles2, gsettings-desktop-schemas, libssl3t64 | libssl3, pkexec, ca-certificates"
