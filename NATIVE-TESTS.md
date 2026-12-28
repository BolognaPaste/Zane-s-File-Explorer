# Native x64 verification

## Profile and panes

A copy of the original application's WebView2 data yielded 37 preferences and a two-pane session. The importer saved the previous Qt profile, translated the data, then checked 41 native entries from a second process. All entries matched. The packaged app loaded the saved folder on the left and the virtual This PC location on the right. The session check verified both current tab indices, folder availability, active side, visibility and absence of a modal dialog. Private paths and the profile itself are excluded from this report.

The release passed 115 assertions in the Windows GUI test. CTest also passed with the offscreen plugin. The suite includes navigation, selection boundaries, in-pane This PC, session persistence, a synthetic profile import, settings, columns, folder sizes, flat view, wildcard filtering, real file operations and inverses, ZIP round trips, transfer queueing, change detection and thumbnail decoding. It also exercises 1,000 consecutive breadcrumb refreshes and a separate preloaded 50,000-row model reset.

## Interface verification

The Windows test captures light mode, dark mode with the details pane, and dark mode with the migrated accent and This PC. It checks that the Quick access cards reflow between two columns and one as the divider moves. It also verifies card navigation, status text fit, preview metadata and a small media thumbnail in Details.

A 45-second Windows run during the interface update completed 340 cycles, including 2,380 rapid navigation requests, 43 watcher changes and 40 verified copies. The 95th percentile was 68.6 ms for the 10,000-file listing and 11.2 ms for filtering. The sampled working set peaked at 115.7 MiB. There were 286 widgets at each sample. The run preceded the final adjustments to narrow-pane column and breadcrumb widths.

## Earlier load test

The Windows test created 10,000 text files and 240 JPEGs locally. It navigated rapidly between folders, filtered the large list, selected all rows, opened and closed tabs, visited This PC, scrolled the thumbnail pane, waited for watcher notifications and verified copies by SHA-256. The test explicitly rendered the viewports in a hidden window. No user documents were used for these workloads.

| Earlier run | Result |
| --- | ---: |
| Timed workload, excluding fixture creation and cleanup | 120.14 s |
| Completed cycles | 453 |
| Rapid navigation requests, including superseded requests | 3,171 |
| Watcher changes observed | 57 |
| 4 MiB copies checked | 40 |
| Sampled peak working set | 114.0 MiB |
| Sampled peak private memory | 97.2 MiB |
| Thumbnail cache after warm-up | 31.9 MiB |
| Widgets throughout | 218 |
| Windows graphics objects throughout | 16 |

| Elapsed time | Median | 95th percentile | Worst |
| --- | ---: | ---: | ---: |
| Listing after issuing the final request in a burst | 50.7 ms | 69.2 ms | 95.4 ms |
| Filtering the current 10,000-file list | 9.2 ms | 10.9 ms | 13.8 ms |
| Interval between callbacks on a 10 ms UI timer | 10.6 ms | 77.3 ms | 206.2 ms |

The timer includes synchronous test work such as issuing seven consecutive navigations and capturing rendered viewports. Its worst interval shows that sustained bursts can still delay the UI. These measurements describe one machine with local storage and warm filesystem caches. Other build and test processes overlapped part of the run. Sampled memory can miss short peaks.

## Problems found and coverage limits

The first stress run ended in a stack overflow inside recursive sibling painting. Thousands of obsolete breadcrumb widgets had accumulated before deferred cleanup. Each pane now reuses five controls. The harness processes deferred deletions. A separate construction-time event handler accessed a missing viewport and now waits for pane initialization. A follow-up 165-second run passed, but its hidden thumbnail pane had not populated its cache. The later runs require nonempty thumbnails. Small, nonconflicting local copies now use a cancellable Windows copy API with overwrite protection. Conflicts and larger operations still use Shell dialogs.

Full behavioral equivalence remains unproven. The app uses native Shell menus, Qt themes and different grouping ranges. External clipboard and drag targets, WinRAR, media codec combinations, disconnected network drives, cancellation during a large live transfer, native recycling on a drive that allows it, and actual installation and removal need separate verification. The test duration cannot rule out long-term leaks.

Run the suite with `powershell -ExecutionPolicy Bypass -File build-native.ps1 -Test -StressSeconds 120`. The detailed local outputs are `native-results.txt` and `out/performance.txt`.
