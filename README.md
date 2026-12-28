<div align="center">

<img src="native/icons/128x128.png" alt="" width="76" height="76">

# Zane’s File Explorer

<a href="https://github.com/BolognaPaste/Zane-s-File-Explorer/releases/latest/download/ZanesExplorer-Setup-x64.exe">
  <img src="docs/images/download.svg" alt="Download the latest Windows x64 installer (.exe)" width="260" height="48">
</a>

**Two folders. One window.**<br>
Browse a project on the left, preview its artwork on the right, and move files between them.

![Windows x64](https://img.shields.io/badge/Windows-x64-2774D8?style=flat-square)
![C++20](https://img.shields.io/badge/C%2B%2B-20-43559F?style=flat-square)
![Qt 6 Widgets](https://img.shields.io/badge/Qt_6-Widgets-148266?style=flat-square)

[Get started](#build-on-windows)  ·  [Shortcuts](#keyboard-shortcuts)  ·  [Migrate settings](docs/MIGRATION.md)  ·  [Test results](NATIVE-TESTS.md)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/explorer-dark.png">
  <source media="(prefers-color-scheme: light)" srcset="docs/images/explorer-light.png">
  <img src="docs/images/explorer-dark.png" width="100%" alt="Zane’s File Explorer with an expanded Artwork folder and a selected PDF on the left, and nine landscape thumbnails on the right">
</picture>

<sub>Native Windows app with sample project files · <a href="docs/images/explorer-dark.png">Dark view</a> · <a href="docs/images/explorer-light.png">Light view</a></sub>

</div>

## Start with two folders

1. **Pick a destination.** Click the right pane and use the home icon to open **This PC**. Choose a drive or a Quick access folder. The left pane stays where you left it.
2. **Select your files.** Click the left pane. The blue address bar marks the source. Expand a folder with its arrow to see the tree directly beneath it.
3. **Send them across.** Press <kbd>F5</kbd> to copy or <kbd>F6</kbd> to move. Press <kbd>Tab</kbd> to switch sides and inspect the result.

> [!TIP]
> Drag the divider to give one side more room. Double-click it to return to an even split. The arrow pointing across the divider opens the current folder on the other side.

## Make the workspace yours

| When you want to… | Try this |
| --- | --- |
| **Sort a photo shoot** | Switch one pane to thumbnails. Hover for available camera details or open the preview pane for a closer look. Album folders can display local cover art. |
| **Keep a project together** | Drag folders onto the Favorites bar. Right-click a tab to color, rename or lock it, or save a set of tabs as a group. |
| **Compare two versions** | Use **Layout → Link navigation** to follow matching subfolders. **Tools → Compare and sync** lets you review one level of changes before copying selected files across. |
| **Reclaim disk space** | Calculate folder sizes or use **Tools → Find duplicates** to review matching files. The duplicate finder leaves deletion to you. |
| **Fit more on screen** | Right-click a column header to choose the details you need. Toggle the sidebar and preview independently. Choose Light, Dark, System or Space under **Settings → Appearance**. |

### Find files as you type

Press <kbd>Ctrl</kbd> + <kbd>F</kbd> to filter the active folder. Press <kbd>Enter</kbd> to include its subfolders. Combine terms with spaces or use the funnel in the search box.

| Search | Matches |
| --- | --- |
| `kind:picture modified:7d` | Pictures changed in the last seven days |
| `ext:mp4,mkv size:>500mb` | MP4 and MKV files larger than 500 MB |
| `*.pdf -draft` | PDFs without “draft” in the filename |

## Keyboard shortcuts

| Keys | Action | Keys | Action |
| --- | --- | --- | --- |
| <kbd>Tab</kbd> | Switch panes | <kbd>Ctrl</kbd> + <kbd>U</kbd> | Swap folders |
| <kbd>F5</kbd> | Copy across | <kbd>F6</kbd> | Move across |
| <kbd>F2</kbd> | Rename selection | <kbd>F7</kbd> | New folder |
| <kbd>Ctrl</kbd> + <kbd>T</kbd> | New tab | <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>T</kbd> | Reopen a tab |
| <kbd>Ctrl</kbd> + <kbd>L</kbd> | Edit the path | <kbd>Alt</kbd> + <kbd>P</kbd> | Toggle preview |
| <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>2</kbd> | Large thumbnails | <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>6</kbd> | Details view |

These are the defaults. **Settings → Customize** lets you remap shortcuts. The Windows F5 and F6 option changes those keys to Refresh and Switch pane after a restart.

## Build on Windows

The native x64 app is built from [C++20 and Qt 6 Widgets](native/). Start in a PowerShell window at the repository root. The setup script uses **WinGet** for missing build tools and the **Python 3 launcher** to download Qt into `.native-sdk`.

```powershell
powershell -ExecutionPolicy Bypass -File .\setup.ps1
powershell -ExecutionPolicy Bypass -File .\build-native.ps1 -Test -Installer
```

| Output | How to use it |
| --- | --- |
| `out\ZanesExplorer\ZanesExplorer.exe` | Start the portable app. Keep the DLLs and plugin folders beside it. |
| `out\ZanesExplorer-Setup-x64.exe` | Install for the current user and add a Start menu shortcut. Local builds are unsigned. |

**Looking for the previous version?** The [Rust branch](https://github.com/BolognaPaste/Zane-s-File-Explorer/tree/Rust) preserves the Tauri app, its tests and its original build instructions. Follow the [one-time migration guide](docs/MIGRATION.md) to bring over your settings, tabs and saved locations.

<details>
<summary><strong>Build options and dependencies</strong></summary>

Use Visual Studio 2022 Build Tools with the C++ desktop workload, CMake, the Windows SDK and Qt 6.8.3 for MSVC x64. The installer also needs NSIS. Supply `-Qt C:\Qt\6.8.3\msvc2022_64` to use an existing Qt SDK with Widgets, Concurrent, Multimedia, SVG, Image Formats and PDF.

| Build switch | Result |
| --- | --- |
| `-Run` | Launch the development build |
| `-Deploy` | Assemble the portable folder |
| `-Test` | Run the isolated self-test and write `native-results.txt` |
| `-StressSeconds 120` | Exercise large folders, transfers and thumbnails, then write `out\performance.txt` |

The packaged app runs without Node.js, Python, Rust or WebView2. Run the PowerShell script directly from the repository root.

</details>

<details>
<summary><strong>File safety, recovery and media support</strong></summary>

Undo and redo apply to eligible operations during the current session. Overwrites, merged destinations and permanent deletions can be irreversible. If Windows declines to recycle an item, the app stops and may offer to move it to same-drive recovery storage. Open **Tools → Recovery folder** to review retained files.

ZIP support uses Windows tar. RAR requires WinRAR. Video frames, embedded album art and some image formats depend on installed codecs and Windows thumbnail providers.

</details>

<details>
<summary><strong>Inside the native app</strong></summary>

The [Qt event loop](native/main.cpp) owns the widgets, virtual file table and thumbnail cache. Separate worker pools handle [folder scans and decoding](native/files.cpp), [file operations](native/operations.cpp) and analysis. Each [pane](native/pane.cpp) limits thumbnail work to 12 requests in flight and uses a 32 MiB pixmap cache. Switching folders cancels obsolete scans.

See the [native test report](NATIVE-TESTS.md) for measured timings, memory use and coverage limits.

</details>

---

<div align="center">

[Feature comparison](FEATURES.md) · [Test report](NATIVE-TESTS.md) · [Third-party notices](native/licenses/NOTICE.txt) · [Report an issue](https://github.com/BolognaPaste/Zane-s-File-Explorer/issues)

</div>
