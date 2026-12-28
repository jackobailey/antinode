#!/bin/bash
# Makes the Mac installer, Antinode-Mac.pkg, out of what tools/xcode.sh made: bash tools/pkg.sh
# It puts both plugins in the person's own Library, where every music program looks and no password is needed. A plugin that an installer puts there is not held back by the Mac the way a downloaded one is.
set -e; cd "$(dirname "$0")/.."; VER=$(cat VERSION); O=build/out; T=build/pkg; rm -rf "$T"; mkdir -p "$T/root/VST3" "$T/root/Components"
cp -R "$O/Antinode.vst3" "$T/root/VST3/"; cp -R "$O/Antinode.component" "$T/root/Components/"; xattr -cr "$T/root"
one() { cat <<P
<dict><key>RootRelativeBundlePath</key><string>$1</string><key>BundleIsRelocatable</key><false/><key>BundleIsVersionChecked</key><false/><key>BundleHasStrictIdentifier</key><true/><key>BundleOverwriteAction</key><string>upgrade</string></dict>
P
}
cat > "$T/parts.plist" <<P
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><array>
$(one VST3/Antinode.vst3)
$(one Components/Antinode.component)
</array></plist>
P
pkgbuild --quiet --root "$T/root" --component-plist "$T/parts.plist" --identifier audio.antinode.plugins --version "$VER" --install-location /Library/Audio/Plug-Ins "$T/plugins.pkg"
cat > "$T/about.xml" <<P
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>Antinode</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <domains enable_anywhere="false" enable_currentUserHome="true" enable_localSystem="false"/>
  <volume-check><allowed-os-versions><os-version min="10.15"/></allowed-os-versions></volume-check>
  <choices-outline><line choice="all"/></choices-outline>
  <choice id="all" title="Antinode"><pkg-ref id="audio.antinode.plugins"/></choice>
  <pkg-ref id="audio.antinode.plugins" version="$VER">plugins.pkg</pkg-ref>
</installer-gui-script>
P
productbuild --quiet --distribution "$T/about.xml" --package-path "$T" "$O/Antinode-Mac.pkg"; ls -la "$O/Antinode-Mac.pkg"
