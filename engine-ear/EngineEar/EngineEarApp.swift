import SwiftUI

@main
struct EngineEarApp: App {
    @StateObject private var listener = AudioListener()
    @StateObject private var store = RunStore()

    var body: some Scene {
        WindowGroup {
            ContentView()
                .environmentObject(listener)
                .environmentObject(store)
                .preferredColorScheme(.dark)
        }
    }
}

/// Settings shared by the screens, saved on the phone.
enum Prefs {
    static let blades = "blades"
    static let cylinders = "cylinders"
    static let alertRPM = "alertRPM"
    static let names = "ignitionNames"

    static let defaultBlades = 2
    static let defaultCylinders = 4
    /// A drop that has moved this many RPM from its baseline is highlighted.
    static let defaultAlertRPM = 25.0
}

/// What the two ignitions are called on the screen.
enum IgnitionNames: String, CaseIterable, Identifiable {
    case numbers, leftRight, letters
    var id: String { rawValue }

    var first: String {
        switch self {
        case .numbers: return "1"
        case .leftRight: return "Left"
        case .letters: return "A"
        }
    }
    var second: String {
        switch self {
        case .numbers: return "2"
        case .leftRight: return "Right"
        case .letters: return "B"
        }
    }
    var label: String { "\(first) and \(second)" }
}

struct ContentView: View {
    @EnvironmentObject private var listener: AudioListener
    @AppStorage(Prefs.blades) private var blades = Prefs.defaultBlades
    @AppStorage(Prefs.cylinders) private var cylinders = Prefs.defaultCylinders

    var body: some View {
        TabView {
            RunupView()
                .tabItem { Label("Runup", systemImage: "ear") }
            HistoryView()
                .tabItem { Label("History", systemImage: "list.bullet.rectangle") }
            SettingsView()
                .tabItem { Label("Settings", systemImage: "gearshape") }
        }
        .onAppear { applyEngine() }
        .onChange(of: blades) { _ in applyEngine() }
        .onChange(of: cylinders) { _ in applyEngine() }
    }

    private func applyEngine() {
        listener.configure(pulsesPerRev: RPMEstimator.pulsesPerRev(blades: blades, cylinders: cylinders))
    }
}

enum Fmt {
    static func rpm(_ v: Double) -> String { String(format: "%.0f", v) }
    static func signed(_ v: Double) -> String {
        let r = v.rounded()
        if r == 0 { return "0" }
        return String(format: "%+.0f", r)
    }
}
