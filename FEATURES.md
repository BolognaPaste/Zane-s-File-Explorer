# Feature comparison

## Native x64 build

The primary executable is built from the C++ sources in `native/`. The [Rust branch](https://github.com/BolognaPaste/Zane-s-File-Explorer/tree/Rust) preserves the 0.3 Tauri source and its [feature comparison](https://github.com/BolognaPaste/Zane-s-File-Explorer/blob/Rust/FEATURES.md). The native port uses the same two-pane workflow, bottom tabs, inline trees, media detection, transfer commands, navigation locks, collections, folder formats and analysis tools.

| Area | Native behavior and remaining differences |
| --- | --- |
| Session | New profiles start with Home and Downloads. An optional one-time migration imports preferences and saved tabs from a copy of the earlier application's local storage. Both apps maintain independent profiles afterward. |
| Files | Windows Shell supplies progress, cancellation and collision handling. The optional queue is enabled initially. Undo checks modification times and avoids restoring over existing destinations. Permanent deletes, merges and overwrites have no guaranteed inverse. |
| Recovery | If Windows declines recycling, the app stops the operation. For an unstarted batch with no queued jobs, the app can offer a same-drive move to local recovery storage. The user has to accept it. Tools → Recovery folder opens retained files. Windows recycle settings remain unchanged. |
| Layout | The folder graph expands drives and folders, with up to 40 children per branch and 300 nodes total. Home opens This PC inside the current pane. It supports filtering, drive capacities, recent files, history and session restoration. The native themes and grouping ranges differ from the Tauri version. |
| File lists | Use Flat view for recursive files, Calculate folder sizes for the Size column, or Select by pattern to select wildcard matches. Details supports creation time and extensions. Quick filters reuse the current listing when grouping and inline expansion are off. |
| Media | Windows Shell providers and Qt image codecs supply thumbnails. Album detection uses local artwork and thumbnail providers. Availability of embedded covers, RAW images and video frames depends on installed providers. The native viewer uses Qt PDF and Qt Multimedia. |
| Shell integration | The Windows context menu is available for one item. The app uses the Windows file clipboard, native drag and drop, Windows tar for ZIP and an optional WinRAR executable. External drag sources default to copy. |

The native self-test checks two panes, inline expansion, grid and details mode, tab locks, rapid navigation, session restore, the graph dialog, search, duplicate hashing, local artwork, ZIP round trips, queued copies, move and rename inverses, changed-item checks, cancellation before dispatch and recovery. The 50,000-row check exercises model reset with preloaded data. It does not measure filesystem scan throughput.

Additional live checks are needed for shell extensions, external drag and drop, clipboard interoperability, playback across codecs, WinRAR, online and disconnected network shares, mid-transfer cancellation, installer lifecycle and extended load. See the [native test report](NATIVE-TESTS.md) for measured results.
