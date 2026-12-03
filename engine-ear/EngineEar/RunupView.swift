import SwiftUI

/// The main screen: live RPM, the tach cross-check, and the three captures
/// (both ignitions, then each one alone) that give the drops.
struct RunupView: View {
    @EnvironmentObject private var listener: AudioListener
    @EnvironmentObject private var store: RunStore
    @AppStorage(Prefs.alertRPM) private var alertRPM = Prefs.defaultAlertRPM
    @AppStorage(Prefs.names) private var namesRaw = IgnitionNames.numbers.rawValue

    enum Slot: String { case both, first, second }

    @State private var both: Double?
    @State private var first: Double?
    @State private var second: Double?
    @State private var capturing: Slot?
    @State private var message: String?
    @State private var tachText = ""
    @State private var note = ""
    @State private var savedNotice = false
    @FocusState private var typing: Bool

    private static let captureSeconds = 2.5

    private var names: IgnitionNames { IgnitionNames(rawValue: namesRaw) ?? .numbers }
    private var tach: Double? {
        guard let v = Double(tachText.trimmingCharacters(in: .whitespaces)), v >= 300, v <= 3500 else { return nil }
        return v
    }

    var body: some View {
        NavigationStack {
            ScrollView {
                VStack(spacing: 14) {
                    liveCard
                    tachCard
                    captureCard
                    if both != nil && (first != nil || second != nil) { resultCard }
                    Text("A cross-check only. The tach, the engine monitor and the engine maker's limits are what count.")
                        .font(.footnote)
                        .foregroundStyle(.secondary)
                        .multilineTextAlignment(.center)
                        .padding(.horizontal)
                }
                .padding()
            }
            .navigationTitle("Engine Ear")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItemGroup(placement: .keyboard) {
                    Spacer()
                    Button("Done") { typing = false }
                }
            }
        }
        .onAppear { listener.start() }
        .onChange(of: tachText) { _ in listener.setHint(tach) }
    }

    // MARK: Live reading

    private var liveCard: some View {
        VStack(spacing: 6) {
            Text(listener.reading.map { Fmt.rpm($0.rpm) } ?? "– – – –")
                .font(.system(size: 84, weight: .bold, design: .rounded))
                .monospacedDigit()
                .minimumScaleFactor(0.5)
                .lineLimit(1)
                .foregroundStyle(listener.reading == nil ? Color.secondary : Color.primary)
                .accessibilityLabel(listener.reading.map { "\(Fmt.rpm($0.rpm)) RPM" } ?? "No reading")
            Text("RPM BY EAR")
                .font(.caption.weight(.semibold))
                .foregroundStyle(.secondary)
            TraceView(samples: listener.recent)
                .frame(height: 44)
            statusLine
        }
        .padding()
        .frame(maxWidth: .infinity)
        .background(Color(.secondarySystemBackground), in: RoundedRectangle(cornerRadius: 16))
    }

    @ViewBuilder private var statusLine: some View {
        switch listener.state {
        case .listening:
            VStack(spacing: 6) {
                ProgressView(value: listener.level)
                    .tint(listener.overloaded ? .red : .green)
                if listener.overloaded {
                    Text("Too loud for the microphone. Move the phone away from the noise or cover its bottom edge.")
                        .foregroundStyle(.red)
                } else if listener.reading == nil {
                    Text("Listening. No steady engine note yet.")
                        .foregroundStyle(.secondary)
                } else {
                    Text("Engine heard.")
                        .foregroundStyle(.green)
                }
            }
            .font(.footnote)
            .multilineTextAlignment(.center)
        case .stopped:
            Button("Start listening") { listener.start() }
                .buttonStyle(.borderedProminent)
        case .noPermission:
            Text("Engine Ear needs the microphone. Turn it on in the iPhone's Settings, under Privacy & Security, Microphone.")
                .font(.footnote)
                .foregroundStyle(.orange)
                .multilineTextAlignment(.center)
        case .failed(let why):
            VStack(spacing: 6) {
                Text(why).font(.footnote).foregroundStyle(.orange).multilineTextAlignment(.center)
                Button("Try again") { listener.start() }.buttonStyle(.bordered)
            }
        }
    }

    // MARK: Tach cross-check

    private var tachCard: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack {
                Text("Tach shows")
                    .font(.headline)
                Spacer()
                TextField("RPM", text: $tachText)
                    .keyboardType(.numberPad)
                    .focused($typing)
                    .multilineTextAlignment(.trailing)
                    .font(.title2.monospacedDigit())
                    .frame(width: 110)
                    .padding(.vertical, 6)
                    .padding(.horizontal, 10)
                    .background(Color(.tertiarySystemBackground), in: RoundedRectangle(cornerRadius: 8))
            }
            if let tach = tach {
                let heard = both ?? listener.reading?.rpm
                if let heard = heard {
                    let diff = heard - tach
                    HStack {
                        Text("Ear minus tach")
                        Spacer()
                        Text("\(Fmt.signed(diff)) RPM")
                            .font(.title3.weight(.semibold).monospacedDigit())
                    }
                    if let usual = store.baseline?.tachDifference {
                        Text("Usually \(Fmt.signed(usual)) RPM on your baseline runs.")
                            .font(.footnote)
                            .foregroundStyle(BaselineMath.stands(out: diff, from: usual, by: alertRPM) ? Color.orange : Color.secondary)
                    }
                }
                Text("While a tach number is typed in, the Ear only looks within 20% of it, which stops it reading half or double.")
                    .font(.footnote)
                    .foregroundStyle(.secondary)
            } else {
                Text("Optional. Type what the tach reads on both ignitions to compare.")
                    .font(.footnote)
                    .foregroundStyle(.secondary)
            }
        }
        .padding()
        .background(Color(.secondarySystemBackground), in: RoundedRectangle(cornerRadius: 16))
    }

    // MARK: Captures

    private var captureCard: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text("Ignition check")
                .font(.headline)
            Text("Hold the RPM steady, then tap each box while that ignition setting is selected. It listens for about 3 seconds.")
                .font(.footnote)
                .foregroundStyle(.secondary)
            HStack(spacing: 10) {
                tile(.both, title: "BOTH", value: both)
                tile(.first, title: "ON \(names.first.uppercased())", value: first)
                tile(.second, title: "ON \(names.second.uppercased())", value: second)
            }
            if let message = message {
                Text(message)
                    .font(.footnote)
                    .foregroundStyle(.orange)
            }
        }
        .padding()
        .background(Color(.secondarySystemBackground), in: RoundedRectangle(cornerRadius: 16))
    }

    private func tile(_ slot: Slot, title: String, value: Double?) -> some View {
        Button {
            capture(slot)
        } label: {
            VStack(spacing: 6) {
                Text(title)
                    .font(.caption.weight(.bold))
                    .lineLimit(1)
                    .minimumScaleFactor(0.6)
                if capturing == slot {
                    ProgressView()
                        .frame(height: 34)
                } else {
                    Text(value.map { Fmt.rpm($0) } ?? "Tap")
                        .font(.system(size: 28, weight: .bold, design: .rounded))
                        .monospacedDigit()
                        .minimumScaleFactor(0.6)
                        .lineLimit(1)
                        .frame(height: 34)
                }
            }
            .frame(maxWidth: .infinity, minHeight: 84)
            .background(value == nil ? Color.accentColor.opacity(0.25) : Color.green.opacity(0.25),
                        in: RoundedRectangle(cornerRadius: 12))
            .overlay(RoundedRectangle(cornerRadius: 12).stroke(value == nil ? Color.accentColor : Color.green, lineWidth: 1.5))
        }
        .buttonStyle(.plain)
        .disabled(capturing != nil || listener.state != .listening)
        .accessibilityIdentifier("capture-\(slot.rawValue)")
    }

    private func capture(_ slot: Slot) {
        typing = false
        message = nil
        savedNotice = false
        capturing = slot
        let started = Date()
        DispatchQueue.main.asyncAfter(deadline: .now() + RunupView.captureSeconds) {
            let result = CaptureMath.summarize(listener.readings(since: started))
            capturing = nil
            switch result {
            case .steady(let rpm):
                switch slot {
                case .both: both = rpm
                case .first: first = rpm
                case .second: second = rpm
                }
            case .unsteady(let spread):
                message = "The RPM moved about \(Fmt.rpm(spread)) while listening. Let it settle and tap again."
            case .tooFew:
                message = "The engine wasn't heard clearly enough. Check the top of the screen shows a number, then tap again."
            }
        }
    }

    // MARK: Results

    private var resultCard: some View {
        let base = store.baseline
        let d1 = both.flatMap { b in first.map { b - $0 } }
        let d2 = both.flatMap { b in second.map { b - $0 } }
        let split = d1.flatMap { a in d2.map { abs(a - $0) } }
        return VStack(alignment: .leading, spacing: 10) {
            Text("Drops")
                .font(.headline)
            dropRow("Drop on \(names.first)", value: d1, usual: base?.drop1)
            dropRow("Drop on \(names.second)", value: d2, usual: base?.drop2)
            dropRow("Difference between them", value: split, usual: base?.split)
            if base == nil {
                Text("No baseline yet. Your first \(RunStore.automaticBaselineRuns) saved runs become the baseline.")
                    .font(.footnote)
                    .foregroundStyle(.secondary)
            }
            if both != nil && first != nil && second != nil {
                TextField("Note (optional)", text: $note)
                    .focused($typing)
                    .textFieldStyle(.roundedBorder)
                HStack {
                    Button {
                        save()
                    } label: {
                        Label("Save this run", systemImage: "square.and.arrow.down")
                            .frame(maxWidth: .infinity)
                    }
                    .buttonStyle(.borderedProminent)
                    Button("Clear") { clear() }
                        .buttonStyle(.bordered)
                }
            } else {
                Button("Clear") { clear() }
                    .buttonStyle(.bordered)
            }
            if savedNotice {
                Text("Saved. See the History tab.")
                    .font(.footnote)
                    .foregroundStyle(.green)
            }
        }
        .padding()
        .background(Color(.secondarySystemBackground), in: RoundedRectangle(cornerRadius: 16))
    }

    private func dropRow(_ title: String, value: Double?, usual: Double?) -> some View {
        let standsOut: Bool = {
            guard let value = value, let usual = usual else { return false }
            return BaselineMath.stands(out: value, from: usual, by: alertRPM)
        }()
        return VStack(alignment: .leading, spacing: 2) {
            HStack {
                Text(title)
                Spacer()
                Text(value.map { "\(Fmt.rpm($0)) RPM" } ?? "–")
                    .font(.title3.weight(.semibold).monospacedDigit())
                    .foregroundStyle(standsOut ? Color.orange : Color.primary)
            }
            if let value = value, let usual = usual {
                Text("Baseline \(Fmt.rpm(usual)), now \(Fmt.signed(value - usual))")
                    .font(.footnote)
                    .foregroundStyle(standsOut ? Color.orange : Color.secondary)
            }
        }
    }

    private func save() {
        guard let both = both, let first = first, let second = second else { return }
        store.add(both: both, ign1: first, ign2: second, tach: tach,
                  note: note.trimmingCharacters(in: .whitespacesAndNewlines))
        clear()
        savedNotice = true
    }

    private func clear() {
        both = nil
        first = nil
        second = nil
        message = nil
        note = ""
        savedNotice = false
    }
}

/// A small line showing the last 30 seconds of RPM, so a drop can be seen.
struct TraceView: View {
    let samples: [AudioListener.Sample]

    var body: some View {
        GeometryReader { geo in
            let now = Date()
            let window = 30.0
            let shown = samples.filter { now.timeIntervalSince($0.time) <= window }
            if shown.count >= 2, let lo = shown.map({ $0.rpm }).min(), let hi = shown.map({ $0.rpm }).max() {
                let span = max(hi - lo, 100)
                let mid = (hi + lo) / 2
                Path { path in
                    for (i, s) in shown.enumerated() {
                        let x = geo.size.width * (1 - now.timeIntervalSince(s.time) / window)
                        let y = geo.size.height * (0.5 - (s.rpm - mid) / span * 0.9)
                        if i == 0 { path.move(to: CGPoint(x: x, y: y)) } else { path.addLine(to: CGPoint(x: x, y: y)) }
                    }
                }
                .stroke(Color.accentColor, lineWidth: 2)
            } else {
                Rectangle().fill(Color.clear)
            }
        }
        .accessibilityHidden(true)
    }
}
