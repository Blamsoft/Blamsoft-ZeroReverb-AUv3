# Zero Reverb (iOS and macOS AUv3)

Source code for **Zero Reverb**, an Audio Unit v3 (effect) app by [Blamsoft, Inc.](https://blamsoft.com), released under the MIT license.

Zero Reverb is the reverb effect from Blamsoft's Zero Hybrid Synthesizer as an Audio Unit v3 extension for iOS and macOS.

Load **Zero Reverb** as an AUv3 plug-in inside a host. The containing app installs the plug-in; it is not the effect by itself. On iOS, open it from GarageBand or AUM. On macOS, open it from GarageBand or Logic Pro.

- Audio Unit component (type / subtype / manufacturer): `aufx / fltr / Blam`
- iOS bundle IDs: `com.blamsoft.ZeroReverb`, `com.blamsoft.ZeroReverb.AppExtension` (App Store Connect app `1051938245`)
- macOS bundle IDs: `com.blamsoft.ZeroReverbMac`, `com.blamsoft.ZeroReverbMac.AppExtension` (App Store Connect app `6848907466`, SKU `ZeroReverbMac`)
- iOS marketing version: `1.2.1`
- macOS marketing version: `1.0`

## License

Blamsoft's code in this repository is released under the [MIT License](LICENSE). The Blamsoft name and logos are trademarks of Blamsoft, Inc.; the license covers the code, not the trademarks.

### Third-party code and notices
- Several files come from Apple's **AudioUnitV3Example** sample code (for example the `AUv3Host` app, `Utility/SimplePlayEngine.swift`, `DSPKernel.hpp/.mm`, `BufferedAudioBus.hpp` and `ParameterRamper.hpp`). They are used under Apple's sample code license, which is kept in `ZeroReverb/AudioUnit/LICENSE.txt` together with Apple's original `ZeroReverb/AudioUnit/README.md`. The MIT license in this repository covers Blamsoft's own code; Apple's notice applies to Apple's code.
- `CircularSlider.swift` (the rotary knob control in the framework) is third-party tutorial code by Yari D'areglia (based on his "BWCircularSlider" tutorial). It is **not covered by the MIT license** in this repository and keeps its original notice ("Copyright (c) 2014 Yari D'areglia. All rights reserved."), which is left unchanged in the file.

## Repository layout

The layout mirrors Blamsoft's internal source tree, so the relative paths inside the Xcode project keep working.

```
ZeroReverb/AudioUnit/ZeroFXReverb.xcodeproj   Xcode project (iOS app, iOS extension, shared DSP, macOS app, macOS extension)
ZeroReverb/AudioUnit/ZeroFXReverbApp/            containing iOS app (includes the PDF user manual)
ZeroReverb/AudioUnit/ZeroFXReverbAppExtension/   the iOS Audio Unit app extension
ZeroReverb/AudioUnit/ZeroFXReverbFramework/   shared Audio Unit, DSP kernel and DSP code (iOS and macOS compile these same files)
ZeroReverb/AudioUnit/ZeroReverbMac/            native macOS app that contains the Audio Unit
ZeroReverb/AudioUnit/ZeroReverbMacExtension/   macOS Audio Unit extension (factory only; DSP stays in the shared sources)
ZeroReverb/AudioUnit/AUv3Host/            Apple's sample Audio Unit host, used for testing
ZeroReverb/AudioUnit/Utility/             SimplePlayEngine (Apple sample code)
```

## Building

No proprietary SDK is needed: the project uses only Apple's iOS and macOS SDKs (AudioToolbox, AVFoundation, CoreAudioKit).

1. Open `ZeroReverb/AudioUnit/ZeroFXReverb.xcodeproj` in Xcode on a Mac.
2. In Signing & Capabilities, choose your own development team for each target (the Release configuration used for TestFlight keeps Blamsoft's distribution settings), and change the `com.blamsoft.*` bundle IDs if you will sign the app yourself.
3. Build and run the **ZeroFXReverbApp** scheme on an iOS device or simulator. The app installs the Audio Unit. Load Zero Reverb as an AUv3 plug-in in GarageBand, AUM, or the included AUv3Host.
4. Build the **ZeroReverbMac** scheme for My Mac. It is a native macOS app (not Mac Catalyst) with bundle ID `com.blamsoft.ZeroReverbMac`. The Audio Unit extension is `com.blamsoft.ZeroReverbMac.AppExtension`. Both compile the same DSP and kernel sources as the iOS plug-in. The component type / subtype / manufacturer stays `aufx / fltr / Blam`. The Mac window tells you to load the plug-in in GarageBand or Logic Pro.

The iOS deployment target is 13.0 and the macOS deployment target is 12.0. App Store Connect rejects an upload whose minimum iOS version is below 13.

Host-free DSP tests (odd block sizes, parameter automation, reset, state round-trip, and factory presets) run with `bash tests/run_kernel_tests.sh` on Linux or macOS.

## What is not in this repository

- The demo player loads `drumLoop.caf` (see `Utility/SimplePlayEngine.swift`), Apple's sample loop, which is not in Blamsoft's source tree for this app. Add any short audio file with that name to the app targets.
- Code signing secrets: distribution certificates and the App Store Connect API key stay in GitHub Actions secrets and are not in this repository.
- Personal Xcode user data (`xcuserdata`), source art (Illustrator/Photoshop files), App Store marketing images, demo songs and business documents.

## Support and contributions

This code is published as-is, without warranty (see [LICENSE](LICENSE)). Questions: https://blamsoft.com
