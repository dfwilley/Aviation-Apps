import Foundation

// Works out engine RPM from sound.
//
// A running engine and prop make a steady hum built from one base note and
// its overtones (harmonics). The base note is the number of exhaust pulses or
// blade passes each second. With a 4-cylinder engine and a 2-blade prop both
// happen twice per turn of the crankshaft, so RPM = base note (Hz) x 60 / 2.
//
// Method:
//   1. Take the last 1.4 seconds of sound and find how strong each pitch is
//      (a Fourier transform).
//   2. Divide by the background level around each pitch, so only tones that
//      stand clear of the noise are left.
//   3. For every possible RPM, add up how much of what is left sits on that
//      RPM's base note and overtones.
//   4. Pick the highest RPM that still explains about two thirds of the tones.
//      "Highest" matters: half the true RPM always fits too, because every
//      overtone of the true note is also an overtone of the note an octave
//      below.
//
// This file uses nothing from the phone, so the tests can run it on made-up
// sounds.

struct RPMReading: Equatable {
    /// Engine speed, revolutions per minute.
    let rpm: Double
    /// 0 to 1: how many of the note's overtones stand clear of the noise
    /// (six or more gives 1; fewer than three gives no reading at all).
    let confidence: Double
}

/// Fourier transform (radix-2), written out so it needs no Apple library.
final class FFT {
    let size: Int
    private let cosTable: [Double]
    private let sinTable: [Double]
    private let reversed: [Int]

    init(size: Int) {
        precondition(size > 1 && size & (size - 1) == 0, "size must be a power of two")
        self.size = size
        var bits = 0
        while (1 << bits) < size { bits += 1 }
        var rev = [Int](repeating: 0, count: size)
        for i in 0..<size {
            var r = 0
            var v = i
            for _ in 0..<bits {
                r = (r << 1) | (v & 1)
                v >>= 1
            }
            rev[i] = r
        }
        reversed = rev
        var c = [Double](repeating: 0, count: size / 2)
        var s = [Double](repeating: 0, count: size / 2)
        for k in 0..<(size / 2) {
            let angle = 2.0 * Double.pi * Double(k) / Double(size)
            c[k] = cos(angle)
            s[k] = sin(angle)
        }
        cosTable = c
        sinTable = s
    }

    /// Strength of the first `count` pitches in `input` (padded with zeros to `size`).
    func magnitudes(of input: [Double], count: Int) -> [Double] {
        let n = size
        var re = [Double](repeating: 0, count: n)
        var im = [Double](repeating: 0, count: n)
        for i in 0..<min(input.count, n) { re[reversed[i]] = input[i] }
        re.withUnsafeMutableBufferPointer { rp in
            im.withUnsafeMutableBufferPointer { ip in
                cosTable.withUnsafeBufferPointer { ct in
                    sinTable.withUnsafeBufferPointer { st in
                        var len = 2
                        while len <= n {
                            let half = len / 2
                            let step = n / len
                            var i = 0
                            while i < n {
                                var k = 0
                                for j in 0..<half {
                                    let wr = ct[k]
                                    let wi = -st[k]
                                    let a = i + j
                                    let b = a + half
                                    let tr = rp[b] * wr - ip[b] * wi
                                    let ti = rp[b] * wi + ip[b] * wr
                                    rp[b] = rp[a] - tr
                                    ip[b] = ip[a] - ti
                                    rp[a] += tr
                                    ip[a] += ti
                                    k += step
                                }
                                i += len
                            }
                            len <<= 1
                        }
                    }
                }
            }
        }
        var out = [Double](repeating: 0, count: min(count, n / 2))
        for i in 0..<out.count { out[i] = (re[i] * re[i] + im[i] * im[i]).squareRoot() }
        return out
    }
}

struct RPMEstimator {
    /// Samples of sound used for one reading (about 1.4 seconds at 3,000 a second).
    static let windowLength = 4096
    static let fftLength = 16384
    /// Tones above this pitch (Hz) are ignored.
    static let maxFrequency = 1000.0
    /// How many overtones of the base note are counted.
    static let harmonics = 16

    private static let fft = FFT(size: fftLength)
    private static let window: [Double] = (0..<windowLength).map {
        0.5 - 0.5 * cos(2.0 * Double.pi * Double($0) / Double(windowLength - 1))
    }

    /// Sound pulses per turn of the crankshaft (2 for four cylinders and two blades).
    var pulsesPerRev = 2
    var minRPM = 400.0
    var maxRPM = 3000.0
    /// The chosen RPM must explain at least this share of what the best-fitting one explains.
    var explainedShare = 0.66

    /// Pulses per turn for an engine and prop. When the exhaust pulses and the
    /// blade passes don't line up (say three blades on four cylinders) the only
    /// note they share is once per turn.
    static func pulsesPerRev(blades: Int, cylinders: Int) -> Int {
        var a = max(1, blades)
        var b = max(1, cylinders / 2)
        while b != 0 { (a, b) = (b, a % b) }
        return a
    }

    /// One RPM reading from the newest `windowLength` samples, or nil when no
    /// steady engine note is found. `hint` (the tach reading, if the pilot typed
    /// it) keeps the search within 20% of that number.
    func estimate(_ samples: [Float], sampleRate: Double, near hint: Double? = nil) -> RPMReading? {
        let n = RPMEstimator.windowLength
        guard samples.count >= n, sampleRate > 0, pulsesPerRev > 0 else { return nil }
        let start = samples.count - n

        var mean = 0.0
        for i in 0..<n { mean += Double(samples[start + i]) }
        mean /= Double(n)
        var power = 0.0
        var x = [Double](repeating: 0, count: n)
        for i in 0..<n {
            let v = Double(samples[start + i]) - mean
            power += v * v
            x[i] = v * RPMEstimator.window[i]
        }
        // Near silence: nothing to measure.
        guard (power / Double(n)).squareRoot() > 1e-4 else { return nil }

        let df = sampleRate / Double(RPMEstimator.fftLength)
        let nb = min(Int(RPMEstimator.maxFrequency * 1.05 / df), RPMEstimator.fftLength / 2)
        let mag = RPMEstimator.fft.magnitudes(of: x, count: nb)
        guard mag.count == nb, nb > 64 else { return nil }

        // Background level: the middle value (median) of the pitches within
        // 25 Hz either side, worked out at every 8th pitch and joined up.
        let halfWidth = max(4, Int(25.0 / df))
        let stride = 8
        var floorIndex: [Int] = []
        var floorValue: [Double] = []
        var i = 0
        while i < nb {
            let lo = max(0, i - halfWidth)
            let hi = min(nb, i + halfWidth)
            var slice = Array(mag[lo..<hi])
            slice.sort()
            let m = slice.count
            let median = m % 2 == 1 ? slice[m / 2] : 0.5 * (slice[m / 2 - 1] + slice[m / 2])
            floorIndex.append(i)
            floorValue.append(median)
            i += stride
        }

        // What stands clear of the background: strength above 3x the local level.
        var clear = [Double](repeating: 0, count: nb)
        let firstBin = Int(15.0 / df)
        var seg = 0
        for b in 0..<nb {
            while seg + 1 < floorIndex.count && floorIndex[seg + 1] <= b { seg += 1 }
            var level = floorValue[seg]
            if seg + 1 < floorIndex.count {
                let t = Double(b - floorIndex[seg]) / Double(floorIndex[seg + 1] - floorIndex[seg])
                level = floorValue[seg] + (floorValue[seg + 1] - floorValue[seg]) * t
            }
            if b >= firstBin {
                clear[b] = max(0, mag[b] / (level + 1e-12) - 3.0)
            }
        }

        // Running total, so the amount between any two pitches is one subtraction.
        var total = [Double](repeating: 0, count: nb + 1)
        for b in 0..<nb { total[b + 1] = total[b] + clear[b] }
        func totalBelow(_ frequency: Double) -> Double {
            let p = min(max(frequency / df, 0), Double(nb - 1))
            let k = Int(p)
            return total[k] + (total[k + 1] - total[k]) * (p - Double(k))
        }
        func between(_ a: Double, _ b: Double) -> Double { totalBelow(b) - totalBelow(a) }
        func clearAt(_ frequency: Double) -> Double {
            let p = frequency / df
            guard p >= 0, p < Double(nb - 1) else { return 0 }
            let k = Int(p)
            return clear[k] + (clear[k + 1] - clear[k]) * (p - Double(k))
        }

        var lowRPM = minRPM
        var highRPM = maxRPM
        if let hint = hint, hint > 0 {
            lowRPM = max(minRPM, hint * 0.8)
            highRPM = min(maxRPM, hint * 1.2)
        }
        guard highRPM > lowRPM else { return nil }
        let perRPM = Double(pulsesPerRev) / 60.0
        let fMaxAll = RPMEstimator.maxFrequency
        let step = 0.05
        let fLow = lowRPM * perRPM
        let count = Int((highRPM * perRPM - fLow) / step) + 2

        // For each candidate base note: how much sits on it and its overtones,
        // and what share that is of everything in the same range of pitches.
        var onComb = [Double](repeating: 0, count: count)
        var share = [Double](repeating: 0, count: count)
        var bestOnComb = 0.0
        var bestShare = 0.0
        for j in 0..<count {
            let f = fLow + Double(j) * step
            var sum = 0.0
            for h in 1...RPMEstimator.harmonics {
                let c = Double(h) * f
                if c >= fMaxAll { break }
                let d = max(1.2, 0.004 * c)
                sum += between(c - d, c + d)
            }
            let top = min(fMaxAll, (Double(RPMEstimator.harmonics) + 0.5) * f)
            let all = between(0.5 * f, top)
            onComb[j] = sum
            share[j] = sum / max(all, 1e-9)
            bestOnComb = max(bestOnComb, sum)
            bestShare = max(bestShare, share[j])
        }
        guard bestOnComb > 0 else { return nil }

        // The highest candidate that is a local best and explains enough.
        var pick = -1
        if count >= 3 {
            for j in 1..<(count - 1) {
                if share[j] >= explainedShare * bestShare && onComb[j] >= 0.3 * bestOnComb
                    && share[j] >= share[j - 1] && share[j] >= share[j + 1] {
                    pick = j
                }
            }
        }
        if pick < 0 {
            pick = 0
            for j in 0..<count where share[j] > share[pick] { pick = j }
        }
        let coarse = fLow + Double(pick) * step

        // Fine search within 1% for the exact note.
        let fineStep = 0.005
        let fineLow = coarse * 0.99
        let fineCount = Int(coarse * 0.02 / fineStep) + 1
        var fineScore = [Double](repeating: 0, count: fineCount)
        var bestFine = 0
        for j in 0..<fineCount {
            let f = fineLow + Double(j) * fineStep
            var sum = 0.0
            for h in 1...RPMEstimator.harmonics {
                let c = Double(h) * f
                if c >= fMaxAll { break }
                sum += clearAt(c)
            }
            fineScore[j] = sum
            if sum > fineScore[bestFine] { bestFine = j }
        }
        var offset = 0.0
        if bestFine > 0 && bestFine < fineCount - 1 {
            let a = fineScore[bestFine - 1]
            let b = fineScore[bestFine]
            let c = fineScore[bestFine + 1]
            let bend = a - 2 * b + c
            if bend < 0 { offset = 0.5 * (a - c) / bend }
        }
        let f0 = fineLow + (Double(bestFine) + offset) * fineStep

        // A real engine note has several overtones standing well clear.
        // Random noise has none, so this is what rejects it.
        var strong = 0
        for h in 1...RPMEstimator.harmonics {
            let c = Double(h) * f0
            if c >= fMaxAll { break }
            let d = max(1.2, 0.004 * c)
            var peak = 0.0
            var f = c - d
            while f <= c + d {
                peak = max(peak, clearAt(f))
                f += df
            }
            if peak > 3.0 { strong += 1 }
        }
        guard strong >= 3 else { return nil }

        return RPMReading(rpm: f0 / perRPM, confidence: min(1, Double(strong) / 6.0))
    }
}

/// Cuts the microphone's sample rate (usually 48,000 a second) down to about
/// 3,000 a second, first filtering out the high pitches that would otherwise
/// fold back and look like low ones.
struct Decimator {
    let factor: Int
    let outputRate: Double
    private let taps: [Float]
    private var buffer: [Float] = []

    init(inputRate: Double, targetRate: Double = 3000) {
        let q = max(1, Int((inputRate / targetRate).rounded()))
        factor = q
        outputRate = inputRate / Double(q)
        // Low-pass filter (windowed sinc, Hamming window), cut-off 1,250 Hz.
        let length = 12 * q + 1
        let cutoff = min(1250.0, 0.45 * inputRate) / inputRate
        let mid = Double(length - 1) / 2
        var t = [Double](repeating: 0, count: length)
        var sum = 0.0
        for i in 0..<length {
            let m = Double(i) - mid
            let sinc = m == 0 ? 2 * cutoff : sin(2 * Double.pi * cutoff * m) / (Double.pi * m)
            let w = length > 1 ? 0.54 - 0.46 * cos(2 * Double.pi * Double(i) / Double(length - 1)) : 1
            t[i] = sinc * w
            sum += t[i]
        }
        taps = t.map { Float($0 / sum) }
    }

    /// Feed in the next stretch of sound; get back the slowed-down samples.
    mutating func process(_ input: [Float]) -> [Float] {
        buffer.append(contentsOf: input)
        let n = taps.count
        var out: [Float] = []
        out.reserveCapacity(input.count / factor + 1)
        var pos = 0
        buffer.withUnsafeBufferPointer { b in
            taps.withUnsafeBufferPointer { t in
                while pos + n <= b.count {
                    var acc: Float = 0
                    for k in 0..<n { acc += b[pos + k] * t[k] }
                    out.append(acc)
                    pos += factor
                }
            }
        }
        if pos > 0 { buffer.removeFirst(pos) }
        return out
    }
}
