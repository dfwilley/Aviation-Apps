import SwiftUI

@main
struct RVCADCatalogApp: App {
    @StateObject private var store = CatalogStore()

    var body: some Scene {
        WindowGroup {
            TabView {
                CatalogView()
                    .tabItem { Label("Catalog", systemImage: "square.grid.2x2") }
                SearchView()
                    .tabItem { Label("Search", systemImage: "magnifyingglass") }
                SettingsView()
                    .tabItem { Label("About", systemImage: "info.circle") }
            }
            .environmentObject(store)
            .task { await store.refresh(quiet: true) }
        }
    }
}
