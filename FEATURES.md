# Feature comparison

## Native x64 build

The primary executable is built from the C++ sources in `native/`. The historical comparison below describes the 0.3 Tauri baseline. The native port uses the same two-pane workflow, bottom tabs, inline trees, media detection, transfer commands, navigation locks, collections, folder formats and analysis tools.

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

Additional live checks are needed for shell extensions, external drag and drop, clipboard interoperability, playback across codecs, WinRAR, online and disconnected network shares, mid-transfer cancellation, installer lifecycle and extended load. The previous frontend remains available through the legacy build commands.

## Earlier Tauri comparison

The starting point already had tabs, two panes, live folder updates, file previews, multi-rename, archive actions, drag and drop, conflict handling, progress, cancellation, undo, redo, folder-specific sorting and a graph view. This comparison records the additional behavior and the important differences from the reference products.

## Working with two folders

| Reference | What the app does | Limits |
| --- | --- | --- |
| [Opus dual display](https://docs.dopus.com/doku.php?id=basic_concepts:the_lister:dual_display) and [source and destination](https://docs.dopus.com/doku.php?id=basic_concepts:source_and_destination) | Two independent displays share one window. The blue bar identifies the active source. Each side has history, path entry, tabs, selection, counts and available space. Copy Files and Move target the opposite folder. | F5 and F6 retain the original transfer bindings by default. The Windows keys option changes them to refresh and focus navigation. |
| [Opus locked tabs](https://docs.dopus.com/doku.php?id=basic_concepts:the_lister:tabs:locked_tabs) and [tab groups](https://docs.dopus.com/doku.php?id=basic_concepts:the_lister:tabs) | Lock a tab to its current folder, rename it, choose a color, drag it to reorder, or save a group. Navigation from a locked tab opens a new tab. | One lock mode. Groups append to the active pane. The last tab in each pane stays open. |
| [Opus navigation lock](https://docs.dopus.com/doku.php?id=basic_concepts:the_lister:dual_display) | Layout → Link navigation pairs the current roots and follows matching relative paths. | Changing tabs, leaving the paired roots or encountering a missing folder unlinks them. Missing directories are never created automatically. |
| [Opus synchronization](https://docs.dopus.com/doku.php?id=file_operations:copying_moving_and_deleting_files:copying_updated_files:synchronize) | Tools → Compare and sync checks names, sizes and modification times. Review the differences and copy checked files from the active side. New and newer files start checked. Existing targets use the normal conflict prompt. | One direction and one directory level. This does not mirror deletions, compare file contents or recursively synchronize trees. |
| [Opus duplicate finder](https://docs.dopus.com/doku.php?id=additional_functionality:duplicate_file_finder) | Tools → Find duplicates recursively groups same-size candidates by SHA-256. Select a path to reveal it. The file context menu also offers a single-file checksum. | Read-only results. Skips links and Windows reparse points. Identical paths to hard-linked content can represent the same storage. |
| [Opus collections](https://docs.dopus.com/doku.php?id=basic_concepts:virtual_file_system:file_collections) | Select items and use Add to collection. Tools → Saved items reopens references. | Collections, color labels, favorites and recent items store local paths. External moves and renames can make references stale. |

## Windows conventions and customization

| Reference | Behavior and scope |
| --- | --- |
| [File Explorer in Windows](https://support.microsoft.com/en-us/windows/experience/fileexplorer/file-explorer-in-windows) | Quick access, favorites, recent files, compact rows, hidden files, extensions, and separate preview and details modes. The recent list tracks files opened here. Disable it in Settings to clear that history. Network and Recycle Bin open the corresponding Windows shell folders. |
| [Microsoft keyboard shortcuts](https://support.microsoft.com/en-gb/accessibility/windows/keyboard-shortcuts-in-windows) | Ctrl+N opens another window, Ctrl+R refreshes, Ctrl+D recycles, Ctrl+Plus fits columns, Ctrl+Shift+E reveals the current path, Alt+Shift+P toggles details, F11 toggles maximization. Ctrl+Shift+B toggles the sidebar and Ctrl+Shift+D toggles dual panes. |
| [Windows Shell clipboard formats](https://learn.microsoft.com/en-us/windows/win32/shell/clipboard) | File selections use CF_HDROP and Preferred DropEffect. Paste rechecks the clipboard, asks before moving, and uses the app's normal transfer and undo system. Virtual items without filesystem paths are unsupported. |
| [Advanced Query Syntax](https://learn.microsoft.com/en-us/windows/win32/search/-search-3x-advancedquerysyntax) and [Opus filter bar](https://docs.dopus.com/doku.php?id=basic_concepts:searching_and_filtering:filter_bar) | Press * to focus the filter. Enter searches recursively. Try `name:*.jpg -draft modified:30d`, `kind:document`, `ext:png,jpg` or `size:>10MB`. Save a query through the funnel menu. Escape clears it. The search uses the app's filesystem walker and a 5,000-result limit. Full Windows index queries, content search and Everything integration are absent. |
| [Opus customization](https://docs.dopus.com/doku.php?id=customize) and [folder formats](https://docs.dopus.com/doku.php?id=basic_concepts:folder_options:folder_formats) | Customize selected toolbar buttons, app shortcuts, column widths, visible fields and order. Sorting, grouping and thumbnail size can be remembered by folder. Column choices are global. The status bar summarizes file types and space. Use the folder chevron to browse direct children. |
| [GPSoftware overview](https://www.gpsoft.com.au/), [TechSpot feature listing](https://www.techspot.com/downloads/6949-directory-opus.html) and [PCWorld's earlier Opus review](https://www.pcworld.com/article/444587/directory-opus-11-review-the-premier-file-manager-for-power-users.html) | The interface keeps advanced tools in menus. Optional queuing serializes app transfers within one window. Hover previews show available JPEG EXIF fields from the first 128 KiB. The slideshow cycles through supported pictures in the visible list. |

## Media thumbnails

Automatic media view recognizes the standard media libraries and folders dominated by pictures, songs or videos. For an artist directory it samples up to five child folders and checks their first 64 entries for media. Explicit per-folder view choices take priority. Select **View → Large thumbnails** to override detection.

The app checks local cover images, embedded track artwork and Windows thumbnail providers. It draws a CD case for album art, uses a video frame when available, and displays a labeled fallback when no cover or supported codec is available. Windows format support varies. Album scans check up to 512 direct entries and try up to three candidates of each media type. Artwork is never downloaded. The app caches previews in memory and only requests items near the visible portion of the grid. Use **Ctrl+R** after changing artwork.

## Remaining differences

There is no claim of complete Windows Explorer or Directory Opus parity. Native cloud account search and sync badges, shell-extension menus, built-in FTP/SFTP, administrator elevation, an archive-as-folder filesystem, scripting, global hotkeys, image conversion, exhaustive metadata editing and full two-way synchronization remain outside this build. No placeholder buttons were added for those services.

## Verification

Rust tests exercise actual temporary folders, transfer conflict handling, cancellation, duplicate detection, wildcard matching and nested destination rejection. Headless browser tests exercise the interface with a simulated Tauri bridge. Native Windows clipboard handoff, external drag-and-drop, WinRAR, shell integration, installation, and the complete WebView2 interaction path need a live Windows check.
