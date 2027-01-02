#!/usr/bin/env bash
# Builds the app that calls the saves of a test build in Ember's place (docs/ember-saves.md): build.sh APK KEYSTORE
# Needs ANDROID_HOME and JAVA_HOME. KEYSTORE is a throwaway key with the password "android", made when it is not there.
# It prints what Gradle wants for -PctTestCaller.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
apk="$(realpath -m "${1:?build.sh APK KEYSTORE}")" key="$(realpath -m "${2:?build.sh APK KEYSTORE}")"
tools="$ANDROID_HOME/build-tools/35.0.0" platform="$ANDROID_HOME/platforms/android-36/android.jar"
d8="$tools/d8" apksigner="$tools/apksigner"
[ -f "$d8" ] || { d8="$d8.bat" apksigner="$apksigner.bat"; }      # Windows
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
[ -f "$key" ] || "$JAVA_HOME/bin/keytool" -genkeypair -keystore "$key" -storepass android -keypass android -alias androiddebugkey \
    -keyalg RSA -validity 9000 -dname 'CN=Throwaway test key' 2>/dev/null
"$JAVA_HOME/bin/javac" -nowarn -Xlint:-options -source 11 -target 11 -encoding UTF-8 -classpath "$platform" -d "$work/classes" "$here/SaveCaller.java"
"$d8" --release --min-api 29 --lib "$platform" --output "$work" $(find "$work/classes" -name '*.class')
"$tools/aapt2" link -I "$platform" --manifest "$here/AndroidManifest.xml" -o "$work/made.apk"
(cd "$work" && "$JAVA_HOME/bin/jar" uf made.apk classes.dex)
"$tools/zipalign" -f 4 "$work/made.apk" "$apk"
"$apksigner" sign --ks "$key" --ks-pass pass:android "$apk"
"$apksigner" verify --print-certs "$apk" | sed -n 's/.*certificate SHA-256 digest: //p' | head -n 1 | tr a-f A-F |
    sed 's/../&:/g; s/:$//; s/^/dev.solivan.ctsavecaller=/'
