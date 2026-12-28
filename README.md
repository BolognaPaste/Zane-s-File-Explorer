# Zane's File Explorer

A Windows file manager with two independent file displays in one window. The blue address bar marks the source. Select a file and use **Copy Files** or **Move** to send it to the other pane. Click either pane or press **Tab** to switch sides.

The default layout uses compact rows, folder tabs at the bottom and a draggable divider. Double-click the divider to reset it. Open **Layout → Navigation pane** for the folder tree, or **Layout → Link navigation** to follow matching subfolders. Drag folders to the Favorites bar to pin them.

The arrow next to each address opens that tab’s history. The arrow pointing across the divider opens the same folder on the other side. In wider panes, the bottom-right buttons switch between Details and thumbnails. The search box’s filter button adds file types, dates or size limits.

## Download

The current Windows build is native x64 C++20 with Qt 6 Widgets. Run `out\ZanesExplorer\ZanesExplorer.exe` from the deployed folder or use `out\ZanesExplorer-Setup-x64.exe`. Keep the DLLs and plugin folders beside the executable. Older GitHub releases use Tauri.

The locally built installer is unsigned.

## Features

- **Two panes with tabs.** Copy or move between them with F5 and F6, or drag and drop.
- **This PC in either pane.** Click the Home icon, choose This PC in Quick access, or type `This PC` in the address field. Browse drives, quick access and recent files with the other pane still visible. Use Back to return to the previous folder. When copying toward This PC, choose a specific destination folder.
- **Inline folder trees.** Click a folder arrow to expand or collapse subfolders beneath it. Click a child name to navigate, or middle-click it to open a background tab. In Details, Right and Left expand and collapse the focused folder.
- **Fast.** Folder scans, thumbnail loading and transfers use separate worker pools.
- **Type to find.** Start typing to jump to a file, or filter the folder from the search box. Press Enter to search subfolders too.
- **Rename in place** with F2, or rename many files at once with find and replace and numbering.
- **Undo and redo** (Ctrl+Z / Ctrl+Y) for eligible creations, renames, moves, copies and recoverable deletes. Session history excludes overwritten destinations, merged folders and permanent deletion.
- **Drag files out** into other apps, such as a browser, chat or email.
- **Big copies show progress**, with time left and a Cancel button.
- **Thumbnails and previews** for images, video, audio, PDFs, text and Markdown.
- **Remembers things.** Your tabs, and each folder's sort order and view.
- **Appearance.** Light, dark, Windows system colors, and a space palette. Right-click a column heading to customize Details view.
- **Tabs.** Drag to reorder, or right-click a tab to rename, color, lock or save a group.
- **Photo details.** Hover for a preview and available camera metadata, or choose Slideshow.
- **Media grid.** Album folders, songs, pictures and videos display local artwork or previews. Media-heavy folders open as a grid automatically. Press **Ctrl+Shift+2** for large thumbnails, **Ctrl+Shift+6** for Details or use **View → Automatic media view** to restore detection.
- **Tools.** Find duplicate files, review changes between two folders, save searches and organize references into collections.
- **Clipboard.** Cut and copy file paths as Windows file selections. Settings lets you switch off the default transfer queue.

Find shortcuts in **Settings → Keyboard and mouse** and assign additional ones under **Settings → Customize**. See the [feature comparison and limitations](FEATURES.md).


## Building the native application

Use x64 Windows with Visual Studio 2022 Build Tools, the C++ desktop workload, CMake, the Windows SDK and NSIS. The setup script uses winget for missing build tools and a local Python environment for the Qt SDK. Install the Python 3 launcher first if you need the SDK download.

```powershell
powershell -ExecutionPolicy Bypass -File setup.ps1
powershell -ExecutionPolicy Bypass -File build-native.ps1 -Test -Installer
```

Use `-Deploy` for a portable folder without making the installer, or `-Run` to launch the development build. To use an existing Qt installation, supply `-Qt C:\Qt\6.8.3\msvc2022_64` with Widgets, Concurrent, Multimedia, SVG, Image Formats and PDF installed. The application runs without Python, Node, Rust or WebView2.

The optional npm commands `npm run dev`, `npm test` and `npm run build` call the same PowerShell script. The earlier app remains in `src` and `src-tauri`. Its npm commands are `legacy:dev` and `legacy:build`.

## One-time profile migration

The native app saves preferences under `HKCU\Software\ZanesExplorer\ZanesExplorer`. Migration reads the old app's WebView2 local storage from a temporary copy. The converter accepts only recognized explorer keys. The source remains intact. The exported JSON and the backup contain private folder paths. Keep them outside the repository.

For a new migration, close both apps first. The one-time export helper requires Node.js. The running explorer has no Node dependency. Skip this step if settings have already been imported. A new export refuses to overwrite an existing file. Reimporting replaces the corresponding native settings.

```powershell
npm.cmd install --prefix .native-sdk/profile-reader --ignore-scripts --no-audit --no-fund classic-level@3.0.0
node tools/export-settings.cjs
$profileFile = Join-Path $env:LOCALAPPDATA 'ZanesExplorer\legacy-profile.json'
$exe = (Resolve-Path out\ZanesExplorer\ZanesExplorer.exe).Path
foreach ($mode in '--import-legacy','--verify-legacy','--check-session') {
    $p = Start-Process $exe -ArgumentList "$mode `"$profileFile`"" -WindowStyle Hidden -Wait -PassThru
    if ($p.ExitCode) { throw "$mode failed with exit code $($p.ExitCode)" }
}
```

The importer saves the previous native keys in a timestamped INI file beside the JSON. Verification writes `import-report.txt` there. The session check opens the saved paths, checks active tabs and pane visibility, and exits. It expects a saved two-pane session with accessible folders. These commands are for the migration itself. Subsequent changes to preferences and tabs can intentionally differ from the original export.

## Native architecture

The executable starts in `native/main.cpp`. The Qt event loop owns widgets, the virtual table model and the pixmap cache. The scan pool has three workers. Thumbnail decoding, file jobs and analysis each have two. Media and analysis threads run at low priority. Obsolete scans receive cancellation flags and their results are ignored. Thumbnail requests are limited to twelve in flight per pane with a 32 MiB pixmap budget per pane. Folder watchers debounce bursts of updates.

`native/operations.cpp` dispatches Windows Shell file operations on COM-initialized worker threads. Windows provides progress and conflict dialogs. ZIP uses Windows tar. RAR requires WinRAR. Recovery is explicit if Windows declines to recycle a file. The optional same-drive Recovery folder is under the current user's local app data. Use **Tools → Recovery folder** to review retained items. They consume space until moved or deleted. Undo history is in memory for this session.

## Verification

The `-Test` switch exercises an isolated settings profile and temporary folders, including real file operations. See `native-results.txt` for individual assertions. A test rendering is written to `native-ui.png`. Windows font rendering requires the Windows platform plugin. The offscreen plugin can produce missing glyphs.

For a two-minute load test, use `powershell -ExecutionPolicy Bypass -File build-native.ps1 -StressSeconds 120`. The test creates 10,000 temporary text files, 240 JPEGs, and copy targets inside an isolated directory under `out`. It measures listing and filter times, event-loop intervals, memory, handles and cache use. Copies are verified by SHA-256. The report is `out\performance.txt`. Fixture creation and cleanup take extra time.

See [native coverage and limitations](FEATURES.md) before replacing an existing installation.
