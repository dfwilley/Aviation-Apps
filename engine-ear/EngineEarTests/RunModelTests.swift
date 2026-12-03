import XCTest
@testable import EngineEar

/// Checks the drop, baseline and capture arithmetic against hand-worked numbers.
final class RunModelTests: XCTestCase {

    func testDrops() {
        let run = RunupRun(date: Date(), both: 1800, ign1: 1750, ign2: 1730, tach: 1810)
        XCTAssertEqual(run.drop1, 50)
        XCTAssertEqual(run.drop2, 70)
        XCTAssertEqual(run.split, 20)
        XCTAssertEqual(run.tachDifference, -10)
        XCTAssertNil(RunupRun(date: Date(), both: 1800, ign1: 1750, ign2: 1730, tach: nil).tachDifference)
    }

    func testBaselineIsTheAverageOfStarredRuns() {
        let runs = [
            RunupRun(date: Date(), both: 1800, ign1: 1750, ign2: 1730, tach: 1810, inBaseline: true),   // 50, 70, split 20, tach -10
            RunupRun(date: Date(), both: 1790, ign1: 1730, ign2: 1730, tach: nil, inBaseline: true),    // 60, 60, split 0
            RunupRun(date: Date(), both: 1800, ign1: 1600, ign2: 1790, tach: 1700, inBaseline: false)   // not counted
        ]
        let b = BaselineMath.baseline(of: runs)
        XCTAssertEqual(b?.count, 2)
        XCTAssertEqual(b?.drop1 ?? 0, 55, accuracy: 0.001)
        XCTAssertEqual(b?.drop2 ?? 0, 65, accuracy: 0.001)
        XCTAssertEqual(b?.split ?? 0, 10, accuracy: 0.001)
        XCTAssertEqual(b?.tachDifference ?? 0, -10, accuracy: 0.001)
        XCTAssertNil(BaselineMath.baseline(of: [runs[2]]))
    }

    func testStandsOut() {
        XCTAssertTrue(BaselineMath.stands(out: 80, from: 55, by: 25))
        XCTAssertTrue(BaselineMath.stands(out: 30, from: 55, by: 25))
        XCTAssertFalse(BaselineMath.stands(out: 79, from: 55, by: 25))
    }

    func testCapture() {
        XCTAssertEqual(CaptureMath.summarize([1800, 1802, 1798, 1801, 1799, 1803, 1800]), .steady(1800))
        // One wild reading (half speed) is dropped before judging steadiness.
        XCTAssertEqual(CaptureMath.summarize([1800, 1802, 900, 1801, 1799, 1803]), .steady(1800.5))
        XCTAssertEqual(CaptureMath.summarize([1800, 1802, 1798]), .tooFew)
        XCTAssertEqual(CaptureMath.summarize([1800, 1790, 1770, 1750, 1740, 1730, 1720]), .unsteady(60))
    }

    func testStoreSavesAndStarsTheFirstRuns() throws {
        let url = FileManager.default.temporaryDirectory.appendingPathComponent("engine-ear-test-\(UUID().uuidString).json")
        defer { try? FileManager.default.removeItem(at: url) }
        let store = RunStore(fileURL: url)
        for i in 0..<4 {
            store.add(both: 1800, ign1: 1750 - Double(i), ign2: 1740, tach: nil, note: "run \(i)")
        }
        XCTAssertEqual(store.runs.count, 4)
        // Newest first; the first three saved are starred, the fourth is not.
        XCTAssertFalse(store.runs[0].inBaseline)
        XCTAssertTrue(store.runs[1].inBaseline && store.runs[2].inBaseline && store.runs[3].inBaseline)
        XCTAssertEqual(store.baseline?.count, 3)
        XCTAssertEqual(store.baseline?.drop1 ?? 0, 51, accuracy: 0.001)

        let again = RunStore(fileURL: url)
        XCTAssertEqual(again.runs.count, 4)
        XCTAssertEqual(again.runs[0].note, "run 3")

        again.toggleBaseline(again.runs[0])
        XCTAssertEqual(again.baseline?.count, 4)
        again.delete(again.runs[0])
        XCTAssertEqual(RunStore(fileURL: url).runs.count, 3)
        XCTAssertTrue(again.csv().hasPrefix("date,both_rpm"))
        XCTAssertEqual(again.csv().split(separator: "\n").count, 4)
    }
}
