import AVFoundation
import Foundation
import UIKit

/// Listens through the phone's own microphone and publishes an RPM reading
/// four times a second. Nothing is recorded or kept, except the short test
/// clip the owner can ask for in Settings.
final class AudioListener: ObservableObject {
    struct Sample: Identifiable {
        let id = UUID()
        let time: Date
        let rpm: Double
    }

    enum State: Equatable {
        case stopped
        case listening
        case noPermission
        case failed(String)
    }

    @Published private(set) var state: State = .stopped
    /// Newest reading, or nil when no engine is heard.
    @Published private(set) var reading: RPMReading?
    /// Good readings from the last minute, oldest first.
    @Published private(set) var recent: [Sample] = []
    /// Loudness of the microphone signal, 0 (silent) to 1 (as loud as it can take).
    @Published private(set) var level: Double = 0
    /// True when the sound is too loud for the microphone, which spoils the reading.
    @Published private(set) var overloaded = false
    @Published private(set) var isRecordingClip = false
    @Published private(set) var clipURL: URL?

    /// Readings at or above this confidence are shown and can be captured.
    static let goodConfidence = 0.5
    static let clipSeconds = 20.0

    private let engine = AVAudioEngine()
    private let work = DispatchQueue(label: "engine-ear.analysis")
    private var tapInstalled = false

    // Used only on the `work` queue.
    private var decimator: Decimator?
    private var samples: [Float] = []
    private var sinceEstimate = 0
    private var estimator = RPMEstimator()
    private var hint: Double?
    private var overloadHold = 0

    // Test clip, shared between the audio thread and the main thread.
    private let clipLock = NSLock()
    private var clipFile: AVAudioFile?
    private var clipFramesLeft: AVAudioFrameCount = 0

    /// True while the unit tests are running; the microphone is left alone then.
    static var isUnderTest: Bool {
        ProcessInfo.processInfo.environment["XCTestConfigurationFilePath"] != nil
    }

    func configure(pulsesPerRev: Int) {
        work.async { self.estimator.pulsesPerRev = max(1, pulsesPerRev) }
    }

    /// The tach reading, if typed in. Keeps the search within 20% of it.
    func setHint(_ rpm: Double?) {
        work.async { self.hint = rpm }
    }

    func start() {
        guard state != .listening, !AudioListener.isUnderTest else { return }
        AVAudioSession.sharedInstance().requestRecordPermission { granted in
            DispatchQueue.main.async {
                if granted { self.begin() } else { self.state = .noPermission }
            }
        }
    }

    func stop() {
        guard state == .listening else { return }
        finishClip()
        if tapInstalled {
            engine.inputNode.removeTap(onBus: 0)
            tapInstalled = false
        }
        engine.stop()
        try? AVAudioSession.sharedInstance().setActive(false, options: .notifyOthersOnDeactivation)
        UIApplication.shared.isIdleTimerDisabled = false
        state = .stopped
        reading = nil
        level = 0
        overloaded = false
    }

    private func begin() {
        let session = AVAudioSession.sharedInstance()
        do {
            // "Measurement" mode turns off the phone's voice clean-up, which
            // would otherwise treat the engine as noise and remove it.
            try session.setCategory(.record, mode: .measurement, options: [])
            try session.setActive(true)
            // Always the phone's own microphone, never a headset's.
            if let builtIn = session.availableInputs?.first(where: { $0.portType == .builtInMic }) {
                try? session.setPreferredInput(builtIn)
            }
            let input = engine.inputNode
            let format = input.outputFormat(forBus: 0)
            guard format.sampleRate > 0, format.channelCount > 0 else {
                state = .failed("The microphone isn't available.")
                return
            }
            let rate = format.sampleRate
            work.sync {
                self.decimator = Decimator(inputRate: rate)
                self.samples.removeAll()
                self.sinceEstimate = 0
            }
            if tapInstalled { input.removeTap(onBus: 0) }
            input.installTap(onBus: 0, bufferSize: 4096, format: format) { [weak self] buffer, _ in
                self?.handle(buffer)
            }
            tapInstalled = true
            engine.prepare()
            try engine.start()
            // Keep the screen on while listening.
            UIApplication.shared.isIdleTimerDisabled = true
            state = .listening
        } catch {
            state = .failed("Couldn't start the microphone: \(error.localizedDescription)")
        }
    }

    /// Called on the audio thread with each new stretch of sound.
    private func handle(_ buffer: AVAudioPCMBuffer) {
        guard let channel = buffer.floatChannelData?[0] else { return }
        let count = Int(buffer.frameLength)
        guard count > 0 else { return }
        let chunk = Array(UnsafeBufferPointer(start: channel, count: count))

        clipLock.lock()
        if let file = clipFile {
            try? file.write(from: buffer)
            if buffer.frameLength >= clipFramesLeft {
                clipFile = nil
                clipFramesLeft = 0
                let url = file.url
                DispatchQueue.main.async {
                    self.isRecordingClip = false
                    self.clipURL = url
                }
            } else {
                clipFramesLeft -= buffer.frameLength
            }
        }
        clipLock.unlock()

        work.async { self.analyze(chunk) }
    }

    private func analyze(_ chunk: [Float]) {
        guard var decimator = decimator else { return }
        var peak: Float = 0
        var sumSquares: Float = 0
        for v in chunk {
            peak = max(peak, abs(v))
            sumSquares += v * v
        }
        let rms = (sumSquares / Float(chunk.count)).squareRoot()
        if peak >= 0.99 { overloadHold = 8 } else if overloadHold > 0 { overloadHold -= 1 }
        let isOverloaded = overloadHold > 0
        // Show loudness on a scale where 0 is 60 dB below the loudest the microphone takes.
        let db = 20 * log10(max(Double(rms), 1e-6))
        let shownLevel = min(1, max(0, (db + 60) / 60))

        let slow = decimator.process(chunk)
        self.decimator = decimator
        samples.append(contentsOf: slow)
        let keep = RPMEstimator.windowLength
        if samples.count > keep * 2 { samples.removeFirst(samples.count - keep) }
        sinceEstimate += slow.count

        var newReading: RPMReading??
        if sinceEstimate >= Int(decimator.outputRate / 4) {
            sinceEstimate = 0
            newReading = .some(estimator.estimate(samples, sampleRate: decimator.outputRate, near: hint))
        }

        DispatchQueue.main.async {
            guard self.state == .listening else { return }
            self.level = shownLevel
            self.overloaded = isOverloaded
            if let result = newReading {
                let good = result.flatMap { $0.confidence >= AudioListener.goodConfidence ? $0 : nil }
                self.reading = good
                let now = Date()
                if let good = good { self.recent.append(Sample(time: now, rpm: good.rpm)) }
                let cutoff = now.addingTimeInterval(-60)
                if let first = self.recent.first, first.time < cutoff {
                    self.recent.removeAll { $0.time < cutoff }
                }
            }
        }
    }

    /// Good readings taken at or after `time`.
    func readings(since time: Date) -> [Double] {
        recent.filter { $0.time >= time }.map { $0.rpm }
    }

    // MARK: Test clip

    /// Saves the next 20 seconds of sound to a file, so the owner can send it
    /// to Claude if the RPM reads wrong.
    func recordClip() {
        guard state == .listening, !isRecordingClip else { return }
        let format = engine.inputNode.outputFormat(forBus: 0)
        guard format.sampleRate > 0 else { return }
        let stamp = DateFormatter()
        stamp.dateFormat = "yyyy-MM-dd HHmmss"
        let url = FileManager.default.temporaryDirectory
            .appendingPathComponent("Engine Ear clip \(stamp.string(from: Date())).wav")
        let settings: [String: Any] = [
            AVFormatIDKey: kAudioFormatLinearPCM,
            AVSampleRateKey: format.sampleRate,
            AVNumberOfChannelsKey: format.channelCount,
            AVLinearPCMBitDepthKey: 16,
            AVLinearPCMIsFloatKey: false,
            AVLinearPCMIsBigEndianKey: false
        ]
        do {
            let file = try AVAudioFile(forWriting: url, settings: settings,
                                       commonFormat: format.commonFormat, interleaved: format.isInterleaved)
            clipLock.lock()
            clipFile = file
            clipFramesLeft = AVAudioFrameCount(format.sampleRate * AudioListener.clipSeconds)
            clipLock.unlock()
            clipURL = nil
            isRecordingClip = true
        } catch {
            isRecordingClip = false
        }
    }

    private func finishClip() {
        clipLock.lock()
        let file = clipFile
        clipFile = nil
        clipFramesLeft = 0
        clipLock.unlock()
        if let file = file {
            isRecordingClip = false
            clipURL = file.url
        }
    }
}
