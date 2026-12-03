import SwiftUI

struct SettingsView: View {
    @EnvironmentObject private var listener: AudioListener
    @AppStorage(Prefs.blades) private var blades = Prefs.defaultBlades
    @AppStorage(Prefs.cylinders) private var cylinders = Prefs.defaultCylinders
    @AppStorage(Prefs.alertRPM) private var alertRPM = Prefs.defaultAlertRPM
    @AppStorage(Prefs.names) private var namesRaw = IgnitionNames.numbers.rawValue

    private var version: String {
        let v = Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? ""
        let b = Bundle.main.object(forInfoDictionaryKey: "CFBundleVersion") as? String ?? ""
        return "\(v) (build \(b))"
    }

    var body: some View {
        NavigationStack {
            Form {
                Section {
                    Picker("Prop blades", selection: $blades) {
                        Text("2").tag(2)
                        Text("3").tag(3)
                        Text("4").tag(4)
                    }
                    Picker("Cylinders", selection: $cylinders) {
                        Text("4").tag(4)
                        Text("6").tag(6)
                    }
                } header: {
                    Text("Engine and prop")
                } footer: {
                    Text("Set for N721NE: a 4-cylinder Lycoming and a 2-blade Hartzell. The app counts \(RPMEstimator.pulsesPerRev(blades: blades, cylinders: cylinders)) sound pulse\(RPMEstimator.pulsesPerRev(blades: blades, cylinders: cylinders) == 1 ? "" : "s") per turn of the crankshaft. If these are set wrong the RPM will read wrong by a fixed ratio.")
                }

                Section {
                    Picker("Ignitions are called", selection: $namesRaw) {
                        ForEach(IgnitionNames.allCases) { n in
                            Text(n.label).tag(n.rawValue)
                        }
                    }
                    Stepper(value: $alertRPM, in: 5...100, step: 5) {
                        HStack {
                            Text("Highlight a change of")
                            Spacer()
                            Text("\(Fmt.rpm(alertRPM)) RPM").monospacedDigit()
                        }
                    }
                } header: {
                    Text("Ignition check")
                } footer: {
                    Text("A drop that is this far from your baseline is shown in orange. It is a notice that something changed, not a limit.")
                }

                Section {
                    if listener.isRecordingClip {
                        HStack {
                            ProgressView()
                            Text("Recording \(Int(AudioListener.clipSeconds)) seconds…")
                        }
                    } else {
                        Button("Record a \(Int(AudioListener.clipSeconds))-second test clip") {
                            if listener.state != .listening { listener.start() }
                            DispatchQueue.main.asyncAfter(deadline: .now() + 0.6) { listener.recordClip() }
                        }
                    }
                    if let url = listener.clipURL {
                        ShareLink(item: url) {
                            Label("Share the clip", systemImage: "square.and.arrow.up")
                        }
                    }
                } header: {
                    Text("If the RPM reads wrong")
                } footer: {
                    Text("With the engine running, record a clip and note what the tach showed. Send both to Claude so the listening can be tuned to this airplane. Nothing else the app hears is ever saved or sent.")
                }

                Section("About") {
                    HStack {
                        Text("Version")
                        Spacer()
                        Text(version).foregroundStyle(.secondary)
                    }
                    Text("Engine Ear works out RPM from the hum of the engine and prop, using the phone's own microphone. It is a cross-check, not an instrument. Runs are kept on this phone only.")
                        .font(.footnote)
                        .foregroundStyle(.secondary)
                }
            }
            .navigationTitle("Settings")
        }
    }
}
