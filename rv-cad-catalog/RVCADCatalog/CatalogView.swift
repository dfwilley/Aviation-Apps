import SwiftUI

/// The main list: the starter catalog plus the owner's own finds.
struct CatalogView: View {
    @EnvironmentObject private var store: CatalogStore
    @State private var filter = CatalogFilter()
    @State private var adding = false

    private var shown: [CatalogItem] {
        Catalog.apply(filter, to: store.allItems, marks: store.user.marks)
    }

    var body: some View {
        NavigationStack {
            List {
                if filter.isActive {
                    Section {
                        Button("Show everything") {
                            let text = filter.text
                            filter = CatalogFilter()
                            filter.text = text
                        }
                    } footer: {
                        Text(filterSummary)
                    }
                }
                if shown.isEmpty {
                    Section {
                        Text(store.allItems.isEmpty
                             ? "The catalog is empty. Pull down to check for it again."
                             : "Nothing matches. Try fewer words, or use the Search tab to look on the model sites.")
                            .foregroundStyle(.secondary)
                    }
                } else {
                    Section {
                        ForEach(shown) { item in
                            NavigationLink(value: item.id) { ItemRow(item: item, mark: store.mark(for: item.id)) }
                                .swipeActions(edge: .leading) {
                                    Button {
                                        store.toggleFavorite(item.id)
                                    } label: {
                                        Label("Favorite", systemImage: "star")
                                    }
                                    .tint(.yellow)
                                }
                        }
                    } footer: {
                        Text("\(shown.count) of \(store.allItems.count) entries")
                    }
                }
            }
            .navigationTitle("RV CAD Catalog")
            .navigationDestination(for: String.self) { id in ItemDetailView(itemID: id) }
            .searchable(text: $filter.text, prompt: "Search the catalog")
            .refreshable { await store.refresh() }
            .toolbar {
                ToolbarItem(placement: .navigationBarLeading) { filterMenu }
                ToolbarItem(placement: .navigationBarTrailing) {
                    Button {
                        adding = true
                    } label: {
                        Label("Add a find", systemImage: "plus")
                    }
                }
            }
            .sheet(isPresented: $adding) { AddFindView(existing: nil) }
        }
    }

    private var filterSummary: String {
        var parts: [String] = []
        if let k = filter.kind { parts.append(k.label) }
        if let m = filter.model { parts.append("fits \(m)") }
        if filter.favoritesOnly { parts.append("favorites") }
        if filter.mineOnly { parts.append("my finds") }
        if let s = filter.status { parts.append(s.label.lowercased()) }
        return "Showing only: " + parts.joined(separator: ", ")
    }

    private var filterMenu: some View {
        Menu {
            Toggle(isOn: $filter.favoritesOnly) { Label("Favorites only", systemImage: "star") }
            Toggle(isOn: $filter.mineOnly) { Label("My finds only", systemImage: "person") }
            Picker("Kind", selection: $filter.kind) {
                Text("Every kind").tag(ItemKind?.none)
                ForEach(ItemKind.allCases) { k in
                    Label(k.label, systemImage: k.symbol).tag(ItemKind?.some(k))
                }
            }
            .pickerStyle(.menu)
            Picker("Aircraft", selection: $filter.model) {
                Text("Any aircraft").tag(String?.none)
                ForEach(Catalog.models(in: store.allItems), id: \.self) { m in
                    Text(m).tag(String?.some(m))
                }
            }
            .pickerStyle(.menu)
            Picker("Status", selection: $filter.status) {
                Text("Any status").tag(PrintStatus?.none)
                ForEach(PrintStatus.allCases.filter { $0 != .none }) { s in
                    Label(s.label, systemImage: s.symbol).tag(PrintStatus?.some(s))
                }
            }
            .pickerStyle(.menu)
        } label: {
            Label("Filter", systemImage: filter.isActive
                  ? "line.3.horizontal.decrease.circle.fill" : "line.3.horizontal.decrease.circle")
        }
    }
}

struct ItemRow: View {
    let item: CatalogItem
    let mark: Mark

    var body: some View {
        HStack(alignment: .top, spacing: 12) {
            Image(systemName: item.kind.symbol)
                .font(.title3)
                .foregroundStyle(Color.accentColor)
                .frame(width: 30)
                .padding(.top, 2)
            VStack(alignment: .leading, spacing: 3) {
                HStack(alignment: .firstTextBaseline, spacing: 6) {
                    Text(item.name).font(.headline)
                    if mark.favorite {
                        Image(systemName: "star.fill").font(.caption).foregroundStyle(.yellow)
                            .accessibilityLabel("Favorite")
                    }
                }
                Text(item.summary).font(.subheadline).foregroundStyle(.secondary).lineLimit(2)
                Text(tagLine).font(.caption).foregroundStyle(.secondary)
                if mark.status != .none {
                    Label(mark.status.label, systemImage: mark.status.symbol)
                        .font(.caption.weight(.semibold))
                        .foregroundStyle(mark.status == .noGood ? Color.red : Color.green)
                }
            }
        }
        .padding(.vertical, 2)
    }

    private var tagLine: String {
        var parts = [item.kind.short]
        if !item.fits.isEmpty { parts.append(item.fits.joined(separator: ", ")) }
        parts.append(item.isMine ? "My find" : item.source)
        return parts.joined(separator: " · ")
    }
}
