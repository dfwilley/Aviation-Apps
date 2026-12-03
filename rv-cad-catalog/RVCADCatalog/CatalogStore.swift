import Foundation

/// Holds the catalog and the owner's own finds and marks, and saves them on the phone.
final class CatalogStore: ObservableObject {
    @Published private(set) var catalog: CatalogFile
    @Published private(set) var user: UserData
    @Published private(set) var refreshNote = ""
    @Published private(set) var refreshing = false

    private let userFile: URL
    private let cacheFile: URL

    /// `folder` is where the files are kept; the tests pass a scratch folder.
    init(folder: URL? = nil, bundled: CatalogFile? = nil) {
        let fm = FileManager.default
        let docs = folder ?? fm.urls(for: .documentDirectory, in: .userDomainMask)[0]
        let support = folder ?? fm.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
        try? fm.createDirectory(at: support, withIntermediateDirectories: true)
        userFile = docs.appendingPathComponent("rv-cad-catalog-mine.json")
        cacheFile = support.appendingPathComponent("catalog-cache.json")

        let shipped = bundled ?? CatalogStore.bundledCatalog()
        let cached = (try? Data(contentsOf: cacheFile)).flatMap(Catalog.decode)
        catalog = Catalog.newer(shipped, cached)
        if let data = try? Data(contentsOf: userFile), let saved = try? JSONDecoder().decode(UserData.self, from: data) {
            user = saved
        } else {
            user = UserData()
        }
    }

    /// The catalog that ships inside the app.
    static func bundledCatalog() -> CatalogFile {
        if let url = Bundle.main.url(forResource: "catalog", withExtension: "json"),
           let data = try? Data(contentsOf: url), let file = Catalog.decode(data) {
            return file
        }
        return CatalogFile(version: 0, updated: "", items: [])
    }

    /// The owner's own finds followed by the catalog's entries.
    var allItems: [CatalogItem] { user.myItems + catalog.items }

    var userFileURL: URL { userFile }

    func mark(for id: String) -> Mark { user.marks[id] ?? Mark() }

    func setMark(_ mark: Mark, for id: String) {
        if mark.isEmpty { user.marks[id] = nil } else { user.marks[id] = mark }
        save()
    }

    func toggleFavorite(_ id: String) {
        var m = mark(for: id)
        m.favorite.toggle()
        setMark(m, for: id)
    }

    /// Adds one of the owner's own finds, or replaces it when the id is already there.
    func saveMine(_ item: CatalogItem) {
        var item = item
        item.mine = true
        if let i = user.myItems.firstIndex(where: { $0.id == item.id }) {
            user.myItems[i] = item
        } else {
            user.myItems.insert(item, at: 0)
        }
        save()
    }

    func deleteMine(_ id: String) {
        user.myItems.removeAll { $0.id == id }
        user.marks[id] = nil
        save()
    }

    private func save() {
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        if let data = try? encoder.encode(user) { try? data.write(to: userFile, options: .atomic) }
    }

    /// Takes a catalog file that was downloaded. Returns true when it was newer and is now in use.
    @discardableResult
    func take(downloaded data: Data) -> Bool {
        guard let file = Catalog.decode(data) else {
            refreshNote = "The downloaded catalog could not be read. Still using the one on the phone."
            return false
        }
        guard Catalog.newer(catalog, file) == file, file != catalog else {
            refreshNote = "The catalog is up to date (\(catalog.items.count) entries)."
            return false
        }
        let added = file.items.count - catalog.items.count
        catalog = file
        try? data.write(to: cacheFile, options: .atomic)
        refreshNote = added > 0 ? "Catalog updated: \(added) new \(added == 1 ? "entry" : "entries")." : "Catalog updated."
        return true
    }

    /// Looks for a newer catalog on the website. Quietly does nothing with no internet.
    @MainActor
    func refresh(quiet: Bool = false) async {
        guard !refreshing else { return }
        refreshing = true
        defer { refreshing = false }
        var request = URLRequest(url: Catalog.publishedURL)
        request.cachePolicy = .reloadIgnoringLocalCacheData
        request.timeoutInterval = 15
        do {
            let (data, response) = try await URLSession.shared.data(for: request)
            guard (response as? HTTPURLResponse)?.statusCode == 200 else {
                if !quiet { refreshNote = "The catalog page could not be reached. Still using the one on the phone." }
                return
            }
            let before = refreshNote
            let changed = take(downloaded: data)
            if quiet && !changed { refreshNote = before }
        } catch {
            if !quiet { refreshNote = "No internet, so the catalog was not checked. The one on the phone still works." }
        }
    }
}
