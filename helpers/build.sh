#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
sdk=${ANDROID_HOME:?set ANDROID_HOME}
d8="$sdk/build-tools/35.0.0/lib/d8.jar"
api="$sdk/platforms/android-35/android.jar"
mkdir -p .work/java
javac --release 11 -cp "$api" -d .work/java helpers/{Components,Codes}.java
dex(){
 java -Xmx256m -cp "$d8" com.android.tools.r8.D8 --min-api 34 --lib "$api" --output "module/$2.jar" ".work/java/$1.class"
 unzip -tq "module/$2.jar"
}
dex Components analytics
dex Codes frame-check
"${CC:-clang}" -std=gnu11 -O2 -fPIE -pie -Wall -Wextra -Werror -fstack-protector-strong -D_FORTIFY_SOURCE=2 \
 -Wl,-z,relro,-z,now,-z,max-page-size=16384 native/watch.c -lbinder_ndk -ldl -o module/frame-watch
chmod 755 module/frame-watch
