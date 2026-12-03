import SwiftUI

struct SettingsView: View {
    @EnvironmentObject private var store: CatalogStore

    private var build: String {
        let info = Bundle.main.infoDictionary
        let version = info?["CFBundleShortVersionString"] as? String ?? "?"
        let number = info?["CFBundleVersion"] as? String ?? "?"
        return "\(version) (build \(number))"
    }

    private var myCount: Int { store.user.myItems.count }

    var body: some View {
        NavigationStack {
            Form {
                Section {
                    Text("Printed and home-made parts are shop aids. Whether anything belongs on or in the airplane is your decision as the builder. Check every model's dimensions against the plans before you rely on it.")
                } header: {
                    Text("Before you print")
                }

                Section {
                    LabeledContent("Entries", value: "\(store.catalog.items.count)")
                    LabeledContent("Catalog dated", value: store.catalog.updated.isEmpty ? "unknown" : store.catalog.updated)
                    Button {
                        Task { await store.refresh() }
                    } label: {
                        if store.refreshing {
                            HStack { ProgressView(); Text("Checking...") }
                        } else {
                            Label("Check for new entries", systemImage: "arrow.clockwise")
                        }
                    }
                    .disabled(store.refreshing)
                } header: {
                    Text("Starter catalog")
                } footer: {
                    Text(store.refreshNote.isEmpty
                         ? "The app checks for new catalog entries when it opens, so the list can grow without reinstalling. It works with no internet too."
                         : store.refreshNote)
                }

                Section {
                    LabeledContent("My finds", value: "\(myCount)")
                    LabeledContent("Entries with my marks", value: "\(store.user.marks.count)")
                    if myCount > 0 || !store.user.marks.isEmpty {
                        ShareLink(item: store.userFileURL) {
                            Label("Save a backup of my finds", systemImage: "square.and.arrow.up")
                        }
                    }
                } header: {
                    Text("Mine")
                } footer: {
                    Text("Your finds, favorites, statuses and notes are kept on this phone only. Reinstalling with Sideloadly keeps them; deleting the app removes them.")
                }

                Section("About") {
                    LabeledContent("Version", value: build)
                    Link(destination: URL(string: "https://github.com/dfwilley/Aviation-Apps/blob/main/rv-cad-catalog/README.md")!) {
                        Label("How to use this app", systemImage: "book")
                    }
                }
            }
            .navigationTitle("About")
        }
    }
}
