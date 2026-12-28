# Zane's File Explorer

A Windows file manager with two independent file displays in one window. The blue address bar marks the source. Select a file and use **Copy Files** or **Move** to send it to the other pane. Click either pane or press **Tab** to switch sides.

The default layout uses compact rows, folder tabs at the bottom and a draggable divider. Double-click the divider to reset it. Open **Layout → Navigation pane** for the folder tree, or **Layout → Link navigation** to follow matching subfolders. Drag folders to the Favorites bar to pin them.

## Download

Get the installer from the [Releases page](https://github.com/BolognaPaste/Zane-s-File-Explorer/releases) and run it.

The installer isn't code-signed, so Windows may show a SmartScreen warning. Click **More info → Run anyway**.

## Features

- **Two panes with tabs.** Copy or move between them with F5 and F6, or drag and drop.
- **Inline folder trees.** Click a folder arrow to expand or collapse subfolders beneath it. Click a child name to navigate, or middle-click it to open a background tab. In Details, Right and Left expand and collapse the focused folder.
- **Fast.** Folders with tens of thousands of files open in a moment.
- **Type to find.** Start typing to jump to a file, or filter the folder from the search box. Press Enter to search subfolders too.
- **Rename in place** with F2, or rename many files at once with find and replace and numbering.
- **Undo and redo** (Ctrl+Z / Ctrl+Y) for renames, moves, copies and deletes.
- **Drag files out** into other apps, such as a browser, chat or email.
- **Big copies show progress**, with time left and a Cancel button.
- **Thumbnails and previews** for images, video, audio, PDFs, text and Markdown.
- **Remembers things.** Your tabs, and each folder's sort order and view.
- **Appearance.** Light, dark, Windows system colors, and the original space theme. Right-click a column heading to customize Details view.
- **Tabs.** Drag to reorder, or right-click a tab to rename, color, lock or save a group.
- **Photo details.** Hover for a preview and available camera metadata, or choose Slideshow.
- **Media grid.** Album folders, songs, pictures and videos display local artwork or previews. Media-heavy folders open as a grid automatically. Press **Ctrl+Shift+2** for large thumbnails, **Ctrl+Shift+6** for Details or use **View → Automatic media view** to restore detection.
- **Tools.** Find duplicate files, review changes between two folders, save searches and organize references into collections.
- **Clipboard.** Cut and copy file paths as Windows file selections. Enable the optional transfer queue in Settings.

Find shortcuts in **Settings → Keyboard and mouse** and assign additional ones under **Settings → Customize**. See the [feature comparison and limitations](FEATURES.md).

## Build it yourself

You need Windows 10 or 11.

1. Install the tools once. In an administrator PowerShell window, in this folder, run:
   ```
   powershell -ExecutionPolicy Bypass -File setup.ps1
   ```
2. Open a new terminal in this folder and run:
   ```
   rustup default stable-msvc
   npm install
   ```
3. Start the app:
   ```
   npm run dev
   ```
   The first run compiles the Rust code and takes a few minutes.
4. Make an installer:
   ```
   npm run build
   ```
   It ends up in `src-tauri\target\release\bundle\nsis`.

## How it's made

Built with [Tauri 2](https://tauri.app). The frontend starts at `src/index.html`. Rust file operations live in `src-tauri/src/main.rs` and `src-tauri/src/tools.rs`.

Run `cargo test --manifest-path src-tauri/Cargo.toml` for native tests. Run `node tests/ui.cjs` for headless UI checks with sample data and an isolated Chrome or Edge profile. Set `CHROME` to the browser executable if it is installed elsewhere. Screenshots are saved under `src-tauri/target/ui-checks`.
