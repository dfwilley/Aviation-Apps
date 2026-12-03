import Foundation

/// One saved runup: the RPM heard on both ignitions and on each one alone.
struct RunupRun: Codable, Identifiable, Equatable {
    var id = UUID()
    var date: Date
    /// RPM heard with both ignitions on.
    var both: Double
    /// RPM heard running on ignition 1 only.
    var ign1: Double
    /// RPM heard running on ignition 2 only.
    var ign2: Double
    /// What the tach showed on both ignitions, if it was typed in.
    var tach: Double?
    var note: String = ""
    /// Whether this run counts toward the baseline (the "normal" numbers).
    var inBaseline: Bool = false

    var drop1: Double { both - ign1 }
    var drop2: Double { both - ign2 }
    /// Difference between the two drops.
    var split: Double { abs(drop1 - drop2) }
    /// Engine Ear minus tach. Positive means the tach reads low.
    var tachDifference: Double? { tach.map { both - $0 } }
}

/// The normal numbers for this airplane: the average of the runs marked as baseline.
struct Baseline: Equatable {
    var count: Int
    var drop1: Double
    var drop2: Double
    var split: Double
    /// Average of (Engine Ear minus tach) over the baseline runs that had a tach reading.
    var tachDifference: Double?
}

enum BaselineMath {
    static func baseline(of runs: [RunupRun]) -> Baseline? {
        let chosen = runs.filter { $0.inBaseline }
        guard !chosen.isEmpty else { return nil }
        let n = Double(chosen.count)
        let tachs = chosen.compactMap { $0.tachDifference }
        return Baseline(
            count: chosen.count,
            drop1: chosen.reduce(0) { $0 + $1.drop1 } / n,
            drop2: chosen.reduce(0) { $0 + $1.drop2 } / n,
            split: chosen.reduce(0) { $0 + $1.split } / n,
            tachDifference: tachs.isEmpty ? nil : tachs.reduce(0, +) / Double(tachs.count)
        )
    }

    /// True when a number has moved from its baseline by the alert amount or more.
    static func stands(out value: Double, from baseline: Double, by alert: Double) -> Bool {
        abs(value - baseline) >= alert
    }
}

/// Turns a couple of seconds of readings into one captured number.
enum CaptureMath {
    enum Result: Equatable {
        case steady(Double)
        /// The readings wandered by this many RPM, too much to trust.
        case unsteady(Double)
        /// Not enough good readings (engine not heard clearly).
        case tooFew
    }

    static let minimumReadings = 5
    /// Readings must agree within this many RPM once the highest and lowest are dropped.
    static let steadyWithin = 30.0

    static func summarize(_ readings: [Double]) -> Result {
        guard readings.count >= minimumReadings else { return .tooFew }
        let sorted = readings.sorted()
        let trimmed = Array(sorted[1..<(sorted.count - 1)])
        let spread = trimmed[trimmed.count - 1] - trimmed[0]
        guard spread <= steadyWithin else { return .unsteady(spread) }
        let m = sorted.count
        let median = m % 2 == 1 ? sorted[m / 2] : 0.5 * (sorted[m / 2 - 1] + sorted[m / 2])
        return .steady(median)
    }
}

/// Saved runs, kept in a file on the phone.
final class RunStore: ObservableObject {
    @Published private(set) var runs: [RunupRun] = []
    private let fileURL: URL

    /// The first few saved runs are marked as baseline automatically.
    static let automaticBaselineRuns = 3

    init(fileURL: URL? = nil) {
        if let fileURL = fileURL {
            self.fileURL = fileURL
        } else {
            let docs = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
            self.fileURL = docs.appendingPathComponent("engine-ear-runs.json")
        }
        load()
    }

    var baseline: Baseline? { BaselineMath.baseline(of: runs) }

    func add(both: Double, ign1: Double, ign2: Double, tach: Double?, note: String, date: Date = Date()) {
        let auto = runs.count < RunStore.automaticBaselineRuns
        runs.insert(RunupRun(date: date, both: both, ign1: ign1, ign2: ign2, tach: tach, note: note, inBaseline: auto), at: 0)
        save()
    }

    func toggleBaseline(_ run: RunupRun) {
        guard let i = runs.firstIndex(where: { $0.id == run.id }) else { return }
        runs[i].inBaseline.toggle()
        save()
    }

    func delete(_ run: RunupRun) {
        runs.removeAll { $0.id == run.id }
        save()
    }

    /// The runs as a spreadsheet file (comma-separated), newest first.
    func csv() -> String {
        let f = ISO8601DateFormatter()
        var lines = ["date,both_rpm,on_1_rpm,on_2_rpm,drop_1,drop_2,difference,tach,ear_minus_tach,baseline,note"]
        for r in runs {
            let note = "\"" + r.note.replacingOccurrences(of: "\"", with: "\"\"") + "\""
            let fields: [String] = [
                f.string(from: r.date),
                String(format: "%.0f", r.both), String(format: "%.0f", r.ign1), String(format: "%.0f", r.ign2),
                String(format: "%.0f", r.drop1), String(format: "%.0f", r.drop2), String(format: "%.0f", r.split),
                r.tach.map { String(format: "%.0f", $0) } ?? "",
                r.tachDifference.map { String(format: "%.0f", $0) } ?? "",
                r.inBaseline ? "yes" : "no",
                note
            ]
            lines.append(fields.joined(separator: ","))
        }
        return lines.joined(separator: "\n") + "\n"
    }

    private func load() {
        guard let data = try? Data(contentsOf: fileURL) else { return }
        let decoder = JSONDecoder()
        decoder.dateDecodingStrategy = .iso8601
        if let saved = try? decoder.decode([RunupRun].self, from: data) { runs = saved }
    }

    private func save() {
        let encoder = JSONEncoder()
        encoder.dateEncodingStrategy = .iso8601
        encoder.outputFormatting = [.prettyPrinted]
        if let data = try? encoder.encode(runs) {
            try? data.write(to: fileURL, options: .atomic)
        }
    }
}
