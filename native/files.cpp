#include "files.h"
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <wrl/client.h>
Pools* pools = nullptr;
static LPCWSTR wide(const QString& s) {
    return reinterpret_cast<LPCWSTR>(s.utf16());
}
static QString apiPath(const QString& path) {
    auto p = native(path);
    if (p.startsWith("\\\\?\\"))
        return p;
    return p.startsWith("\\\\") ? "\\\\?\\UNC\\" + p.mid(2) : "\\\\?\\" + p;
}
QString expandedPath(QString path) {
    path = path.trimmed();
    if (path.startsWith('"') && path.endsWith('"'))
        path = path.mid(1, path.size() - 2);
    if (path.startsWith('~'))
        path.replace(0, 1, QDir::homePath());
    wchar_t buf[32768];
    auto n = ExpandEnvironmentStringsW(wide(path), buf, 32768);
    return clean(n && n <= 32768 ? QString::fromWCharArray(buf) : path);
}
QString Item::kind() const {
    if (dir())
        return "folder";
    static const QHash<QString, QString> kinds = [] {
        QHash<QString, QString> out;
        auto add = [&](QString kind, QString exts) {
            for (auto& x : exts.split(' '))
                out.insert(x, kind);
        };
        add("picture",
            "jpg jpeg jpe png gif webp bmp avif heic heif tiff tif ico svg raw dng cr2 nef arw jxl jfif");
        add("video", "mp4 m4v avi mov webm mkv flv wmv mpg mpeg mts m2ts ts 3gp ogv");
        add("music", "mp3 flac m4a wav ogg opus wma aac aiff alac ape mid mka oga");
        add("document", "pdf doc docx xls xlsx ppt pptx odt txt rtf md csv");
        add("archive", "zip rar 7z tar gz bz2 xz");
        return out;
    }();
    return kinds.value(ext, "file");
}
QString Item::flags() const {
    QString s;
    if (attr & 1)
        s += 'R';
    if (hidden())
        s += 'H';
    if (attr & 4)
        s += 'S';
    if (attr & 32)
        s += 'A';
    if (link())
        s += 'L';
    return s;
}
static bool media(const Item& i) {
    auto k = i.kind();
    return k == "picture" || k == "video" || k == "music";
}
template <typename F> static DWORD enumerate(QString path, F callback) {
    WIN32_FIND_DATAW d{};
    HANDLE h = FindFirstFileExW(wide(apiPath(join(path, "*"))), FindExInfoBasic, &d, FindExSearchNameMatch,
                                nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) {
        auto code = GetLastError();
        return code == ERROR_FILE_NOT_FOUND ? 0 : code;
    }
    struct Guard {
        HANDLE h;
        ~Guard() { FindClose(h); }
    } guard{h};
    do {
        QString name = QString::fromWCharArray(d.cFileName);
        if (name == "." || name == "..")
            continue;
        Item i;
        i.name = name;
        i.path = join(path, name);
        i.attr = d.dwFileAttributes;
        int dot = int(name.lastIndexOf('.'));
        if (!i.dir() && dot > 0)
            i.ext = name.mid(dot + 1).toLower();
        i.size = (qint64(d.nFileSizeHigh) << 32) | d.nFileSizeLow;
        auto& ft = d.ftLastWriteTime;
        i.time = ((qint64(ft.dwHighDateTime) << 32) | ft.dwLowDateTime) / 10000 - 11644473600000LL;
        auto& ct = d.ftCreationTime;
        i.created = ((qint64(ct.dwHighDateTime) << 32) | ct.dwLowDateTime) / 10000 - 11644473600000LL;
        if (!callback(i))
            return 0;
    } while (FindNextFileW(h, &d));
    DWORD err = GetLastError();
    return err == ERROR_NO_MORE_FILES ? 0 : err;
}
using Predicate = std::function<bool(const Item&)>;
static Predicate filter(QString text) {
    QList<Predicate> terms;
    for (auto word : QProcess::splitCommand(text.toLower())) {
        bool neg = word.startsWith('-');
        if (neg)
            word.remove(0, 1);
        QString key = word.contains(':') ? word.section(':', 0, 0) : "",
                val = key.isEmpty() ? word : word.mid(key.size() + 1);
        Predicate test;
        if (key == "kind" || key == "type") {
            if (val == "audio")
                val = "music";
            if (val == "image")
                val = "picture";
            auto options = val.replace('|', ',').split(',');
            test = [options](auto& i) {
                return (options.contains("file") && !i.dir()) || options.contains(i.kind());
            };
        } else if (key == "ext") {
            auto list = val.replace('|', ',').remove('.').split(',');
            test = [list](auto& i) { return list.contains(i.ext); };
        } else if (key == "modified") {
            auto limit = QDateTime::currentDateTime().addDays(-val.remove('d').toInt()).toMSecsSinceEpoch();
            test = [limit](auto& i) { return i.time >= limit; };
        } else if (key == "size" && val.contains("..")) {
            auto limits = val.split("..");
            auto range = filter("size:>=" + limits.first() + " size:<=" + limits.last());
            test = range;
        } else if (key == "size") {
            auto match = QRegularExpression("^([<>]=?|=)?([0-9.]+)([kmgt]?)b?$").match(val);
            auto op = match.captured(1);
            double n =
                match.captured(2).toDouble() *
                std::pow(decimalUnits.load() ? 1000. : 1024.,
                         match.captured(3).isEmpty() ? 0 : QString("kmgt").indexOf(match.captured(3)) + 1);
            test = [n, op](auto& i) {
                return !i.dir() && (op == ">"    ? i.size > n
                                    : op == "<"  ? i.size < n
                                    : op == ">=" ? i.size >= n
                                    : op == "<=" ? i.size <= n
                                                 : i.size == n);
            };
        } else if (val.contains('*') || val.contains('?')) {
            auto re = QRegularExpression::fromWildcard(val);
            test = [re](auto& i) { return re.match(i.name).hasMatch(); };
        } else
            test = [val](auto& i) { return i.name.contains(val, Qt::CaseInsensitive); };
        terms.append([test, neg](auto& i) { return test(i) != neg; });
    }
    return
        [terms](auto& i) { return std::all_of(terms.begin(), terms.end(), [&](auto& f) { return f(i); }); };
}
Listing filterListing(const Listing& all, QString query, Stop stop) {
    if (query.isEmpty())
        return all;
    Listing result;
    result.grid = all.grid;
    result.free = all.free;
    result.total = all.total;
    result.hidden = all.hidden;
    auto matches = filter(query);
    for (auto& i : all.items) {
        if (*stop)
            return {};
        if (!matches(i))
            continue;
        result.items.append(i);
        if (i.dir())
            ++result.folders;
        else {
            ++result.files;
            result.size += i.size;
        }
    }
    return result;
}
Listing scanFolder(Spec s, Stop stop) {
    Listing r;
    auto match = filter(s.query);
    QStringList todo{s.path};
    auto less = [&](const Item& a, const Item& b) {
        if ((s.foldersFirst || s.group) && a.dir() != b.dir())
            return a.dir();
        auto cmp = [&](int field) -> int {
            switch (field) {
            case 1:
                return (a.size > b.size) - (a.size < b.size);
            case 2:
                return a.ext.compare(b.ext);
            case 3:
                return (a.time > b.time) - (a.time < b.time);
            case 4:
                return a.flags().compare(b.flags());
            case 6:
                return (a.created > b.created) - (a.created < b.created);
            case 7:
                return a.ext.compare(b.ext);
            case 5:
                return a.path.compare(b.path, Qt::CaseInsensitive);
            default:
                return StrCmpLogicalW(wide(a.name), wide(b.name));
            }
        };
        int c = s.group ? cmp(s.group == 4 ? 0 : s.group) : 0;
        if (!c)
            c = cmp(s.sort);
        if (!c)
            c = cmp(0);
        return s.desc ? c > 0 : c < 0;
    };
    int playable = 0;
    std::function<void(QString, int)> read = [&](QString path, int depth) {
        if (*stop || depth > 64)
            return;
        QList<Item> local;
        DWORD error = enumerate(path, [&](Item& i) {
            if (*stop || r.limited)
                return false;
            if (i.hidden() && !s.hidden) {
                ++r.hidden;
                return true;
            }
            if (i.dir() && s.recursive && !i.link())
                todo.append(i.path);
            if (depth && !i.dir())
                return true;
            if (!depth && !match(i))
                return true;
            i.depth = depth;
            if (!depth) {
                if (i.dir())
                    ++r.folders;
                else {
                    ++r.files;
                    r.size += i.size;
                    if (media(i))
                        ++playable;
                }
            }
            if (s.recursive) {
                r.items.append(i);
                if (r.items.size() >= 5000)
                    r.limited = true;
            } else
                local.append(i);
            return true;
        });
        if (error) {
            if (path == s.path)
                r.error = QString::fromStdString(std::system_category().message(error));
            else
                ++r.skipped;
        }
        if (s.recursive || *stop)
            return;
        std::sort(local.begin(), local.end(), less);
        if (s.expanded.isEmpty()) {
            r.items = std::move(local);
            return;
        }
        for (auto& i : local) {
            if (*stop)
                return;
            r.items.append(i);
            if (i.dir() && !i.link() && s.expanded.contains(i.path))
                read(i.path, depth + 1);
        }
    };
    while (!todo.isEmpty() && !*stop && !r.limited)
        read(todo.takeLast(), 0);
    if (*stop)
        return {};
    if (s.recursive)
        std::sort(r.items.begin(), r.items.end(), less);
    if (s.group) {
        auto groupTitle = [&](const Item& item) -> QString {
            if (item.dir())
                return "Folders";
            if (s.group == 2)
                return item.type();
            if (s.group == 3)
                return QDateTime::fromMSecsSinceEpoch(item.time).date().toString("MMMM yyyy");
            if (s.group == 4) {
                QChar ch = item.name.front();
                return ch.isNumber()   ? QString("0–9")
                       : ch.isLetter() ? QString(ch.toUpper())
                                       : QString("Other");
            }
            if (!item.size)
                return "Empty";
            if (item.size < 1024 * 1024)
                return "Under 1 MB";
            if (item.size < 100 * 1024 * 1024)
                return "1–100 MB";
            return "100 MB and larger";
        };
        QList<Item> grouped;
        grouped.reserve(r.items.size());
        QString current;
        for (auto& entry : r.items) {
            if (!entry.depth) {
                auto name = groupTitle(entry);
                if (name != current) {
                    current = name;
                    Item title;
                    title.depth = -1;
                    title.name = current;
                    grouped.append(std::move(title));
                }
            }
            grouped.append(std::move(entry));
        }
        r.items = std::move(grouped);
    }
    r.grid = s.view >= 2;
    if (!s.view && !s.recursive) {
        r.grid = (playable && playable * 2 >= r.files) ||
                 QStringList{"pictures", "music", "videos"}.contains(base(s.path).toLower());
        if (!r.grid && r.folders && r.files < 3) {
            int sampled = 0, hits = 0;
            for (auto& i : std::as_const(r.items)) {
                if (!i.dir() || i.depth || i.link() || i.attr & 0x1000)
                    continue;
                int count = 0;
                enumerate(i.path, [&](Item& child) {
                    if (media(child)) {
                        ++hits;
                        return false;
                    }
                    return ++count < 64 && !*stop;
                });
                if (++sampled == 5 || *stop)
                    break;
            }
            r.grid = hits && hits * 2 >= sampled;
        }
    }
    ULARGE_INTEGER avail{}, total{};
    if (GetDiskFreeSpaceExW(wide(native(s.path)), &avail, &total, nullptr)) {
        r.free = avail.QuadPart;
        r.total = total.QuadPart;
    }
    return r;
}
static QImage shellImage(QString path, int side) {
    Microsoft::WRL::ComPtr<IShellItemImageFactory> factory;
    if (FAILED(SHCreateItemFromParsingName(wide(native(path)), nullptr, IID_PPV_ARGS(&factory))))
        return {};
    HBITMAP bitmap = nullptr;
    if (FAILED(factory->GetImage({side, side}, SIIGBF_THUMBNAILONLY, &bitmap)) || !bitmap)
        return {};
    auto image = QImage::fromHBITMAP(bitmap);
    DeleteObject(bitmap);
    return image;
}
QImage thumbnail(const Item& item, int side) {
    if (item.attr & 0x1000)
        return {};
    struct Apartment {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        ~Apartment() {
            if (SUCCEEDED(hr))
                CoUninitialize();
        }
    } apartment;
    auto load = [&](const Item& i) {
        if (i.kind() == "picture") {
            QImageReader reader(i.path);
            reader.setAutoTransform(true);
            auto sz = reader.size();
            if (sz.isValid() && (sz.width() > side || sz.height() > side))
                reader.setScaledSize(sz.scaled(side, side, Qt::KeepAspectRatio));
            auto image = reader.read();
            if (!image.isNull())
                return image;
        }
        return shellImage(i.path, side);
    };
    if (item.dir() && !item.link()) {
        QList<Item> art, tracks;
        int count = 0;
        enumerate(item.path, [&](Item& i) {
            if (!i.dir() && !(i.attr & 0x1000)) {
                if (i.kind() == "picture") {
                    if (QStringList{"cover", "folder", "front", "album", "albumart"}.contains(
                            i.name.section('.', 0, 0).toLower()))
                        art.prepend(i);
                    else if (art.size() < 3)
                        art.append(i);
                } else if (media(i) && tracks.size() < 3)
                    tracks.append(i);
            }
            return ++count < 512;
        });
        for (auto& i : art.mid(0, 3) + tracks) {
            auto image = load(i);
            if (!image.isNull())
                return image;
        }
    }
    return load(item);
}
QString digest(QString path, Stop stop) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    QByteArray buf(256 * 1024, Qt::Uninitialized);
    while (!*stop) {
        auto n = f.read(buf.data(), buf.size());
        if (n < 0)
            return {};
        if (!n)
            return hash.result().toHex();
        hash.addData(QByteArrayView(buf.constData(), n));
    }
    return {};
}
template <typename F> static void walk(QString path, Stop stop, F fn) {
    QStringList dirs{path};
    while (!dirs.isEmpty() && !*stop)
        enumerate(dirs.takeLast(), [&](Item& i) {
            if (!i.link()) {
                if (i.dir())
                    dirs.append(i.path);
                fn(i);
            }
            return !*stop;
        });
}
QStringList duplicates(QString path, Stop stop) {
    QHash<qint64, QStringList> sizes;
    walk(path, stop, [&](Item& i) {
        if (!i.dir())
            sizes[i.size].append(i.path);
    });
    QStringList result;
    for (auto& paths : sizes) {
        if (*stop)
            break;
        if (paths.size() < 2)
            continue;
        QHash<QString, QStringList> groups;
        for (auto& p : paths) {
            if (*stop)
                break;
            auto key = digest(p, stop);
            if (!key.isEmpty())
                groups[key].append(p);
        }
        for (auto& g : groups)
            if (g.size() > 1) {
                if (!result.isEmpty())
                    result.append(QString());
                result += g;
            }
    }
    return result;
}
qint64 folderSize(QString path, Stop stop) {
    qint64 n = 0;
    walk(path, stop, [&](Item& i) {
        if (!i.dir())
            n += i.size;
    });
    return n;
}
QString folderStats(QString path, Stop stop) {
    qint64 size = 0;
    int files = 0, dirs = 0;
    walk(path, stop, [&](Item& i) {
        if (i.dir())
            ++dirs;
        else {
            ++files;
            size += i.size;
        }
    });
    return QString("%1 files, %2 folders, %3").arg(files).arg(dirs).arg(bytes(size));
}
QString photoDetails(QString path) {
    Microsoft::WRL::ComPtr<IPropertyStore> store;
    struct Apartment {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        ~Apartment() {
            if (SUCCEEDED(hr))
                CoUninitialize();
        }
    } apartment;
    QStringList out;
    if (SUCCEEDED(SHGetPropertyStoreFromParsingName(wide(native(path)), nullptr, GPS_DEFAULT,
                                                    IID_PPV_ARGS(&store)))) {
        for (QString name : QStringList{"Image.Dimensions", "Photo.DateTaken", "Photo.CameraManufacturer",
                                        "Photo.CameraModel", "Photo.FNumber", "Photo.ExposureTime",
                                        "Photo.ISOSpeed", "Photo.FocalLength", "Photo.Flash"}) {
            PROPERTYKEY key{};
            PROPVARIANT v{};
            PWSTR txt = nullptr;
            if (SUCCEEDED(PSGetPropertyKeyFromName(wide("System." + name), &key)) &&
                SUCCEEDED(store->GetValue(key, &v)) && v.vt != VT_EMPTY &&
                SUCCEEDED(PSFormatForDisplayAlloc(key, v, PDFF_DEFAULT, &txt))) {
                out.append(name.section('.', -1) + "  " + QString::fromWCharArray(txt));
                CoTaskMemFree(txt);
            }
            PropVariantClear(&v);
        }
    }
    store.Reset();
    return out.join('\n');
}
