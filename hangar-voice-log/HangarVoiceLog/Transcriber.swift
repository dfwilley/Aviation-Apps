import AVFoundation
import Foundation
import Speech

/// Converts a recorded voice note to text using Apple's speech recognition,
/// kept on the phone whenever the phone supports it.
enum Transcriber {

    enum TranscriberError: LocalizedError {
        case notAllowed
        case unavailable
        case noSpeech

        var errorDescription: String? {
            switch self {
            case .notAllowed:
                return "Speech recognition is off. Turn it on in Settings › Hangar Log."
            case .unavailable:
                return "Speech recognition isn't available right now. You can type the description instead."
            case .noSpeech:
                return "No words were recognized in the recording."
            }
        }
    }

    /// Words the recognizer should expect around an airplane.
    static let aviationTerms = [
        "tach", "Hobbs", "condition inspection", "annual", "oil change", "oil filter",
        "spark plugs", "magneto", "safety wire", "torque", "torque seal", "cowling",
        "service bulletin", "airworthiness directive", "squawk", "Van's",
        "Lycoming", "propeller", "spinner", "brake pads", "tire pressure", "ELT"
    ]

    static func requestAuthorization() async -> Bool {
        await withCheckedContinuation { continuation in
            SFSpeechRecognizer.requestAuthorization { status in
                continuation.resume(returning: status == .authorized)
            }
        }
    }

    /// Longest piece of a recording handed to the recognizer at once. Apple's recognizer can stop
    /// after about a minute, so a long recording is cut into pieces at quiet moments.
    static let longestPieceSeconds = 40
    static let shortestPieceSeconds = 20
    private static let levelsPerSecond = 10

    static func transcribe(url: URL, extraTerms: [String] = []) async throws -> String {
        guard await requestAuthorization() else { throw TranscriberError.notAllowed }
        guard let recognizer = SFSpeechRecognizer(locale: Locale(identifier: "en-US")),
              recognizer.isAvailable else {
            throw TranscriberError.unavailable
        }
        let terms = aviationTerms + extraTerms.filter { !$0.isEmpty }

        // If the recording can't be cut up, fall back to recognizing it whole.
        let pieces = (try? splitIntoPieces(url)) ?? [url]
        defer { for piece in pieces where piece != url { try? FileManager.default.removeItem(at: piece) } }

        var parts: [String] = []
        var firstError: Error?
        for piece in pieces {
            do {
                let text = try await recognize(piece, with: recognizer, terms: terms)
                if !text.isEmpty { parts.append(text) }
            } catch {
                // A quiet piece reports "no speech"; keep going with the others.
                if firstError == nil { firstError = error }
            }
        }
        if parts.isEmpty {
            if let firstError, pieces.count == 1 { throw firstError }
            throw TranscriberError.noSpeech
        }
        return parts.joined(separator: " ")
    }

    /// Recognizes one piece. Partial results are collected as they arrive, because the recognizer
    /// sometimes starts its text over after a pause and would otherwise lose what came before.
    private static func recognize(_ url: URL, with recognizer: SFSpeechRecognizer, terms: [String]) async throws -> String {
        let request = SFSpeechURLRecognitionRequest(url: url)
        request.shouldReportPartialResults = true
        request.addsPunctuation = true
        request.contextualStrings = terms
        if recognizer.supportsOnDeviceRecognition {
            request.requiresOnDeviceRecognition = true
        }

        return try await withCheckedThrowingContinuation { continuation in
            var finished = false
            var joiner = TranscriptJoiner()
            let lock = NSLock()

            recognizer.recognitionTask(with: request) { result, error in
                // Keep the recognizer alive until it reports back.
                withExtendedLifetime(recognizer) {}
                lock.lock()
                defer { lock.unlock() }
                guard !finished else { return }
                if let result {
                    joiner.add(result.bestTranscription.formattedString,
                               startsAt: result.bestTranscription.segments.first?.timestamp)
                }
                if result?.isFinal == true {
                    finished = true
                    continuation.resume(returning: joiner.text)
                } else if let error {
                    finished = true
                    // Keep whatever was heard before the recognizer gave up.
                    if joiner.text.isEmpty {
                        continuation.resume(throwing: error)
                    } else {
                        continuation.resume(returning: joiner.text)
                    }
                }
            }
        }
    }

    /// Cuts a long recording into shorter files at its quietest moments. A short one is returned as is.
    private static func splitIntoPieces(_ url: URL) throws -> [URL] {
        let file = try AVAudioFile(forReading: url)
        let format = file.processingFormat
        let window = AVAudioFrameCount(format.sampleRate / Double(levelsPerSecond))
        guard window > 0, file.length > Int64(window) * Int64(longestPieceSeconds * levelsPerSecond),
              let buffer = AVAudioPCMBuffer(pcmFormat: format, frameCapacity: window) else {
            return [url]
        }

        // How loud each tenth of a second is.
        var levels: [Float] = []
        while file.framePosition < file.length {
            try file.read(into: buffer, frameCount: window)
            guard buffer.frameLength > 0, let samples = buffer.floatChannelData?[0] else { break }
            var sum: Float = 0
            for i in 0..<Int(buffer.frameLength) { sum += samples[i] * samples[i] }
            levels.append((sum / Float(buffer.frameLength)).squareRoot())
        }

        let cuts = cutPoints(levels: levels, perSecond: levelsPerSecond,
                             shortest: shortestPieceSeconds, longest: longestPieceSeconds)
        guard !cuts.isEmpty else { return [url] }

        var pieces: [URL] = []
        do {
            let edges = [0] + cuts + [levels.count]
            for index in 0..<(edges.count - 1) {
                let start = Int64(edges[index]) * Int64(window)
                let end = min(Int64(edges[index + 1]) * Int64(window), file.length)
                guard end > start, let chunk = AVAudioPCMBuffer(pcmFormat: format, frameCapacity: AVAudioFrameCount(end - start)) else { continue }
                file.framePosition = start
                try file.read(into: chunk, frameCount: AVAudioFrameCount(end - start))
                let pieceURL = FileManager.default.temporaryDirectory
                    .appendingPathComponent("hangar-piece-\(UUID().uuidString).caf")
                pieces.append(pieceURL)
                let out = try AVAudioFile(forWriting: pieceURL, settings: format.settings)
                try out.write(from: chunk)
            }
        } catch {
            for piece in pieces { try? FileManager.default.removeItem(at: piece) }
            throw error
        }
        return pieces.isEmpty ? [url] : pieces
    }

    /// Where to cut a recording, as positions in `levels`. Each piece is at most `longest` seconds
    /// and each cut is placed at the quietest moment in the last part of its piece, so words aren't split.
    static func cutPoints(levels: [Float], perSecond: Int, shortest: Int, longest: Int) -> [Int] {
        var cuts: [Int] = []
        var start = 0
        while levels.count - start > longest * perSecond {
            let from = start + shortest * perSecond
            let to = start + longest * perSecond
            var best = to
            var quietest = Float.greatestFiniteMagnitude
            for index in from...to where levels[index] < quietest {
                quietest = levels[index]
                best = index
            }
            cuts.append(best)
            start = best
        }
        return cuts
    }
}

/// Builds one transcript from the recognizer's running results. Normally each result is a longer
/// version of the one before. When the recognizer starts over after a pause, the text so far is kept
/// and the new text is added after it.
struct TranscriptJoiner {
    private(set) var kept: [String] = []
    private(set) var current = ""
    private var currentStart: TimeInterval?

    mutating func add(_ text: String, startsAt: TimeInterval? = nil) {
        let new = text.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !new.isEmpty else { return }
        if startedOver(new, startsAt: startsAt) {
            kept.append(current)
        }
        current = new
        currentStart = startsAt
    }

    var text: String {
        // A piece that the next piece repeats or continues is the same words heard twice; say them once.
        let pieces = (kept + [current]).filter { !$0.isEmpty }
        var out: [String] = []
        for (index, piece) in pieces.enumerated() {
            if index + 1 < pieces.count {
                let mine = Self.words(piece), next = Self.words(pieces[index + 1])
                if mine.count <= next.count, Array(next.prefix(mine.count)) == mine { continue }
            }
            out.append(piece)
        }
        return out.joined(separator: " ")
    }

    private func startedOver(_ new: String, startsAt: TimeInterval?) -> Bool {
        guard !current.isEmpty else { return false }
        let oldWords = Self.words(current)
        let newWords = Self.words(new)
        // The same opening words mean the recognizer is revising what it had, not starting over.
        // (Its running results can carry a start time of zero and the settled one the real time,
        // so the times alone can't be trusted.)
        let old = oldWords.joined(separator: " "), fresh = newWords.joined(separator: " ")
        let shared = min(8, old.count, fresh.count)
        if shared > 0, old.prefix(shared) == fresh.prefix(shared) { return false }
        // The new text begins later in the recording than the text we had.
        if let was = currentStart, let now = startsAt, now > was + 1 { return true }
        // Or it opens differently from a text long enough to have settled.
        return oldWords.count >= 4
    }

    /// The words of a text in lower case with punctuation removed, for comparing.
    private static func words(_ text: String) -> [String] {
        text.lowercased().split(separator: " ").map { word in
            String(word.unicodeScalars.filter { CharacterSet.alphanumerics.contains($0) })
        }.filter { !$0.isEmpty }
    }
}
