import SwiftUI
import UIKit

/// Add one of the owner's own finds, or edit one.
struct AddFindView: View {
    @EnvironmentObject private var store: CatalogStore
    @Environment(\.dismiss) private var dismiss
    let existing: CatalogItem?

    @State private var name = ""
    @State private var link = ""
    @State private var kind = ItemKind.tool
    @State private var fits = "RV-14"
    @State private var summary = ""
    @State private var by = ""
    @State private var loaded = false

    private static let fitChoices = ["RV-14", Catalog.allRVs, "RV-10", "RV-12", "Shop (any aircraft)"]

    private var trimmedName: String { name.trimmingCharacters(in: .whitespacesAndNewlines) }
    private var linkOK: Bool { link.trimmingCharacters(in: .whitespaces).isEmpty || Catalog.webURL(link) != nil }
    private var canSave: Bool { !trimmedName.isEmpty && linkOK }

    var body: some View {
        NavigationStack {
            Form {
                Section {
                    TextField("Name", text: $name)
                    TextField("Link (web address)", text: $link)
                        .keyboardType(.URL)
                        .textInputAutocapitalization(.never)
                        .autocorrectionDisabled()
                    Button {
                        if let text = UIPasteboard.general.string { link = text.trimmingCharacters(in: .whitespacesAndNewlines) }
                    } label: {
                        Label("Paste the link", systemImage: "doc.on.clipboard")
                    }
                } footer: {
                    if !linkOK {
                        Text("That doesn't look like a web address.").foregroundStyle(.red)
                    } else {
                        Text("In Safari, copy the page's address, then come back and tap Paste the link. A find with no link is fine too, for one of your own designs.")
                    }
                }
                Section {
                    Picker("Kind", selection: $kind) {
                        ForEach(ItemKind.allCases) { k in Text(k.short).tag(k) }
                    }
                    Picker("For", selection: $fits) {
                        ForEach(fitOptions, id: \.self) { Text($0).tag($0) }
                    }
                    TextField("Designer (optional)", text: $by)
                }
                Section("What it is") {
                    TextField("A line or two about what it is for", text: $summary, axis: .vertical)
                        .lineLimit(2...6)
                }
            }
            .navigationTitle(existing == nil ? "Add a find" : "Edit find")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .cancellationAction) { Button("Cancel") { dismiss() } }
                ToolbarItem(placement: .confirmationAction) { Button("Save") { save() }.disabled(!canSave) }
            }
            .onAppear(perform: load)
        }
    }

    private var fitOptions: [String] {
        Self.fitChoices.contains(fits) ? Self.fitChoices : [fits] + Self.fitChoices
    }

    private func load() {
        guard !loaded else { return }
        loaded = true
        guard let e = existing else { return }
        name = e.name
        link = e.url
        kind = e.kind
        fits = e.fits.first ?? "RV-14"
        summary = e.summary
        by = e.by ?? ""
    }

    private func save() {
        let url = Catalog.webURL(link)
        let designer = by.trimmingCharacters(in: .whitespacesAndNewlines)
        let item = CatalogItem(
            id: existing?.id ?? "mine-" + UUID().uuidString,
            name: trimmedName,
            kind: kind,
            fits: [fits],
            summary: summary.trimmingCharacters(in: .whitespacesAndNewlines),
            source: url.map(Catalog.sourceName(for:)) ?? "My own design",
            url: url?.absoluteString ?? "",
            by: designer.isEmpty ? nil : designer,
            linkIsSearch: nil,
            mine: true)
        store.saveMine(item)
        dismiss()
    }
}
