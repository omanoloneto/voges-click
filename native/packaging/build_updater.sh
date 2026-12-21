#!/usr/bin/env bash
set -euo pipefail
platform="${1:?macos, linux or windows}"
source_dir="${2:?clean copy of packages/voges_updater}"
version="${3:?version}"
here="$(cd "$(dirname "$0")" && pwd)"
cd "$source_dir"
test -f lib/src/release_trust.dart
case "$platform" in
  macos) ;;
  linux|windows)
    # O runner vem do mesmo SDK fixado na CI. Não se altera o pacote do cache.
    flutter create --no-pub --platforms="$platform" --project-name voges_updater \
      --org com.omanoloneto runner_template
    mv "runner_template/$platform" .
    rm -rf runner_template
    cp "$here/updater.dart" lib/main.dart
    ;;
  *) exit 64 ;;
esac
flutter pub get --enforce-lockfile
flutter build "$platform" --no-pub --release --build-name="$version" \
  --build-number="${GITHUB_RUN_NUMBER:-1}"
