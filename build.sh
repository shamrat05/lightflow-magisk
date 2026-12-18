#!/usr/bin/env bash
set -euo pipefail

repo_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
module_dir="$repo_dir/module"
dist_dir="$repo_dir/dist"
version="$(sed -n 's/^version=//p' "$module_dir/module.prop" | head -n 1)"
camera_version="$(sed -n 's/^version=//p' "$repo_dir/camera/module.prop" | head -n 1)"
output="$dist_dir/LightFlow-v${version}.zip"
camera_output="$dist_dir/AheadOfModernTime-v${camera_version}.zip"

command -v zip >/dev/null 2>&1 || {
  echo "zip is required" >&2
  exit 1
}

test -f "$module_dir/module.prop"
test -s "$module_dir/guard.apk" || {
  echo 'Build the signed guard APK in GitHub Actions before packaging LightFlow.' >&2
  exit 1
}
test -x "$module_dir/bin/hosts-bind" || {
  echo 'Build the native hosts bind helper in GitHub Actions before packaging.' >&2
  exit 1
}
test -x "$module_dir/frame-watch"
for jar in analytics frame-check; do
  unzip -tq "$module_dir/$jar.jar"
done
mkdir -p "$dist_dir"
rm -f "$output"
rm -f "$camera_output"

(cd "$module_dir" && zip -9 -q -r "$output" . -x '*.DS_Store')
(cd "$repo_dir/camera" && zip -9 -q -r "$camera_output" . -x '*.DS_Store')

echo "$output"
echo "$camera_output"
