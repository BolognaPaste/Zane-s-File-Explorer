use super::*;
use sha2::{Digest, Sha256};

// Only read the start of JPEGs for hover EXIF. The image element supplies dimensions.
#[tauri::command]
pub async fn photo_header(p: String) -> R<Vec<u8>> {
    tauri::async_runtime::spawn_blocking(move || {
        let mut data = Vec::new();
        fs::File::open(p)
            .map_err(e)?
            .take(128 * 1024)
            .read_to_end(&mut data)
            .map_err(e)?;
        if !data.starts_with(&[0xff, 0xd8]) {
            data.clear();
        }
        Ok(data)
    })
    .await
    .map_err(e)?
}

#[tauri::command]
pub async fn new_window(dir: String) -> R<()> {
    Command::new(std::env::current_exe().map_err(e)?)
        .args(["--folder", &dir])
        .spawn()
        .map(|_| ())
        .map_err(e)
}

// Publish a real Windows file drop so Explorer can consume the same selection.
#[tauri::command]
pub async fn files_clip(items: Vec<String>, cut: bool) -> R<()> {
    #[cfg(windows)]
    {
        use clipboard_win::{raw, register_format, Clipboard};
        let _guard = Clipboard::new_attempts(10).map_err(e)?;
        let format =
            register_format("Preferred DropEffect").ok_or("Clipboard format unavailable")?;
        if items.is_empty() {
            return Err("No files selected".into());
        }
        // clipboard-win's set_file_list appends formats without clearing the old owner.
        raw::empty().map_err(e)?;
        raw::set_file_list(&items).map_err(e)?;
        raw::set_without_clear(format.get(), &if cut { 2u32 } else { 1u32 }.to_le_bytes())
            .map_err(e)
    }
    #[cfg(not(windows))]
    arboard::Clipboard::new()
        .and_then(|mut c| c.set().file_list(&items))
        .map_err(e)
}

#[tauri::command]
pub async fn files_read(clear: Option<Vec<String>>) -> R<Value> {
    #[cfg(windows)]
    {
        use clipboard_win::{formats, is_format_avail, raw, register_format, Clipboard};
        if !is_format_avail(formats::CF_HDROP) {
            return Ok(Value::Null);
        }
        let _guard = Clipboard::new_attempts(10).map_err(e)?;
        let mut paths = Vec::new();
        raw::get_file_list(&mut paths).map_err(e)?;
        let mut data = Vec::new();
        if let Some(id) = register_format("Preferred DropEffect") {
            let _ = raw::get_vec(id.get(), &mut data);
        }
        let cut = data.get(..4) == Some(&2u32.to_le_bytes()[..]);
        if cut && clear.as_ref() == Some(&paths) {
            raw::empty().map_err(e)?;
            return Ok(Value::Null);
        }
        Ok(json!({"p":paths,"cut":cut}))
    }
    #[cfg(not(windows))]
    {
        let paths = arboard::Clipboard::new()
            .and_then(|mut c| c.get().file_list())
            .map_err(e)?;
        Ok(json!({"p":paths,"cut":false}))
    }
}

// Plain terms are substrings. Wildcards match an entire name, including Unicode.
pub fn matches_name(name: &str, term: &str) -> bool {
    if !term.contains(['*', '?']) {
        return name.contains(term);
    }
    let (mut s, mut t) = (name, term);
    let mut star = None;
    while !s.is_empty() {
        if let Some(rest) = t.strip_prefix('*') {
            t = rest;
            star = Some((s, t));
        } else if t.starts_with('?') || t.chars().next() == s.chars().next() {
            s = &s[s.chars().next().unwrap().len_utf8()..];
            t = &t[t.chars().next().unwrap().len_utf8()..];
        } else if let Some((tail, pattern)) = star {
            if tail.is_empty() {
                return false;
            }
            s = &tail[tail.chars().next().unwrap().len_utf8()..];
            t = pattern;
            star = Some((s, t));
        } else {
            return false;
        }
    }
    t.trim_matches('*').is_empty()
}

#[tauri::command]
pub fn stop_search(slot: u64) {
    search_slot(slot).fetch_add(1, Ordering::SeqCst);
}

fn digest(p: &Path, tok: &AtomicU64, my: u64) -> R<String> {
    let mut f = fs::File::open(p).map_err(e)?;
    let mut hash = Sha256::new();
    let mut buf = vec![0; 256 * 1024];
    loop {
        if tok.load(Ordering::Relaxed) != my {
            return Err("cancelled".into());
        }
        let n = f.read(&mut buf).map_err(e)?;
        if n == 0 {
            break;
        }
        hash.update(&buf[..n]);
    }
    Ok(format!("{:x}", hash.finalize()))
}

#[tauri::command]
pub async fn checksum(p: String) -> R<String> {
    tauri::async_runtime::spawn_blocking(move || digest(Path::new(&p), &AtomicU64::new(0), 0))
        .await
        .map_err(e)?
}

#[tauri::command]
pub async fn duplicates(dir: String, hidden: bool, slot: u64) -> R<Value> {
    let tok = search_slot(slot);
    let my = tok.fetch_add(1, Ordering::SeqCst) + 1;
    tauri::async_runtime::spawn_blocking(move || find_duplicates(Path::new(&dir), hidden, &tok, my))
        .await
        .map_err(e)?
}

fn find_duplicates(root: &Path, hidden: bool, tok: &AtomicU64, my: u64) -> R<Value> {
    let mut sizes: HashMap<u64, Vec<PathBuf>> = HashMap::new();
    let mut stack = vec![root.to_owned()];
    let mut skipped = 0;
    while let Some(dir) = stack.pop() {
        let Ok(entries) = fs::read_dir(&dir) else {
            skipped += 1;
            continue;
        };
        for item in entries {
            if tok.load(Ordering::Relaxed) != my {
                return Err("cancelled".into());
            }
            let Ok(ent) = item else {
                skipped += 1;
                continue;
            };
            let Ok(md) = ent.metadata() else {
                skipped += 1;
                continue;
            };
            if md.is_symlink()
                || (!hidden
                    && (is_hidden(&md) || ent.file_name().to_string_lossy().starts_with('.')))
            {
                continue;
            }
            #[cfg(windows)]
            if std::os::windows::fs::MetadataExt::file_attributes(&md) & 0x400 != 0 {
                continue;
            }
            if md.is_dir() {
                stack.push(ent.path())
            } else if md.is_file() {
                sizes.entry(md.len()).or_default().push(ent.path())
            }
        }
    }
    let mut groups = vec![];
    for (size, paths) in sizes {
        if paths.len() < 2 {
            continue;
        }
        let mut hashes: HashMap<String, Vec<PathBuf>> = HashMap::new();
        for p in paths {
            match digest(&p, tok, my) {
                Ok(hash) => hashes.entry(hash).or_default().push(p),
                Err(x) if x == "cancelled" => return Err(x),
                Err(_) => skipped += 1,
            }
        }
        for mut files in hashes.into_values().filter(|v| v.len() > 1) {
            files.sort();
            groups.push((size, files))
        }
    }
    groups.sort_by(|a, b| b.0.cmp(&a.0).then(a.1.cmp(&b.1)));
    Ok(json!({"groups":groups,"skipped":skipped}))
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn unicode_masks() {
        assert!(matches_name("résumé.pdf", "r?*é.*"));
        assert!(matches_name("hello.txt", "ell"));
        assert!(!matches_name("hello.txt", "*.tx"));
        assert!(!matches_name("é", "??"));
    }
    #[test]
    fn duplicates_require_content_and_can_cancel() {
        let dir = std::env::temp_dir().join(format!(
            "zane-dups-{}-{}",
            std::process::id(),
            SystemTime::now()
                .duration_since(UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        fs::create_dir(&dir).unwrap();
        fs::create_dir(dir.join("child")).unwrap();
        for (name, data) in [
            ("a", "one"),
            ("b", "two"),
            ("child/c", "one"),
            (".hidden", "one"),
        ] {
            fs::write(dir.join(name), data).unwrap();
        }
        let token = AtomicU64::new(1);
        let result = find_duplicates(&dir, false, &token, 1).unwrap();
        assert_eq!(
            result["groups"],
            json!([[3, [dir.join("a"), dir.join("child").join("c")]]])
        );
        assert_eq!(
            find_duplicates(&dir, false, &token, 0).unwrap_err(),
            "cancelled"
        );
        fs::remove_dir_all(dir).unwrap();
    }
}
