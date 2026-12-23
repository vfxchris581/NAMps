# Signing and notarising the macOS build

Needs an Apple Developer Program membership and a **Developer ID Application** certificate in the login keychain.

    export CODESIGN_IDENTITY="Developer ID Application: Your Name (TEAMID)"
    installer/make_dmg.sh build/NAMps_artefacts/Release 0.2.0
    codesign --sign "$CODESIGN_IDENTITY" --timestamp dist/NAMps-0.2.0-macOS-universal.dmg
    xcrun notarytool store-credentials namps --apple-id you@example.com --team-id TEAMID
    xcrun notarytool submit dist/NAMps-0.2.0-macOS-universal.dmg --keychain-profile namps --wait
    xcrun stapler staple dist/NAMps-0.2.0-macOS-universal.dmg

`make_dmg.sh` signs the app and plugin with the hardened runtime and the audio-input entitlement when `CODESIGN_IDENTITY` is set. Otherwise the build is ad-hoc signed and macOS asks before opening it the first time (System Settings, Privacy and Security, Open Anyway).
