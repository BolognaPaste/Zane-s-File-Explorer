use image::{DynamicImage, ImageFormat, ImageReader, Limits};
use lofty::{config::ParseOptions, file::TaggedFileExt, picture::PictureType, probe::Probe};
use std::{
    fs,
    io::Cursor,
    path::{Path, PathBuf},
};

// The first byte of each IPC reply selects the tile decoration. Any following
// bytes are a resized PNG. No media bytes or artwork are written back to disk.
const PHOTO: u8 = b'i';
const MUSIC: u8 = b'a';
const VIDEO: u8 = b'v';

fn kind(p: &Path) -> Option<u8> {
    match p.extension()?.to_str()?.to_ascii_lowercase().as_str() {
        "jpg" | "jpeg" | "jpe" | "png" | "gif" | "webp" | "bmp" | "avif" | "heic" | "heif"
        | "tif" | "tiff" | "ico" | "svg" | "raw" | "cr2" | "cr3" | "nef" | "arw" | "dng"
        | "psd" | "jxl" | "orf" | "rw2" | "raf" => Some(PHOTO),
        "mp3" | "aac" | "wav" | "wave" | "flac" | "ogg" | "oga" | "opus" | "m4a" | "m4b"
        | "alac" | "wma" | "aiff" | "aif" | "mid" | "midi" | "ape" | "wv" | "mpc" | "dsf"
        | "dff" | "ac3" | "dts" | "mp2" | "amr" | "caf" => Some(MUSIC),
        "mp4" | "m4v" | "mov" | "mkv" | "avi" | "wmv" | "webm" | "flv" | "mpeg" | "mpg" | "ogv"
        | "3gp" | "3g2" | "m2ts" | "mts" | "vob" | "divx" | "asf" | "mxf" | "m2v" | "rmvb"
        | "mpe" => Some(VIDEO),
        _ => None,
    }
}

fn decode(data: &[u8], side: u32) -> Option<DynamicImage> {
    if data.len() > 20 * 1024 * 1024 {
        return None;
    }
    let mut reader = ImageReader::new(Cursor::new(data))
        .with_guessed_format()
        .ok()?;
    let mut limits = Limits::default();
    limits.max_image_width = Some(12_000);
    limits.max_image_height = Some(12_000);
    limits.max_alloc = Some(96 * 1024 * 1024);
    reader.limits(limits);
    let img = reader.decode().ok()?;
    Some(img.thumbnail(side, side))
}
fn embedded(p: &Path, side: u32) -> Option<DynamicImage> {
    let track = Probe::open(p)
        .ok()?
        .options(ParseOptions::new().read_properties(false))
        .read()
        .ok()?;
    let pictures = || track.tags().iter().flat_map(|tag| tag.pictures());
    for front in [true, false] {
        for art in pictures()
            .filter(|a| (a.pic_type() == PictureType::CoverFront) == front)
            .take(3)
        {
            if let Some(img) = decode(art.data(), side) {
                return Some(img);
            }
        }
    }
    None
}

#[cfg(windows)]
fn shell_image(p: &Path, side: u32) -> Option<DynamicImage> {
    use windows::{
        core::HSTRING,
        Win32::{
            Foundation::SIZE,
            Graphics::Gdi::*,
            System::Com::{CoInitializeEx, CoUninitialize, COINIT_MULTITHREADED},
            UI::Shell::{
                IShellItemImageFactory, SHCreateItemFromParsingName, SIIGBF_THUMBNAILONLY,
            },
        },
    };
    struct Com;
    impl Drop for Com {
        fn drop(&mut self) {
            unsafe { CoUninitialize() }
        }
    }
    struct Bitmap(HBITMAP);
    impl Drop for Bitmap {
        fn drop(&mut self) {
            unsafe {
                let _ = DeleteObject(self.0.into());
            }
        }
    }
    // GetImage returns an owned GDI handle. Request only a thumbnail so a generic
    // application icon never masks the embedded-art and browser fallbacks.
    unsafe {
        CoInitializeEx(None, COINIT_MULTITHREADED).ok().ok()?;
        let _com = Com;
        let factory: IShellItemImageFactory =
            SHCreateItemFromParsingName(&HSTRING::from(p.as_os_str()), None).ok()?;
        let bitmap = Bitmap(
            factory
                .GetImage(
                    SIZE {
                        cx: side as i32,
                        cy: side as i32,
                    },
                    SIIGBF_THUMBNAILONLY,
                )
                .ok()?,
        );
        let mut bm = BITMAP::default();
        if GetObjectW(
            bitmap.0.into(),
            size_of::<BITMAP>() as i32,
            Some((&raw mut bm).cast()),
        ) == 0
        {
            return None;
        }
        let (w, h) = (bm.bmWidth, bm.bmHeight);
        if !(1..=2048).contains(&w) || !(1..=2048).contains(&h) {
            return None;
        }
        let mut info = BITMAPINFO::default();
        info.bmiHeader = BITMAPINFOHEADER {
            biSize: size_of::<BITMAPINFOHEADER>() as u32,
            biWidth: w,
            biHeight: -h,
            biPlanes: 1,
            biBitCount: 32,
            biCompression: BI_RGB.0,
            ..Default::default()
        };
        let mut bytes = vec![0u8; (w * h * 4) as usize];
        let dc = GetDC(None);
        if dc.is_invalid() {
            return None;
        }
        let lines = GetDIBits(
            dc,
            bitmap.0,
            0,
            h as u32,
            Some(bytes.as_mut_ptr().cast()),
            &raw mut info,
            DIB_RGB_COLORS,
        );
        ReleaseDC(None, dc);
        if lines != h {
            return None;
        }
        let opaque = !bytes.chunks_exact(4).any(|p| p[3] != 0);
        for pixel in bytes.chunks_exact_mut(4) {
            pixel.swap(0, 2);
            if opaque {
                pixel[3] = 255;
            }
        }
        Some(DynamicImage::ImageRgba8(image::RgbaImage::from_raw(
            w as u32, h as u32, bytes,
        )?))
    }
}
#[cfg(not(windows))]
fn shell_image(_: &Path, _: u32) -> Option<DynamicImage> {
    None
}

fn photo(p: &Path, side: u32) -> Option<DynamicImage> {
    shell_image(p, side).or_else(|| {
        if fs::metadata(p).ok()?.len() > 20 * 1024 * 1024 {
            return None;
        }
        decode(&fs::read(p).ok()?, side)
    })
}

fn cover_rank(p: &Path) -> u8 {
    let stem = p
        .file_stem()
        .unwrap_or_default()
        .to_string_lossy()
        .to_ascii_lowercase();
    match stem.as_str() {
        "cover" => 0,
        "folder" => 1,
        "front" => 2,
        "albumart" | "album" | "artwork" | "album art" => 3,
        _ if stem.starts_with("albumart") || stem.contains("front") || stem.ends_with("cover") => 4,
        _ if stem.contains("back") || stem.contains("disc") => 8,
        _ => 6,
    }
}

// Keep folder probes shallow, including on network volumes. Never follow child links.
fn candidates(dir: &Path, limit: usize) -> impl Iterator<Item = (PathBuf, u8)> {
    fs::read_dir(dir)
        .into_iter()
        .flatten()
        .take(limit)
        .filter_map(|entry| {
            let ent = entry.ok()?;
            let p = ent.path();
            let k = kind(&p)?;
            if !ent.file_type().ok()?.is_file() {
                return None;
            }
            Some((p, k))
        })
}
fn album(dir: &Path, side: u32) -> (u8, Option<DynamicImage>) {
    let mut entries: Vec<_> = candidates(dir, 512).collect();
    let has_audio = entries.iter().any(|(_, k)| *k == MUSIC);
    entries.sort_by_cached_key(|(p, k)| {
        let rank = match *k {
            PHOTO => cover_rank(p),
            MUSIC => 5,
            _ => 7,
        };
        (rank, p.file_name().unwrap_or_default().to_ascii_lowercase())
    });
    let mut tried = [0; 256];
    for (p, k) in &entries {
        let n = &mut tried[*k as usize];
        if *n >= 3 {
            continue;
        }
        *n += 1;
        let image = match *k {
            MUSIC => embedded(p, side).or_else(|| shell_image(p, side)),
            PHOTO => photo(p, side),
            _ => shell_image(p, side),
        };
        if image.is_some() {
            let cover = has_audio || (*k == PHOTO && cover_rank(p) < 5);
            return (if cover { MUSIC } else { *k }, image);
        }
    }
    (
        if has_audio {
            MUSIC
        } else {
            entries.first().map_or(0, |e| e.1)
        },
        None,
    )
}
fn track_cover(p: &Path, side: u32) -> Option<DynamicImage> {
    if let Some(img) = embedded(p, side) {
        return Some(img);
    }
    let mut covers: Vec<_> = candidates(p.parent()?, 512)
        .filter(|(path, k)| {
            *k == PHOTO && (cover_rank(path) < 5 || path.file_stem() == p.file_stem())
        })
        .collect();
    covers.sort_by_key(|(path, _)| {
        if path.file_stem() == p.file_stem() {
            0
        } else {
            cover_rank(path) + 1
        }
    });
    covers
        .iter()
        .take(3)
        .find_map(|(path, _)| photo(path, side))
        .or_else(|| shell_image(p, side))
}

fn render(p: &Path, side: u32) -> Vec<u8> {
    let (k, img) = if p.is_dir() {
        album(p, side)
    } else {
        match kind(p) {
            Some(PHOTO) => (PHOTO, photo(p, side)),
            Some(MUSIC) => (MUSIC, track_cover(p, side)),
            Some(VIDEO) => (VIDEO, shell_image(p, side)),
            _ => (0, None),
        }
    };
    let mut bytes = Cursor::new(vec![k]);
    bytes.set_position(1);
    if let Some(img) = img {
        if img.write_to(&mut bytes, ImageFormat::Png).is_err() {
            return vec![k];
        }
    }
    bytes.into_inner()
}

#[tauri::command]
pub async fn thumbnail(p: String, side: u32) -> tauri::ipc::Response {
    let data =
        tauri::async_runtime::spawn_blocking(move || render(Path::new(&p), side.clamp(48, 512)))
            .await
            .unwrap_or_default();
    tauri::ipc::Response::new(data)
}

// Sample only the first few direct children of an artist folder. This check
// never decodes media and runs separately from the initial directory listing.
#[tauri::command]
pub async fn media_folders(dirs: Vec<String>) -> bool {
    tauri::async_runtime::spawn_blocking(move || {
        let n = dirs.len().min(5);
        n > 0
            && dirs
                .iter()
                .take(n)
                .filter(|d| candidates(Path::new(d), 64).next().is_some())
                .count()
                * 2
                >= n
    })
    .await
    .unwrap_or(false)
}

#[cfg(test)]
mod tests {
    use super::*;
    struct Workspace(PathBuf);
    impl Workspace {
        fn new(name: &str) -> Self {
            let path = std::env::temp_dir().join(format!(
                "zfe-media-{name}-{}-{}",
                std::process::id(),
                std::time::SystemTime::now()
                    .duration_since(std::time::UNIX_EPOCH)
                    .unwrap()
                    .as_nanos()
            ));
            fs::create_dir(&path).unwrap();
            Self(path)
        }
    }
    impl Drop for Workspace {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }
    fn color_png(rgb: [u8; 3]) -> Vec<u8> {
        let image = image::RgbImage::from_pixel(180, 180, image::Rgb(rgb));
        let mut out = Cursor::new(Vec::new());
        image.write_to(&mut out, ImageFormat::Png).unwrap();
        out.into_inner()
    }
    #[test]
    fn album_uses_front_image_instead_of_back() {
        let work = Workspace::new("priorities");
        fs::write(work.0.join("back.png"), color_png([0, 0, 255])).unwrap();
        fs::write(work.0.join("FoLdEr.PNG"), color_png([255, 0, 0])).unwrap();
        let bytes = render(&work.0, 96);
        assert_eq!(bytes[0], MUSIC);
        let img = image::load_from_memory(&bytes[1..]).unwrap().to_rgb8();
        assert!(img.width() <= 96);
        assert!(img[(10, 10)][0] > 200 && img[(10, 10)][2] < 30);
        assert!(tauri::async_runtime::block_on(media_folders(vec![work
            .0
            .to_string_lossy()
            .into_owned()])));
    }
    #[test]
    fn embedded_flac_picture_works_for_track_and_folder() {
        let work = Workspace::new("tags");
        let path = work.0.join("sample.flac");
        // Container metadata only, no audio frames.
        let png = color_png([18, 134, 215]);
        let mut data = b"fLaC\x00\x00\x00\x22".to_vec();
        let mut stream = [0u8; 34];
        stream[..4].copy_from_slice(&[0x10, 0, 0x10, 0]);
        stream[10..14].copy_from_slice(&[0x0a, 0xc4, 0x42, 0xf0]);
        data.extend(stream);
        let mut pic = vec![];
        pic.extend(3u32.to_be_bytes());
        pic.extend(9u32.to_be_bytes());
        pic.extend(b"image/png");
        for v in [0, 180, 180, 24, 0, png.len() as u32] {
            pic.extend(v.to_be_bytes())
        }
        pic.extend(png);
        data.push(0x86);
        data.extend(&(pic.len() as u32).to_be_bytes()[1..]);
        data.extend(pic);
        fs::write(&path, data).unwrap();
        assert_eq!(embedded(&path, 96).unwrap().width(), 96);
        for p in [&path, &work.0] {
            let bytes = render(p, 64);
            assert_eq!(bytes[0], MUSIC);
            assert_eq!(image::load_from_memory(&bytes[1..]).unwrap().width(), 64);
        }
    }
    #[test]
    fn bad_media_and_empty_folders_keep_fallbacks() {
        let work = Workspace::new("empty");
        assert_eq!(render(&work.0, 64), vec![0]);
        assert_eq!(kind(Path::new("clip.MKV")), Some(VIDEO));
        assert!(decode(b"invalid", 160).is_none());
        assert_eq!(render(&work.0.join("missing.mp3"), 64), vec![MUSIC]);
    }
}
