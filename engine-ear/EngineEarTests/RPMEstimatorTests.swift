import XCTest
@testable import EngineEar

/// Checks the RPM-from-sound math on made-up engine sounds whose RPM is known.
final class RPMEstimatorTests: XCTestCase {

    /// Repeatable random numbers, so every run of the tests hears the same noise.
    struct Noise {
        var state: UInt64
        mutating func uniform() -> Double {
            state = state &* 6364136223846793005 &+ 1442695040888963407
            return Double(state >> 11) / Double(1 << 53)
        }
        mutating func gaussian() -> Double {
            let u = max(uniform(), 1e-12)
            let v = uniform()
            return (-2 * log(u)).squareRoot() * cos(2 * Double.pi * v)
        }
    }

    /// A made-up engine sound as the microphone would hear it: a base note at
    /// the firing rate with 20 overtones, weaker tones in between (cylinders
    /// are never identical), and hiss.
    static func engineSound(rpm: Double, pulsesPerRev: Int = 2, sampleRate: Double = 48000,
                            seconds: Double = 1.7, noise: Double = 0.3, between: Double = 0.2,
                            baseNote: Double = 0.5, fallOff: Double = 1.0, seed: UInt64 = 1) -> [Float] {
        let n = Int(seconds * sampleRate)
        let f0 = rpm * Double(pulsesPerRev) / 60
        var x = [Double](repeating: 0, count: n)
        for h in 1...20 {
            let a = (h == 1 ? baseNote : 1.0) / pow(Double(h), fallOff)
            let w = 2 * Double.pi * Double(h) * f0 / sampleRate
            let phase = 0.7 * Double(h * h)
            for i in 0..<n { x[i] += a * sin(w * Double(i) + phase) }
        }
        var h = 1
        while h < 40 {
            let a = between * 0.5 / pow(Double(h) / 2, fallOff)
            let w = 2 * Double.pi * Double(h) * f0 / 2 / sampleRate
            let phase = 1.3 * Double(h)
            for i in 0..<n { x[i] += a * sin(w * Double(i) + phase) }
            h += 2
        }
        var power = 0.0
        for v in x { power += v * v }
        let rms = (power / Double(n)).squareRoot()
        var random = Noise(state: seed &* 7919 &+ 12345)
        return x.map { Float(0.2 * ($0 + noise * rms * random.gaussian())) }
    }

    /// The whole path the app uses: slow the sound down, then estimate.
    static func hear(_ sound: [Float], sampleRate: Double = 48000, pulsesPerRev: Int = 2, near hint: Double? = nil) -> RPMReading? {
        var decimator = Decimator(inputRate: sampleRate)
        let slow = decimator.process(sound)
        var estimator = RPMEstimator()
        estimator.pulsesPerRev = pulsesPerRev
        return estimator.estimate(slow, sampleRate: decimator.outputRate, near: hint)
    }

    func testReadsKnownRPMs() {
        for rpm in [700.0, 1000, 1700, 1800, 1850, 2200, 2700] {
            let reading = RPMEstimatorTests.hear(RPMEstimatorTests.engineSound(rpm: rpm))
            XCTAssertNotNil(reading, "no reading at \(rpm) RPM")
            if let reading = reading {
                XCTAssertEqual(reading.rpm, rpm, accuracy: 5, "at \(rpm) RPM")
                XCTAssertGreaterThanOrEqual(reading.confidence, 0.5, "at \(rpm) RPM")
            }
        }
    }

    func testWorksAtTheOtherCommonMicrophoneRate() {
        let reading = RPMEstimatorTests.hear(RPMEstimatorTests.engineSound(rpm: 1800, sampleRate: 44100), sampleRate: 44100)
        XCTAssertNotNil(reading)
        XCTAssertEqual(reading?.rpm ?? 0, 1800, accuracy: 5)
    }

    func testSeesAnIgnitionDropAsANumber() {
        let both = RPMEstimatorTests.hear(RPMEstimatorTests.engineSound(rpm: 1800, seed: 2))
        let single = RPMEstimatorTests.hear(RPMEstimatorTests.engineSound(rpm: 1740, seed: 3))
        XCTAssertNotNil(both)
        XCTAssertNotNil(single)
        if let both = both, let single = single {
            XCTAssertEqual(both.rpm - single.rpm, 60, accuracy: 5)
        }
    }

    func testNoiseAloneGivesNoGoodReading() {
        var random = Noise(state: 99)
        let hiss = (0..<81600).map { _ in Float(0.1 * random.gaussian()) }
        let reading = RPMEstimatorTests.hear(hiss)
        XCTAssertNil(reading)
    }

    func testSilenceGivesNoReading() {
        XCTAssertNil(RPMEstimatorTests.hear([Float](repeating: 0, count: 81600)))
    }

    func testTooLittleSoundGivesNoReading() {
        let estimator = RPMEstimator()
        XCTAssertNil(estimator.estimate([Float](repeating: 0.1, count: 100), sampleRate: 3000))
    }

    /// A sound with strong in-between tones and a weak base note can pass for
    /// half the true RPM. Typing the tach reading settles it.
    func testTachHintSettlesHalfOrDouble() {
        let sound = RPMEstimatorTests.engineSound(rpm: 1800, between: 1.6, baseNote: 0.05, fallOff: 2.0)
        let reading = RPMEstimatorTests.hear(sound, near: 1790)
        XCTAssertNotNil(reading)
        XCTAssertEqual(reading?.rpm ?? 0, 1800, accuracy: 5)
    }

    func testPulsesPerRev() {
        XCTAssertEqual(RPMEstimator.pulsesPerRev(blades: 2, cylinders: 4), 2)
        XCTAssertEqual(RPMEstimator.pulsesPerRev(blades: 3, cylinders: 6), 3)
        XCTAssertEqual(RPMEstimator.pulsesPerRev(blades: 3, cylinders: 4), 1)
        XCTAssertEqual(RPMEstimator.pulsesPerRev(blades: 2, cylinders: 6), 1)
        XCTAssertEqual(RPMEstimator.pulsesPerRev(blades: 4, cylinders: 4), 2)
    }

    func testDecimatorKeepsLowNotesAndRemovesHighOnes() {
        func level(of frequency: Double) -> Double {
            var decimator = Decimator(inputRate: 48000)
            let tone = (0..<48000).map { Float(sin(2 * Double.pi * frequency * Double($0) / 48000)) }
            let out = decimator.process(tone)
            var power = 0.0
            for v in out { power += Double(v) * Double(v) }
            return (power / Double(out.count)).squareRoot() / 0.7071
        }
        XCTAssertEqual(Decimator(inputRate: 48000).outputRate, 3000, accuracy: 0.001)
        XCTAssertEqual(level(of: 120), 1.0, accuracy: 0.05)
        XCTAssertLessThan(level(of: 2600), 0.02)
    }

    func testDecimatorGivesTheSameAnswerInPieces() {
        let sound = RPMEstimatorTests.engineSound(rpm: 1800, seconds: 0.5)
        var whole = Decimator(inputRate: 48000)
        let a = whole.process(sound)
        var pieces = Decimator(inputRate: 48000)
        var b: [Float] = []
        var i = 0
        while i < sound.count {
            let end = min(sound.count, i + 4096)
            b.append(contentsOf: pieces.process(Array(sound[i..<end])))
            i = end
        }
        XCTAssertEqual(a.count, b.count)
        for k in 0..<min(a.count, b.count) { XCTAssertEqual(a[k], b[k], accuracy: 1e-6) }
    }
}
