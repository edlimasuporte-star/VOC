#!/bin/bash
# Gera o instalador .pkg do VOC (macOS).
# Uso: installer/macos/build_pkg.sh <pasta dos artefatos Release> <pasta de saida> <versao> [Developer ID Installer]
# Instala: VST3 em /Library/Audio/Plug-Ins/VST3, AU em /Library/Audio/Plug-Ins/Components e o app em /Applications.
set -euo pipefail
export COPYFILE_DISABLE=1   # sem arquivos "._" (atributos estendidos) no pacote

ART="$1"; OUT="$2"; VERSION="$3"; SIGN_ID="${4:-}"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$OUT"

component () { # nome, bundle, destino, id
  local name="$1" bundle="$2" dest="$3" id="$4"
  mkdir -p "$WORK/root-$name"
  ditto --norsrc --noextattr --noqtn "$bundle" "$WORK/root-$name/$(basename "$bundle")"
  xattr -cr "$WORK/root-$name"   # remove atributos (ex.: com.apple.provenance) que viram arquivos "._"
  pkgbuild --analyze --root "$WORK/root-$name" "$WORK/$name.plist" > /dev/null
  # sem "relocation": instala sempre na pasta padrao, mesmo se houver outra copia no disco
  local i=0
  while /usr/libexec/PlistBuddy -c "Print :$i" "$WORK/$name.plist" > /dev/null 2>&1; do
    /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$WORK/$name.plist" 2>/dev/null \
      || /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$WORK/$name.plist"
    i=$((i + 1))
  done
  local scripts=()
  if [ "$name" = "au" ]; then scripts=(--scripts "$HERE/scripts-au"); fi
  pkgbuild --root "$WORK/root-$name" --component-plist "$WORK/$name.plist" \
           --identifier "$id" --version "$VERSION" --install-location "$dest" \
           ${scripts[@]+"${scripts[@]}"} "$WORK/VOC-$name.pkg" > /dev/null
}

component vst3 "$ART/VST3/VOC.vst3"      "/Library/Audio/Plug-Ins/VST3"       "com.theedlima.voc.vst3"
component au   "$ART/AU/VOC.component"   "/Library/Audio/Plug-Ins/Components" "com.theedlima.voc.au"
component app  "$ART/Standalone/VOC.app" "/Applications"                      "com.theedlima.voc.app"

sed "s/@VERSION@/$VERSION/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"
PKG="$OUT/VOC-$VERSION-macOS.pkg"
SIGN=()
if [ -n "$SIGN_ID" ]; then SIGN=(--sign "$SIGN_ID"); fi
productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK" \
             --resources "$HERE/resources" ${SIGN[@]+"${SIGN[@]}"} "$PKG"
echo "$PKG"
