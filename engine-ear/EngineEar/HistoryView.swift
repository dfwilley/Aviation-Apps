import SwiftUI

/// Saved runs and the baseline they are compared with.
struct HistoryView: View {
    @EnvironmentObject private var store: RunStore
    @AppStorage(Prefs.alertRPM) private var alertRPM = Prefs.defaultAlertRPM
    @AppStorage(Prefs.names) private var namesRaw = IgnitionNames.numbers.rawValue
    @State private var pendingDelete: RunupRun?

    private var names: IgnitionNames { IgnitionNames(rawValue: namesRaw) ?? .numbers }

    private static let dateFormat: DateFormatter = {
        let f = DateFormatter()
        f.dateStyle = .medium
        f.timeStyle = .short
        return f
    }()

    var body: some View {
        NavigationStack {
            List {
                Section("Baseline") {
                    if let b = store.baseline {
                        row("Drop on \(names.first)", "\(Fmt.rpm(b.drop1)) RPM")
                        row("Drop on \(names.second)", "\(Fmt.rpm(b.drop2)) RPM")
                        row("Difference between them", "\(Fmt.rpm(b.split)) RPM")
                        if let t = b.tachDifference {
                            row("Ear minus tach", "\(Fmt.signed(t)) RPM")
                        }
                        Text("The average of the \(b.count) run\(b.count == 1 ? "" : "s") marked with a star. Tap a star to add or remove a run.")
                            .font(.footnote)
                            .foregroundStyle(.secondary)
                    } else {
                        Text("No baseline yet. The first \(RunStore.automaticBaselineRuns) runs you save are starred as the baseline. After that, star the runs you want to count as normal.")
                            .font(.footnote)
                            .foregroundStyle(.secondary)
                    }
                }
                Section("Runs") {
                    if store.runs.isEmpty {
                        Text("No saved runs.")
                            .foregroundStyle(.secondary)
                    }
                    ForEach(store.runs) { run in
                        runRow(run)
                            .swipeActions {
                                Button("Delete", role: .destructive) { pendingDelete = run }
                            }
                    }
                }
            }
            .navigationTitle("History")
            .toolbar {
                if !store.runs.isEmpty {
                    ShareLink(item: store.csv(), subject: Text("Engine Ear runs")) {
                        Label("Share", systemImage: "square.and.arrow.up")
                    }
                }
            }
            .confirmationDialog("Delete this run?", isPresented: Binding(
                get: { pendingDelete != nil },
                set: { if !$0 { pendingDelete = nil } }
            ), titleVisibility: .visible) {
                Button("Delete", role: .destructive) {
                    if let run = pendingDelete { store.delete(run) }
                    pendingDelete = nil
                }
                Button("Cancel", role: .cancel) { pendingDelete = nil }
            }
        }
    }

    private func row(_ title: String, _ value: String) -> some View {
        HStack {
            Text(title)
            Spacer()
            Text(value).monospacedDigit().fontWeight(.semibold)
        }
    }

    private func runRow(_ run: RunupRun) -> some View {
        let base = store.baseline
        func color(_ value: Double, _ usual: Double?) -> Color {
            guard let usual = usual, !run.inBaseline || (base?.count ?? 0) > 1 else { return .primary }
            return BaselineMath.stands(out: value, from: usual, by: alertRPM) ? .orange : .primary
        }
        return HStack(alignment: .top, spacing: 12) {
            Button {
                store.toggleBaseline(run)
            } label: {
                Image(systemName: run.inBaseline ? "star.fill" : "star")
                    .foregroundStyle(run.inBaseline ? Color.yellow : Color.secondary)
                    .font(.title3)
            }
            .buttonStyle(.plain)
            .accessibilityLabel(run.inBaseline ? "In the baseline. Tap to remove." : "Not in the baseline. Tap to add.")
            VStack(alignment: .leading, spacing: 3) {
                Text(HistoryView.dateFormat.string(from: run.date))
                    .font(.subheadline.weight(.semibold))
                Text("Both \(Fmt.rpm(run.both)) · on \(names.first) \(Fmt.rpm(run.ign1)) · on \(names.second) \(Fmt.rpm(run.ign2))")
                    .font(.footnote)
                    .foregroundStyle(.secondary)
                HStack(spacing: 14) {
                    Text("Drop \(names.first): \(Fmt.rpm(run.drop1))").foregroundStyle(color(run.drop1, base?.drop1))
                    Text("Drop \(names.second): \(Fmt.rpm(run.drop2))").foregroundStyle(color(run.drop2, base?.drop2))
                }
                .font(.callout.monospacedDigit())
                if let t = run.tachDifference, let tach = run.tach {
                    Text("Tach \(Fmt.rpm(tach)), Ear minus tach \(Fmt.signed(t))")
                        .font(.footnote)
                        .foregroundStyle(.secondary)
                }
                if !run.note.isEmpty {
                    Text(run.note).font(.footnote)
                }
            }
        }
        .padding(.vertical, 2)
    }
}
