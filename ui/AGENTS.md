# ui/AGENTS.md

`ccm_ui` static library — Qt Widgets adapter. The **only** target that may include Qt headers. Read the root `AGENTS.md` first.

## Layer pointers

- `include/ccm/ui/AppContext.hpp` — the boundary type. UI code talks to core only through this struct.
- `include/ccm/ui/IGameView.hpp` — per-game UI bundle. `MainWindow` only sees `IGameView`. Games that own their layout (`hostsOwnLayout`, all current games) return a `CollectionChrome` from `contentPanel`.
- `include/ccm/ui/MainWindow.hpp` + `src/MainWindow.cpp` — top-level `QMainWindow` (default size `1331×770`). File / Game / Sets / Help come from `QMenuBar`. The shared toolbar is hidden while the active game hosts its own layout. Startup load is deferred with `QTimer::singleShot(0, ...)`.
- `include/ccm/ui/CollectionChrome.hpp` — `QTabWidget` ("Single Cards" plus a second page), toolbar, filter, and splitter. Fusion paints the tabs from the application palette.
- `include/ccm/ui/BaseCardListPanel.hpp` — header-only `QTableView` template. Text columns, centered SVG flag columns (`IconColumnDelegate`), multi-select, header sort, filter, Ctrl+C TSV. Signals live on the non-template `CardListHost` base (`cardSelectionChanged`, `cardActivated`, `statusMessage`) because moc cannot run on a class template.
- `include/ccm/ui/BaseSelectedCardPanel.hpp` — detail grid, flag strip, image list, and the async preview fetch. Deliver results with `QMetaObject::invokeMethod` on `QApplication` and the `alive` / generation guard. Decode with `QImage` / `QPixmap`.
- `include/ccm/ui/BaseCardEditDialog.hpp` — Add/Edit form. Edit mode confirms only when the card differs from the snapshot taken at open. Set combo typeahead is an event filter (prefix, then substring, ASCII-folded).
- `include/ccm/ui/Theme.cpp` — one light and one dark Fusion palette, plus `QStyleHints::setColorScheme` so the Windows title bar follows. Do not recolor individual controls.
- `include/ccm/ui/SvgIcons.hpp` — SVG templates with `@FILL@`, rasterized by `QSvgRenderer`.
- `include/ccm/ui/SwitchCtrl.hpp` — small palette-painted pill used by Yu-Gi-Oh! set name/code and the Pokemon region row.

## Conventions

1. **Only consume core through `AppContext`.** Do not include `ccm/infra/` headers here.
2. **Image decoding lives here, not in core.** Use `QImage` / `QPixmap`.
3. **Ownership.** Widgets are heap-allocated with a Qt parent. Do not `unique_ptr` a `QWidget` that has a parent. `IGameView` objects are owned by `app/main.cpp`.
4. **Signals, not a custom event type.** Each game view connects `CardListHost::cardSelectionChanged` to its typed selected panel. `MainWindow` never sees a `MagicCard` or a `PokemonCard`.
5. **`Q_OBJECT` cannot live on a class template.** Put signals on a non-template `QWidget` base. List every `Q_OBJECT` header in `ui/CMakeLists.txt` so AUTOMOC sees it.
6. **One game at a time.** In-game Single Cards / Set Completion (or Deck Check) is a `QTabWidget`, not a second Game menu entry.
7. **No `ccm_warnings` on `ccm_ui` or `ccm`.** Qt headers are noisy under that flag set.
8. **Do not touch widgets off the GUI thread.** Preview and auto-detect work uses `std::thread` plus `QMetaObject::invokeMethod(..., Qt::QueuedConnection)` and an `alive` flag flipped in the destructor.
9. **UTF-8 at the boundary.** Domain strings are UTF-8 `std::string`. Use `QString::fromUtf8` / `toUtf8` (`qUtf8` / `toUtf8` in `UiText.hpp`).
10. **Theme is application-wide.** `applyTheme(Theme)` sets the Fusion palette and `QStyleHints::setColorScheme`. Do not port HWND subclassing, owner-drawn buttons, custom list headers, or custom tab strips. SVG icons are the exception: re-rasterize them when the palette changes because `@FILL@` is baked into the pixmap.
11. **Sort key is not always the display key.** New columns extend the core `CardSorter` / `CardFilter` helpers and their tests.
12. **Startup stays deferred.** `MainWindow` loads the collection on a 0-timer. `BaseCardListPanel` selects the first row on a 0-timer when there was no previous selection.
13. **Dialogs use stock Qt.** `QMessageBox` and `QFileDialog` follow the Fusion palette. Do not build a second themed message box.
14. **Preview fallbacks stay.** Magic, Pokémon West, Japanese Pokémon, Yu-Gi-Oh!, Yu-Gi-Oh! Bandai, and Digi-Battle card backs in `BaseSelectedCardPanel` stay in place, including the bundled PNGs under `ui/assets/`.

## Adding a new game UI

1. Derive `<Name>CardListPanel`, `<Name>SelectedCardPanel`, and `<Name>CardEditDialog` from the matching `Base*` template and call `buildLayout()` / `buildAndPopulate()` from the constructor body.
2. Add `<Name>GameView : public IGameView` that owns a `CollectionChrome`, connects list signals to the selected panel, and implements add/edit/delete/update.
3. Append the view in `app/main.cpp`'s `AppContext::gameViews`.
4. Add any new SVG glyphs to `SvgIcons` with `@FILL@`.
5. Register new `.cpp` files, and any new `Q_OBJECT` headers, in `ui/CMakeLists.txt`.

## Commands

Build UI only: `cmake --build build --target ccm_ui`

After a theming change, rebuild and run `ccm` (`ccm3.exe`), not only `ccm_ui`.
