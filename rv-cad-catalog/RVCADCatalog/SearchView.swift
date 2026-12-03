import SwiftUI

/// Type what you need once, then look for it on each model site.
struct SearchView: View {
    @Environment(\.openURL) private var openURL
    @AppStorage("lastSearch") private var term = ""
    @AppStorage("addVans") private var addVans = false

    private var words: String {
        let t = term.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !t.isEmpty else { return "" }
        return addVans ? "Vans RV " + t : t
    }

    var body: some View {
        NavigationStack {
            Form {
                Section {
                    TextField("What are you looking for?", text: $term)
                        .autocorrectionDisabled()
                        .submitLabel(.search)
                    Toggle("Add \"Vans RV\" to the search", isOn: $addVans)
                } footer: {
                    Text("Type it once, then tap a site below. Each one opens in Safari with the search already run. General shop tools are found best without \"Vans RV\"; airplane-specific items with it.")
                }

                Section("Quick picks") {
                    ScrollView(.horizontal, showsIndicators: false) {
                        HStack(spacing: 8) {
                            ForEach(Catalog.quickTerms, id: \.self) { t in
                                Button(t) { term = t }
                                    .buttonStyle(.bordered)
                                    .buttonBorderShape(.capsule)
                            }
                        }
                        .padding(.vertical, 2)
                    }
                    .listRowInsets(EdgeInsets(top: 6, leading: 12, bottom: 6, trailing: 0))
                }

                Section {
                    ForEach(Catalog.sites) { site in
                        Button {
                            if let url = Catalog.searchURL(site: site, term: words) { openURL(url) }
                        } label: {
                            HStack {
                                VStack(alignment: .leading, spacing: 2) {
                                    Text(site.name).font(.headline).foregroundStyle(.primary)
                                    Text(site.about).font(.caption).foregroundStyle(.secondary)
                                }
                                Spacer()
                                Image(systemName: "arrow.up.right.square").foregroundStyle(Color.accentColor)
                            }
                        }
                        .disabled(words.isEmpty)
                    }
                } header: {
                    Text(words.isEmpty ? "Sites" : "Search for \"\(words)\" on")
                } footer: {
                    Text("Found a good one? Copy its address in Safari, then tap + on the Catalog screen to keep it with your notes.")
                }
            }
            .navigationTitle("Search the sites")
        }
    }
}
