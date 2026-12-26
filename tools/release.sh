#!/usr/bin/env bash
# Publishes the version in CMakeLists.txt as a GitHub Release, with the
# binaries of ci.yml and the signed APK of android.yml. It does nothing if the
# version is already out, or while one of the two has not passed for the
# commit. See .github/workflows/release.yml.
#
#   GH_REPO=owner/name tools/release.sh COMMIT [--dry-run]
#
# With --dry-run it downloads and checks the files, and publishes nothing.
set -euo pipefail

sha="$1"
dry_run="${2:-}"
: "${GH_REPO:?}"
root="$(cd "$(dirname "$0")/.." && pwd)"
version="$(sed -n 's/^project(mindstone VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")"
tag="v$version"

if gh api "repos/$GH_REPO/releases/tags/$tag" >/dev/null 2>&1; then
    echo "$tag is already published; nothing to do."
    exit 0
fi

# The newest run of a workflow for the commit, if it passed.
passed_run() {
    gh api "repos/$GH_REPO/actions/workflows/$1/runs?head_sha=$sha&per_page=20" \
        --jq '[.workflow_runs[] | select(.event != "pull_request")][0] | select(.conclusion == "success") | .id'
}
ci="$(passed_run ci.yml)"
android="$(passed_run android.yml)"
if [ -z "$ci" ] || [ -z "$android" ]; then
    echo "Waiting: CI ${ci:-has not passed}, Android ${android:-has not passed}."
    exit 0
fi

work="$(mktemp -d)"
mkdir "$work/dist" "$work/zips"
fetch() {  # RUN PATTERN: unpacks the artifacts whose names match
    gh api "repos/$GH_REPO/actions/runs/$1/artifacts?per_page=100" --jq '.artifacts[] | "\(.id) \(.name)"' |
        grep -E " $2\$" | while read -r id name; do
        gh api "repos/$GH_REPO/actions/artifacts/$id/zip" > "$work/zips/$name.zip"
        unzip -q -o "$work/zips/$name.zip" -d "$work/dist"
    done
}
fetch "$ci" 'mindstone-.*'
fetch "$android" 'mindstone-android-[0-9]+'
cd "$work/dist"

# The same name in every release, so that .../releases/latest/download/ works.
rm -f mindstone-debug-*.apk
apk="$(ls mindstone-"$version".*.apk)"
mv "$apk" mindstone-android.apk
app="${apk#mindstone-}"
app="${app%.apk}"

# A file missing here would be a broken link in the README and in the manual.
expected="mindstone-android.apk mindstone-linux-arm64.tar.gz mindstone-linux-armv7.tar.gz
mindstone-linux-i386.tar.gz mindstone-linux-ppc64le.tar.gz mindstone-linux-riscv64.tar.gz
mindstone-linux-s390x.tar.gz mindstone-linux-x86_64.tar.gz mindstone-macos-arm64.tar.gz
mindstone-macos-x86_64.tar.gz mindstone-web.html mindstone-windows-arm64.zip
mindstone-windows-x86_64.zip"
for file in $expected; do
    [ -s "$file" ] || { echo "::error::$file is missing"; exit 1; }
done
sha256sum $expected > SHA256SUMS
cat SHA256SUMS

base="https://github.com/$GH_REPO/releases/download/$tag"
site="https://$(echo "${GH_REPO%%/*}" | tr '[:upper:]' '[:lower:]').github.io/${GH_REPO##*/}/"
cat > "$work/notes.md" <<NOTES
| Sistema · System | Arquivo · File |
|---|---|
| Android 7+ | [mindstone-android.apk]($base/mindstone-android.apk) ($app) |
| Windows 10, 11 | [x86_64]($base/mindstone-windows-x86_64.zip) · [arm64]($base/mindstone-windows-arm64.zip) |
| macOS | [Apple Silicon]($base/mindstone-macos-arm64.tar.gz) · [Intel]($base/mindstone-macos-x86_64.tar.gz) |
| Linux | [x86_64]($base/mindstone-linux-x86_64.tar.gz) · [arm64]($base/mindstone-linux-arm64.tar.gz) · [armv7]($base/mindstone-linux-armv7.tar.gz) · [i386]($base/mindstone-linux-i386.tar.gz) · [riscv64]($base/mindstone-linux-riscv64.tar.gz) · [ppc64le]($base/mindstone-linux-ppc64le.tar.gz) · [s390x]($base/mindstone-linux-s390x.tar.gz) |
| Web | [mindstone-web.html]($base/mindstone-web.html) |

[Como instalar]($site#/instalacao) · [How to install]($site#/en/instalacao) · [Cómo instalar]($site#/es/instalacao) · [Установка]($site#/ru/instalacao)
NOTES

if [ "$dry_run" = "--dry-run" ]; then
    cat "$work/notes.md"
    echo "Dry run: $tag was not published. Files: $work/dist"
    exit 0
fi
# gh uploads to a draft and publishes at the end: never a release half ready.
gh release create "$tag" $expected SHA256SUMS --target "$sha" --title "MindStone $version" \
    --notes-file "$work/notes.md" --generate-notes
