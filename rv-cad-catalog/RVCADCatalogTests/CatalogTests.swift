import XCTest
@testable import RVCADCatalog

final class CatalogTests: XCTestCase {

    private func item(_ id: String, _ name: String, kind: ItemKind = .tool, fits: [String] = ["RV-14"],
                      summary: String = "", mine: Bool? = nil) -> CatalogItem {
        CatalogItem(id: id, name: name, kind: kind, fits: fits, summary: summary, source: "Printables",
                    url: "https://example.com/\(id)", by: nil, linkIsSearch: nil, mine: mine)
    }

    // MARK: The catalog that ships in the app

    func testShippedCatalogReadsAndEveryEntryIsComplete() {
        let file = CatalogStore.bundledCatalog()
        XCTAssertGreaterThanOrEqual(file.version, 1)
        XCTAssertGreaterThanOrEqual(file.items.count, 15)
        XCTAssertEqual(Set(file.items.map { $0.id }).count, file.items.count, "ids must not repeat")
        for i in file.items {
            XCTAssertFalse(i.name.isEmpty, i.id)
            XCTAssertFalse(i.summary.isEmpty, i.id)
            XCTAssertFalse(i.source.isEmpty, i.id)
            XCTAssertFalse(i.fits.isEmpty, i.id)
            XCTAssertFalse(i.isMine, i.id)
            XCTAssertEqual(i.link?.scheme, "https", "\(i.id) needs an https link")
        }
        XCTAssertTrue(file.items.contains { $0.fits.contains("RV-14") })
    }

    func testEverySearchSiteBuildsAnAddress() {
        XCTAssertEqual(Set(Catalog.sites.map { $0.id }).count, Catalog.sites.count)
        for site in Catalog.sites {
            let url = Catalog.searchURL(site: site, term: "cleco holder")
            XCTAssertEqual(url?.scheme, "https", site.id)
            XCTAssertTrue(url?.absoluteString.contains("cleco%20holder") ?? false, site.id)
            XCTAssertFalse(url?.absoluteString.contains("QUERY") ?? true, site.id)
        }
    }

    // MARK: Search addresses

    func testSearchAddressEncodesTheWords() {
        let printables = Catalog.sites.first { $0.id == "printables" }!
        XCTAssertEqual(Catalog.searchURL(site: printables, term: "  Van's RV-14 & more ")?.absoluteString,
                       "https://www.printables.com/search/models?q=Van%27s%20RV-14%20%26%20more")
        XCTAssertNil(Catalog.searchURL(site: printables, term: "   "))
        let thangs = Catalog.sites.first { $0.id == "thangs" }!
        XCTAssertEqual(Catalog.searchURL(site: thangs, term: "a/b")?.absoluteString,
                       "https://thangs.com/search/a%2Fb?scope=all")
        let vaf = Catalog.sites.first { $0.id == "vaf" }!
        XCTAssertEqual(Catalog.searchURL(site: vaf, term: "chock")?.absoluteString,
                       "https://www.google.com/search?q=site%3Avansairforce.net%203D%20print%20chock")
    }

    func testWebAddressFromTypedText() {
        XCTAssertEqual(Catalog.webURL(" https://www.printables.com/model/1 ")?.absoluteString, "https://www.printables.com/model/1")
        XCTAssertEqual(Catalog.webURL("printables.com/model/1")?.absoluteString, "https://printables.com/model/1")
        XCTAssertNil(Catalog.webURL(""))
        XCTAssertNil(Catalog.webURL("not a link"))
        XCTAssertNil(Catalog.webURL("cleco"))
        XCTAssertNil(Catalog.webURL("javascript:alert(1)"))
        XCTAssertNil(Catalog.webURL("file:///etc/passwd"))
    }

    func testSourceNameFromLink() {
        XCTAssertEqual(Catalog.sourceName(for: URL(string: "https://www.printables.com/model/1")!), "Printables")
        XCTAssertEqual(Catalog.sourceName(for: URL(string: "https://vansairforce.net/threads/x.1/")!), "Van's Air Force forum")
        XCTAssertEqual(Catalog.sourceName(for: URL(string: "https://www.example.org/a")!), "example.org")
        XCTAssertEqual(Catalog.sourceName(for: URL(string: "https://notprintables.com/a")!), "notprintables.com")
    }

    // MARK: Reading catalog files

    func testNewerCatalogWinsAndTiesKeepTheFirst() {
        let v1 = CatalogFile(version: 1, updated: "a", items: [item("a", "A")])
        let v2 = CatalogFile(version: 2, updated: "b", items: [item("a", "A"), item("b", "B")])
        let v3empty = CatalogFile(version: 3, updated: "c", items: [])
        XCTAssertEqual(Catalog.newer(v1, v2), v2)
        XCTAssertEqual(Catalog.newer(v2, v1), v2)
        XCTAssertEqual(Catalog.newer(v1, nil), v1)
        XCTAssertEqual(Catalog.newer(v1, v3empty), v1, "an empty catalog never replaces a good one")
        let other1 = CatalogFile(version: 1, updated: "z", items: [item("z", "Z")])
        XCTAssertEqual(Catalog.newer(v1, other1), v1)
    }

    func testDecodeDropsRepeatsAndToleratesUnknownKinds() {
        let json = """
        {"version":5,"updated":"2027-01-01","items":[
         {"id":"a","name":"A","kind":"jig","fits":["RV-14"],"summary":"s","source":"x","url":"https://a.example.com"},
         {"id":"a","name":"A again","kind":"jig","fits":["RV-14"],"summary":"s","source":"x","url":"https://a.example.com"},
         {"id":"b","name":"B","kind":"hologram","fits":["RV-10"],"summary":"s","source":"x","url":"https://b.example.com","linkIsSearch":true}
        ]}
        """
        let file = Catalog.decode(Data(json.utf8))
        XCTAssertEqual(file?.version, 5)
        XCTAssertEqual(file?.items.map { $0.name }, ["A", "B"])
        XCTAssertEqual(file?.items.last?.kind, .other)
        XCTAssertEqual(file?.items.last?.opensSearch, true)
        XCTAssertNil(Catalog.decode(Data("<html>not found</html>".utf8)))
    }

    // MARK: Filtering

    func testFilterByWordsKindModelAndMarks() {
        let items = [
            item("a", "Cleco tray", kind: .organizer, fits: ["All RVs"], summary: "Holds clecos"),
            item("b", "Tank cradle", kind: .jig, fits: ["RV-14"], summary: "Holds a fuel tank"),
            item("c", "Torque tube guide", kind: .jig, fits: ["RV-10"]),
            item("d", "My bracket", kind: .mount, fits: ["RV-14"], mine: true),
        ]
        let marks = ["c": Mark(favorite: true, status: .works, notes: "PETG, fit first time")]
        func ids(_ f: CatalogFilter) -> [String] { Catalog.apply(f, to: items, marks: marks).map { $0.id } }

        // No filter: favorite first, then the owner's own, then by name.
        XCTAssertEqual(ids(CatalogFilter()), ["c", "d", "a", "b"])
        XCTAssertEqual(ids(CatalogFilter(text: "holds")), ["a", "b"])
        XCTAssertEqual(ids(CatalogFilter(text: "HOLDS tank")), ["b"])
        XCTAssertEqual(ids(CatalogFilter(text: "petg")), ["c"], "notes are searched too")
        XCTAssertEqual(ids(CatalogFilter(kind: .jig)), ["c", "b"])
        XCTAssertEqual(ids(CatalogFilter(model: "RV-14")), ["d", "a", "b"], "All RVs entries fit every model")
        XCTAssertEqual(ids(CatalogFilter(model: "RV-10")), ["c", "a"])
        XCTAssertEqual(ids(CatalogFilter(favoritesOnly: true)), ["c"])
        XCTAssertEqual(ids(CatalogFilter(mineOnly: true)), ["d"])
        XCTAssertEqual(ids(CatalogFilter(status: .works)), ["c"])
        XCTAssertEqual(ids(CatalogFilter(text: "zzz")), [])
    }

    func testModelListPutsRV14First() {
        let items = [item("a", "A", fits: ["RV-7", "RV-10"]), item("b", "B", fits: ["All RVs", "RV-14"]),
                     item("c", "C", fits: ["See thread", "RV-9"])]
        XCTAssertEqual(Catalog.models(in: items), ["RV-14", "RV-7", "RV-9", "RV-10"])
    }

    // MARK: Saving on the phone

    @MainActor
    func testFindsAndMarksAreSavedAndReadBack() throws {
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: folder) }
        let shipped = CatalogFile(version: 1, updated: "a", items: [item("a", "A")])

        let store = CatalogStore(folder: folder, bundled: shipped)
        XCTAssertEqual(store.allItems.map { $0.id }, ["a"])
        store.saveMine(item("mine-1", "My jig"))
        store.toggleFavorite("a")
        var m = store.mark(for: "mine-1")
        m.status = .printed
        m.notes = "0.2 mm, ASA"
        store.setMark(m, for: "mine-1")

        let again = CatalogStore(folder: folder, bundled: shipped)
        XCTAssertEqual(again.allItems.map { $0.id }, ["mine-1", "a"])
        XCTAssertTrue(again.allItems[0].isMine)
        XCTAssertTrue(again.mark(for: "a").favorite)
        XCTAssertEqual(again.mark(for: "mine-1"), Mark(favorite: false, status: .printed, notes: "0.2 mm, ASA"))

        // Editing replaces, un-marking removes the mark, deleting removes the find and its mark.
        var edited = item("mine-1", "My better jig")
        edited.mine = true
        again.saveMine(edited)
        XCTAssertEqual(again.user.myItems.map { $0.name }, ["My better jig"])
        again.toggleFavorite("a")
        XCTAssertNil(again.user.marks["a"])
        again.deleteMine("mine-1")
        let last = CatalogStore(folder: folder, bundled: shipped)
        XCTAssertEqual(last.allItems.map { $0.id }, ["a"])
        XCTAssertTrue(last.user.marks.isEmpty)
    }

    @MainActor
    func testDownloadedCatalogIsUsedOnlyWhenNewerAndIsKept() throws {
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: folder) }
        let shipped = CatalogFile(version: 2, updated: "a", items: [item("a", "A")])
        let store = CatalogStore(folder: folder, bundled: shipped)

        let older = try JSONEncoder().encode(CatalogFile(version: 1, updated: "o", items: [item("o", "Old")]))
        XCTAssertFalse(store.take(downloaded: older))
        XCTAssertFalse(store.take(downloaded: Data("oops".utf8)))
        XCTAssertEqual(store.catalog, shipped)

        let newer = try JSONEncoder().encode(CatalogFile(version: 3, updated: "n", items: [item("a", "A"), item("n", "New")]))
        XCTAssertTrue(store.take(downloaded: newer))
        XCTAssertEqual(store.catalog.items.map { $0.id }, ["a", "n"])
        XCTAssertEqual(store.refreshNote, "Catalog updated: 1 new entry.")

        // The downloaded copy is still there after a restart, until the app itself ships a newer one.
        XCTAssertEqual(CatalogStore(folder: folder, bundled: shipped).catalog.version, 3)
        let shipped4 = CatalogFile(version: 4, updated: "s", items: [item("s", "Shipped")])
        XCTAssertEqual(CatalogStore(folder: folder, bundled: shipped4).catalog, shipped4)
    }
}
