import Foundation

/// What sort of thing a catalog entry is.
enum ItemKind: String, Codable, CaseIterable, Identifiable {
    case jig, tool, organizer, mount, part, cad, collection, other
    var id: String { rawValue }

    /// A kind this version of the app doesn't know (from a newer catalog file) is shown as "Other".
    init(from decoder: Decoder) throws {
        let raw = try decoder.singleValueContainer().decode(String.self)
        self = ItemKind(rawValue: raw) ?? .other
    }

    var label: String {
        switch self {
        case .jig: return "Jigs and fixtures"
        case .tool: return "Tools and ground gear"
        case .organizer: return "Shop organizers"
        case .mount: return "Mounts and brackets"
        case .part: return "Parts for the airplane"
        case .cad: return "CAD models"
        case .collection: return "Collections and lists"
        case .other: return "Other"
        }
    }
    var short: String {
        switch self {
        case .jig: return "Jig"
        case .tool: return "Tool"
        case .organizer: return "Organizer"
        case .mount: return "Mount"
        case .part: return "Part"
        case .cad: return "CAD model"
        case .collection: return "Collection"
        case .other: return "Other"
        }
    }
    var symbol: String {
        switch self {
        case .jig: return "ruler"
        case .tool: return "wrench.and.screwdriver"
        case .organizer: return "tray.2"
        case .mount: return "square.stack.3d.up"
        case .part: return "airplane"
        case .cad: return "cube"
        case .collection: return "books.vertical"
        case .other: return "sparkles"
        }
    }
}

/// One entry: a model, a jig, a thread or a list, and the link to it.
struct CatalogItem: Codable, Identifiable, Hashable {
    var id: String
    var name: String
    var kind: ItemKind
    /// Which aircraft it is for, such as "RV-14" or "All RVs".
    var fits: [String]
    var summary: String
    /// The site the link goes to, in words.
    var source: String
    var url: String
    var by: String?
    /// True when the link opens a search for the item instead of the item's own page.
    var linkIsSearch: Bool?
    /// True for an entry the owner added on the phone.
    var mine: Bool?

    var isMine: Bool { mine ?? false }
    var opensSearch: Bool { linkIsSearch ?? false }
    var link: URL? { Catalog.webURL(url) }
}

/// The catalog file that ships in the app and is also published on the website.
struct CatalogFile: Codable, Equatable {
    var version: Int
    var updated: String
    var items: [CatalogItem]
}

/// Where the owner is with an entry.
enum PrintStatus: String, Codable, CaseIterable, Identifiable {
    case none, want, printed, works, noGood
    var id: String { rawValue }
    var label: String {
        switch self {
        case .none: return "No status"
        case .want: return "Want to make"
        case .printed: return "Made it"
        case .works: return "Made it, works"
        case .noGood: return "Didn't work out"
        }
    }
    var symbol: String {
        switch self {
        case .none: return "circle"
        case .want: return "bookmark"
        case .printed: return "printer"
        case .works: return "checkmark.seal"
        case .noGood: return "xmark.circle"
        }
    }
}

/// The owner's own marks on one entry.
struct Mark: Codable, Equatable {
    var favorite = false
    var status = PrintStatus.none
    var notes = ""
    var isEmpty: Bool { !favorite && status == .none && notes.isEmpty }
}

/// Everything the owner has added, saved on the phone.
struct UserData: Codable, Equatable {
    var myItems: [CatalogItem] = []
    var marks: [String: Mark] = [:]
}

/// What the catalog list is narrowed to.
struct CatalogFilter: Equatable {
    var text = ""
    var kind: ItemKind? = nil
    var model: String? = nil
    var favoritesOnly = false
    var mineOnly = false
    var status: PrintStatus? = nil

    var isActive: Bool { kind != nil || model != nil || favoritesOnly || mineOnly || status != nil }
}

/// A site that can be searched for models.
struct SearchSite: Identifiable, Hashable {
    let id: String
    let name: String
    let about: String
    /// The address with QUERY where the search words go.
    let pattern: String
    /// Extra words always added to the search.
    var extra: String = ""
    /// True when the search words go in the path of the address, not after a question mark.
    var inPath = false
}

enum Catalog {
    static let allRVs = "All RVs"

    /// The published copy of the catalog, so new entries arrive without reinstalling the app.
    static let publishedURL = URL(string: "https://dfwilley.github.io/Aviation-Apps/rv-cad-catalog/RVCADCatalog/catalog.json")!

    static let sites: [SearchSite] = [
        SearchSite(id: "printables", name: "Printables", about: "Free printable models; most RV builders post here",
                   pattern: "https://www.printables.com/search/models?q=QUERY"),
        SearchSite(id: "makerworld", name: "MakerWorld", about: "Bambu Lab's model site",
                   pattern: "https://makerworld.com/en/search/models?keyword=QUERY"),
        SearchSite(id: "thingiverse", name: "Thingiverse", about: "The oldest model site; try the tag Vans_Aircraft",
                   pattern: "https://www.thingiverse.com/search?q=QUERY&type=things"),
        SearchSite(id: "thangs", name: "Thangs", about: "Searches many model sites at once",
                   pattern: "https://thangs.com/search/QUERY?scope=all", inPath: true),
        SearchSite(id: "grabcad", name: "GrabCAD", about: "Engineering CAD models (STEP, SolidWorks)",
                   pattern: "https://grabcad.com/library?query=QUERY"),
        SearchSite(id: "cults", name: "Cults3D", about: "Free and paid printable models",
                   pattern: "https://cults3d.com/en/search?q=QUERY"),
        SearchSite(id: "vaf", name: "Van's Air Force forum", about: "Builder threads, searched through Google",
                   pattern: "https://www.google.com/search?q=QUERY", extra: "site:vansairforce.net 3D print"),
        SearchSite(id: "web", name: "The whole web", about: "A Google search with STL added",
                   pattern: "https://www.google.com/search?q=QUERY", extra: "STL OR STEP 3D print"),
    ]

    static let quickTerms = [
        "Vans_Aircraft", "RV-14", "Vans RV", "cleco holder", "dimple die holder", "rivet tray",
        "bucking bar", "drill guide", "torque tube", "trailing edge", "wheel chock", "canopy lock",
        "pitot cover", "control lock", "fuel tank cradle", "GoPro mount", "tie down", "cowl plug",
    ]

    /// The address that searches a site for some words, or nil when there are no words.
    static func searchURL(site: SearchSite, term: String) -> URL? {
        let words = term.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !words.isEmpty else { return nil }
        let full = site.extra.isEmpty ? words : site.extra + " " + words
        var allowed = CharacterSet.alphanumerics
        allowed.insert(charactersIn: "-._~")
        guard let encoded = full.addingPercentEncoding(withAllowedCharacters: allowed) else { return nil }
        return URL(string: site.pattern.replacingOccurrences(of: "QUERY", with: encoded))
    }

    /// A web address from typed or pasted text. Adds https:// when it was left off; refuses anything that isn't a web link.
    static func webURL(_ text: String) -> URL? {
        var t = text.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !t.isEmpty, !t.contains(" ") else { return nil }
        if !t.lowercased().hasPrefix("http://") && !t.lowercased().hasPrefix("https://") {
            guard !t.contains("://"), t.contains(".") else { return nil }
            t = "https://" + t
        }
        guard let url = URL(string: t), let host = url.host, host.contains(".") else { return nil }
        return url
    }

    /// The site's name in words, worked out from a link (used when the owner adds a find).
    static func sourceName(for url: URL) -> String {
        let host = (url.host ?? "").lowercased()
        let known: [(String, String)] = [
            ("printables.com", "Printables"), ("makerworld.com", "MakerWorld"), ("thingiverse.com", "Thingiverse"),
            ("thangs.com", "Thangs"), ("grabcad.com", "GrabCAD"), ("cults3d.com", "Cults3D"),
            ("vansairforce.net", "Van's Air Force forum"), ("vansairforce.com", "Van's Air Force forum"),
            ("vansaircraft.com", "Van's Aircraft"), ("rv10.org", "rv10.org"), ("github.com", "GitHub"),
            ("onshape.com", "Onshape"), ("myminifactory.com", "MyMiniFactory"), ("youtube.com", "YouTube"),
        ]
        for (domain, name) in known where host == domain || host.hasSuffix("." + domain) { return name }
        return host.hasPrefix("www.") ? String(host.dropFirst(4)) : host
    }

    /// Of two copies of the catalog, the one to use: the higher version, and the first one on a tie.
    static func newer(_ a: CatalogFile, _ b: CatalogFile?) -> CatalogFile {
        guard let b = b, b.version > a.version, !b.items.isEmpty else { return a }
        return b
    }

    /// Reads a catalog file. Entries that repeat an earlier id are dropped.
    static func decode(_ data: Data) -> CatalogFile? {
        guard var file = try? JSONDecoder().decode(CatalogFile.self, from: data) else { return nil }
        var seen = Set<String>()
        file.items = file.items.filter { seen.insert($0.id).inserted }
        return file
    }

    static func fits(_ item: CatalogItem, model: String) -> Bool {
        item.fits.contains(model) || item.fits.contains(allRVs)
    }

    /// The aircraft named in the entries, RV-14 first, for the filter menu.
    static func models(in items: [CatalogItem]) -> [String] {
        let names = Set(items.flatMap { $0.fits }).filter { $0.hasPrefix("RV-") }
        func number(_ s: String) -> Int { Int(s.dropFirst(3).prefix { $0.isNumber }) ?? 0 }
        return names.sorted { a, b in
            if (a == "RV-14") != (b == "RV-14") { return a == "RV-14" }
            return number(a) == number(b) ? a < b : number(a) < number(b)
        }
    }

    /// The entries that pass the filter: the owner's own first, then favorites, then by name.
    static func apply(_ filter: CatalogFilter, to items: [CatalogItem], marks: [String: Mark]) -> [CatalogItem] {
        let words = filter.text.lowercased().split(separator: " ").map(String.init)
        let kept = items.filter { item in
            let mark = marks[item.id] ?? Mark()
            if let kind = filter.kind, item.kind != kind { return false }
            if let model = filter.model, !fits(item, model: model) { return false }
            if filter.favoritesOnly && !mark.favorite { return false }
            if filter.mineOnly && !item.isMine { return false }
            if let status = filter.status, mark.status != status { return false }
            if words.isEmpty { return true }
            let hay = [item.name, item.summary, item.source, item.by ?? "", item.kind.short, mark.notes]
                .joined(separator: " ").lowercased() + " " + item.fits.joined(separator: " ").lowercased()
            return words.allSatisfy { hay.contains($0) }
        }
        return kept.sorted { a, b in
            let fa = marks[a.id]?.favorite ?? false, fb = marks[b.id]?.favorite ?? false
            if fa != fb { return fa }
            if a.isMine != b.isMine { return a.isMine }
            return a.name.localizedCaseInsensitiveCompare(b.name) == .orderedAscending
        }
    }
}
