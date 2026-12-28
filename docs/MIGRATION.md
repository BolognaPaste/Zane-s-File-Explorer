# Bring your Tauri settings into the native explorer

[← Back to the project](../README.md)

Use this guide once if you ran the older Tauri app on this Windows account. [Build the native portable folder](../README.md#build-on-windows) before you begin. Run the commands in PowerShell from the repository root.

> [!WARNING]
> Reimporting replaces corresponding native settings, including folder tabs. Skip this guide if you have already migrated and customized the new app.

## Export and verify

The native app saves preferences under `HKCU\Software\ZanesExplorer\ZanesExplorer`. Migration reads the old app's WebView2 local storage from a temporary copy. The converter accepts only recognized explorer keys. The source remains intact. The exported JSON and the backup contain private folder paths. Keep them outside the repository.

For a new migration, close both apps first. The [one-time export helper](https://github.com/BolognaPaste/Zane-s-File-Explorer/blob/Rust/tools/export-settings.cjs) lives on the Rust branch and requires Node.js. The commands below fetch it into the ignored SDK folder without switching branches. The running explorer has no Node dependency. A new export refuses to overwrite an existing file.

```powershell
git fetch origin Rust
if ($LASTEXITCODE) { throw 'Could not fetch Rust' }
New-Item -ItemType Directory -Force .native-sdk | Out-Null
git show FETCH_HEAD:tools/export-settings.cjs | Set-Content -Encoding UTF8 .native-sdk/export-settings.cjs
if ($LASTEXITCODE) { throw 'Could not read the export helper' }
npm.cmd install --prefix .native-sdk/profile-reader --ignore-scripts --no-audit --no-fund classic-level@3.0.0
if ($LASTEXITCODE) { throw 'Could not install the profile reader' }
node .native-sdk/export-settings.cjs
if ($LASTEXITCODE) { throw 'Profile export failed' }
$profileFile = Join-Path $env:LOCALAPPDATA 'ZanesExplorer\legacy-profile.json'
$exe = (Resolve-Path out\ZanesExplorer\ZanesExplorer.exe).Path
foreach ($mode in '--import-legacy','--verify-legacy','--check-session') {
    $p = Start-Process $exe -ArgumentList "$mode `"$profileFile`"" -WindowStyle Hidden -Wait -PassThru
    if ($p.ExitCode) { throw "$mode failed with exit code $($p.ExitCode)" }
}
```

## Check the result

The importer saves the previous native keys in a timestamped INI file beside the JSON. Verification writes `import-report.txt` there. The session check opens the saved paths, checks active tabs and pane visibility, and exits. It expects a saved two-pane session with accessible folders. Subsequent changes to preferences and tabs can intentionally differ from the original export.
