import SwiftUI

@main
struct ZeroReverbMacApp: App {
    var body: some Scene {
        WindowGroup {
            VStack(alignment: .leading, spacing: 12) {
                Text("Zero Reverb")
                    .font(.title)
                Text("This app installs the Zero Reverb Audio Unit. Load Zero Reverb as an AUv3 plug-in inside a host such as GarageBand or Logic Pro. It uses the same DSP as the iOS plug-in. This window is not the effect.")
                    .fixedSize(horizontal: false, vertical: true)
            }
            .padding(24)
            .frame(minWidth: 440, minHeight: 180)
        }
    }
}
