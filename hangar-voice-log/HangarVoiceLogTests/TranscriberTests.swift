import XCTest
@testable import HangarVoiceLog

final class TranscriberTests: XCTestCase {

    // MARK: Cutting a long recording into pieces

    func testShortRecordingIsNotCut() {
        let levels = [Float](repeating: 0.5, count: 30 * 10)
        XCTAssertEqual(Transcriber.cutPoints(levels: levels, perSecond: 10, shortest: 20, longest: 40), [])
    }

    func testLongRecordingIsCutAtTheQuietMoment() {
        // 90 seconds of talking with a pause at 0:32 and another at 1:05.
        var levels = [Float](repeating: 0.5, count: 90 * 10)
        levels[320] = 0.01
        levels[650] = 0.01
        XCTAssertEqual(Transcriber.cutPoints(levels: levels, perSecond: 10, shortest: 20, longest: 40), [320, 650])
    }

    func testEveryPieceIsShortEnough() {
        // Five minutes with no pause at all.
        let levels = [Float](repeating: 0.5, count: 300 * 10)
        let cuts = Transcriber.cutPoints(levels: levels, perSecond: 10, shortest: 20, longest: 40)
        let edges = [0] + cuts + [levels.count]
        for index in 0..<(edges.count - 1) {
            XCTAssertGreaterThan(edges[index + 1], edges[index])
            XCTAssertLessThanOrEqual(edges[index + 1] - edges[index], 40 * 10)
        }
    }

    // MARK: Joining the recognizer's running results

    func testGrowingResultsKeepOnlyTheLatest() {
        var joiner = TranscriptJoiner()
        joiner.add("Changed")
        joiner.add("Changed the oil")
        joiner.add("Changed the oil and filter.")
        XCTAssertEqual(joiner.text, "Changed the oil and filter.")
    }

    func testTextIsKeptWhenTheRecognizerStartsOver() {
        var joiner = TranscriptJoiner()
        joiner.add("Changed the oil and filter and checked for leaks.")
        joiner.add("Safety")
        joiner.add("Safety wired the filter.")
        XCTAssertEqual(joiner.text, "Changed the oil and filter and checked for leaks. Safety wired the filter.")
    }

    func testTextIsKeptWhenTheNewResultBeginsLaterInTheRecording() {
        var joiner = TranscriptJoiner()
        joiner.add("Removed the cowling.", startsAt: 0.4)
        joiner.add("Inspected the exhaust.", startsAt: 9.0)
        XCTAssertEqual(joiner.text, "Removed the cowling. Inspected the exhaust.")
    }

    func testACorrectedResultReplacesTheOneBefore() {
        var joiner = TranscriptJoiner()
        joiner.add("Torqued the spark plugs to thirty five", startsAt: 0.3)
        joiner.add("Torqued the spark plugs to 35 ft-lbs.", startsAt: 0.3)
        XCTAssertEqual(joiner.text, "Torqued the spark plugs to 35 ft-lbs.")
    }

    func testEmptyResultsAreIgnored() {
        var joiner = TranscriptJoiner()
        joiner.add("Checked tire pressure.")
        joiner.add("  ")
        XCTAssertEqual(joiner.text, "Checked tire pressure.")
    }

    func testASettledResultWithItsRealTimeIsNotAddedTwice() {
        // What the phone did on December 31, 2026: running results came with a start time of zero,
        // then the settled version of the same words came with its real time, and each part showed twice.
        var joiner = TranscriptJoiner()
        joiner.add("Performed a new weight", startsAt: 0)
        joiner.add("Performed a new weight and balance after painting the aircraft", startsAt: 0)
        joiner.add("Performed a new weight and balance after painting the aircraft", startsAt: 2.4)
        joiner.add("New", startsAt: 0)
        joiner.add("New empty weight is 1272 pounds", startsAt: 0)
        joiner.add("New empty weight is 1272 pounds", startsAt: 14.8)
        joiner.add("And CG position is 80.89 inches", startsAt: 0)
        joiner.add("And CG position is 80.89 inches", startsAt: 21.3)
        XCTAssertEqual(joiner.text, "Performed a new weight and balance after painting the aircraft New empty weight is 1272 pounds And CG position is 80.89 inches")
    }

    func testAShortFirstPartIsKept() {
        var joiner = TranscriptJoiner()
        joiner.add("Changed the oil.")
        joiner.add("Safety")
        joiner.add("Safety wired the filter.")
        XCTAssertEqual(joiner.text, "Changed the oil. Safety wired the filter.")
    }
}
