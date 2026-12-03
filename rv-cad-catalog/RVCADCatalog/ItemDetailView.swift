import SwiftUI

/// One entry: what it is, the link, and the owner's own status and notes.
struct ItemDetailView: View {
    @EnvironmentObject private var store: CatalogStore
    @Environment(\.openURL) private var openURL
    @Environment(\.dismiss) private var dismiss
    let itemID: String

    @State private var notes = ""
    @State private var editing = false
    @State private var confirmDelete = false

    private var item: CatalogItem? { store.allItems.first { $0.id == itemID } }

    var body: some View {
        Group {
            if let item = item {
                content(item)
            } else {
                Text("This entry is no longer in the catalog.").foregroundStyle(.secondary)
            }
        }
        .navigationBarTitleDisplayMode(.inline)
    }

    private func content(_ item: CatalogItem) -> some View {
        let mark = store.mark(for: item.id)
        return Form {
            Section {
                VStack(alignment: .leading, spacing: 8) {
                    Text(item.name).font(.title2.weight(.semibold))
                    Label(item.kind.short, systemImage: item.kind.symbol)
                        .font(.subheadline).foregroundStyle(Color.accentColor)
                    if !item.summary.isEmpty { Text(item.summary) }
                }
                .padding(.vertical, 4)
                if !item.fits.isEmpty { LabeledContent("For", value: item.fits.joined(separator: ", ")) }
                if let by = item.by, !by.isEmpty { LabeledContent("By", value: by) }
                LabeledContent("Where", value: item.source)
            }

            Section {
                if let link = item.link {
                    Button {
                        openURL(link)
                    } label: {
                        Label(item.opensSearch ? "Search for it on \(item.source)" : "Open the page",
                              systemImage: item.opensSearch ? "magnifyingglass" : "safari")
                    }
                    ShareLink(item: link) { Label("Share the link", systemImage: "square.and.arrow.up") }
                } else {
                    Text("This entry has no link.").foregroundStyle(.secondary)
                }
            } footer: {
                if item.opensSearch {
                    Text("This opens a search for the name, because the page's exact address isn't in the catalog. Once you find it, tap + on the Catalog screen to save the exact link as your own find.")
                } else if !item.isMine {
                    Text("Links go to other people's pages, which can move or disappear. If this one is dead, try the Search tab.")
                }
            }

            Section("My status") {
                Toggle(isOn: Binding(
                    get: { store.mark(for: item.id).favorite },
                    set: { on in var m = store.mark(for: item.id); m.favorite = on; store.setMark(m, for: item.id) }
                )) { Label("Favorite", systemImage: "star") }
                Picker(selection: Binding(
                    get: { store.mark(for: item.id).status },
                    set: { s in var m = store.mark(for: item.id); m.status = s; store.setMark(m, for: item.id) }
                )) {
                    ForEach(PrintStatus.allCases) { s in Text(s.label).tag(s) }
                } label: {
                    Label("Status", systemImage: mark.status.symbol)
                }
            }

            Section {
                TextField("Print settings, material, what fit, what you changed", text: $notes, axis: .vertical)
                    .lineLimit(3...10)
                    .onChange(of: notes) { text in
                        var m = store.mark(for: item.id)
                        if m.notes != text { m.notes = text; store.setMark(m, for: item.id) }
                    }
            } header: {
                Text("My notes")
            }

            if item.isMine {
                Section {
                    Button("Edit this find") { editing = true }
                    Button("Delete this find", role: .destructive) { confirmDelete = true }
                }
            }
        }
        .onAppear { notes = mark.notes }
        .sheet(isPresented: $editing) { AddFindView(existing: item) }
        .confirmationDialog("Delete \"\(item.name)\"?", isPresented: $confirmDelete, titleVisibility: .visible) {
            Button("Delete", role: .destructive) {
                store.deleteMine(item.id)
                dismiss()
            }
        } message: {
            Text("This removes your find and its notes from the phone. It can't be undone.")
        }
    }
}
