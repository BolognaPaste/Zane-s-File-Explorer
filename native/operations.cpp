#include "operations.h"
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wrl/client.h>
#include <wrl/implements.h>
using Microsoft::WRL::ComPtr;
static LPCWSTR wide(const QString& s) {
    return reinterpret_cast<LPCWSTR>(s.utf16());
}
static QString shellPath(IShellItem* item) {
    PWSTR name = nullptr;
    if (!item || FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &name)))
        return {};
    QString p = clean(QString::fromWCharArray(name));
    CoTaskMemFree(name);
    return p;
}
bool safeDestination(QString from, QString to) {
    QFileInfo source(from);
    if (!source.isDir())
        return true;
    QString root = source.canonicalFilePath(),
            parent = QFileInfo(QFileInfo(to).absolutePath()).canonicalFilePath();
    if (root.isEmpty() || parent.isEmpty())
        return false;
    return !join(parent, "").startsWith(join(root, ""), Qt::CaseInsensitive);
}
static qint64 stamp(QString path) {
    return QFileInfo(path).lastModified().toMSecsSinceEpoch();
}
class Sink final
    : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
                                          IFileOperationProgressSink> {
  public:
    Stop stop;
    Result result;
    bool recycle = false;
    QHash<QString, bool> existed;
    QSet<QString> restoring;
    HRESULT check() { return *stop ? HRESULT_FROM_WIN32(ERROR_CANCELLED) : S_OK; }
    HRESULT record(IShellItem* src, IShellItem* dest, HRESULT hr, Action kind) {
        if (FAILED(hr)) {
            if (result.error.isEmpty())
                result.error = QString("Operation failed for %1 (0x%2)")
                                   .arg(native(shellPath(src)))
                                   .arg(uint(hr), 8, 16, QChar('0'));
            return S_OK;
        }
        auto p = shellPath(src), target = shellPath(dest);
        if (p.isEmpty() || target.isEmpty())
            return S_OK;
        ++result.completed;
        if (kind == Action::Copy) {
            if (!existed.value(target.toLower()))
                result.inverse.prepend({Action::Recycle, target, {}, {}, stamp(target)});
        } else if (restoring.contains(p.toLower()))
            result.inverse.prepend({Action::Recycle, target, {}, {}, stamp(target)});
        else if (!existed.value(target.toLower()))
            result.inverse.prepend({kind, target, p, {}, stamp(target)});
        return S_OK;
    }
    STDMETHOD(StartOperations)() override { return check(); }
    STDMETHOD(FinishOperations)(HRESULT) override { return S_OK; }
    STDMETHOD(PreRenameItem)(DWORD, IShellItem*, LPCWSTR) override { return check(); }
    STDMETHOD(PostRenameItem)(DWORD, IShellItem* s, LPCWSTR, HRESULT hr, IShellItem* d) override {
        return record(s, d, hr, Action::Rename);
    }
    STDMETHOD(PreMoveItem)(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return check(); }
    STDMETHOD(PostMoveItem)(DWORD, IShellItem* s, IShellItem*, LPCWSTR, HRESULT hr, IShellItem* d) override {
        return record(s, d, hr, Action::Move);
    }
    STDMETHOD(PreCopyItem)(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return check(); }
    STDMETHOD(PostCopyItem)(DWORD, IShellItem* s, IShellItem*, LPCWSTR, HRESULT hr, IShellItem* d) override {
        return record(s, d, hr, Action::Copy);
    }
    STDMETHOD(PreDeleteItem)(DWORD flags, IShellItem*) override {
        if (recycle && !(flags & TSF_DELETE_RECYCLE_IF_POSSIBLE)) {
            result.recycleUnavailable = true;
            result.error = "Windows cannot recycle this item. No permanent deletion was requested.";
            return E_ABORT;
        }
        return check();
    }
    STDMETHOD(PostDeleteItem)(DWORD, IShellItem* s, HRESULT hr, IShellItem* d) override {
        if (FAILED(hr)) {
            if (result.error.isEmpty())
                result.error = "Could not delete " + native(shellPath(s));
            return S_OK;
        }
        if (hr != S_OK && !d)
            return S_OK;
        ++result.completed;
        PIDLIST_ABSOLUTE id = nullptr;
        if (d && SUCCEEDED(SHGetIDListFromObject(d, &id))) {
            result.inverse.prepend({Action::Restore, shellPath(d), shellPath(s),
                                    QByteArray(reinterpret_cast<const char*>(id), ILGetSize(id))});
            CoTaskMemFree(id);
        }
        return S_OK;
    }
    STDMETHOD(PreNewItem)(DWORD, IShellItem*, LPCWSTR) override { return check(); }
    STDMETHOD(PostNewItem)(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) override {
        return S_OK;
    }
    STDMETHOD(UpdateProgress)(UINT, UINT) override { return check(); }
    STDMETHOD(ResetTimer)() override { return S_OK; }
    STDMETHOD(PauseTimer)() override { return S_OK; }
    STDMETHOD(ResumeTimer)() override { return S_OK; }
};
Batch recoveryMoves(Batch batch, QString root) {
    auto folder = join(root, QDateTime::currentDateTime().toString("yyyy-MM-dd HH-mm-ss ") +
                                 QUuid::createUuid().toString(QUuid::Id128).left(10));
    for (auto& a : batch) {
        if (a.kind != Action::Recycle || a.from.startsWith(join(root, ""), Qt::CaseInsensitive) ||
            a.from.left(3).compare(root.left(3), Qt::CaseInsensitive) != 0)
            return {};
        a.kind = Action::Move;
        a.to = join(folder, base(a.from));
    }
    if (!QDir().mkpath(folder))
        return {};
    return batch;
}
Result perform(Batch batch, Stop stop, WId owner) {
    if (batch.isEmpty() || *stop)
        return {};
    // A single short, non-conflicting local copy needs no Shell progress window.
    // Never overwrite, even if the destination appears after the existence check.
    const auto& one = batch.constFirst();
    if (batch.size() == 1 && one.kind == Action::Copy && one.stamp < 0 && !one.from.startsWith("//") &&
        !one.to.startsWith("//") && !QFileInfo::exists(one.to)) {
        WIN32_FILE_ATTRIBUTE_DATA attrs{};
        if (GetFileAttributesExW(wide(native(one.from)), GetFileExInfoStandard, &attrs) &&
            !(attrs.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT |
                                        FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_ENCRYPTED)) &&
            attrs.nFileSizeHigh == 0 && attrs.nFileSizeLow <= 16 * 1024 * 1024) {
            auto progress = [](LARGE_INTEGER, LARGE_INTEGER, LARGE_INTEGER, LARGE_INTEGER, DWORD, DWORD,
                               HANDLE, HANDLE, LPVOID state) -> DWORD {
                return static_cast<std::atomic_bool*>(state)->load() ? PROGRESS_CANCEL : PROGRESS_CONTINUE;
            };
            if (CopyFileExW(wide(native(one.from)), wide(native(one.to)), progress, stop.get(), nullptr,
                            COPY_FILE_FAIL_IF_EXISTS))
                return {{{Action::Recycle, one.to, {}, {}, stamp(one.to)}}, {}, 1};
            auto error = GetLastError();
            if (*stop)
                return {{}, "Copy canceled."};
            if (error != ERROR_FILE_EXISTS && error != ERROR_ALREADY_EXISTS)
                return {{}, "Could not copy " + native(one.from) + " (" + QString::number(error) + ")"};
        }
    }
    struct Apartment {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        ~Apartment() {
            if (SUCCEEDED(hr))
                CoUninitialize();
        }
    } apartment;
    ComPtr<IFileOperation> op;
    if (FAILED(CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&op))))
        return {{}, "Could not initialize Windows file operations"};
    auto sink = Microsoft::WRL::Make<Sink>();
    sink->stop = stop;
    op->SetOwnerWindow(reinterpret_cast<HWND>(owner));
    DWORD flags = FOF_NOCONFIRMMKDIR | FOFX_EARLYFAILURE | FOFX_NOCOPYHOOKS;
    sink->recycle = batch.first().kind == Action::Recycle;
    if (sink->recycle)
        flags |= FOFX_RECYCLEONDELETE | FOF_ALLOWUNDO | FOF_WANTNUKEWARNING;
    if (batch.first().kind == Action::Copy &&
        batch.first().from.compare(batch.first().to, Qt::CaseInsensitive) == 0)
        flags |= FOF_RENAMEONCOLLISION;
    // A zero owner is reserved for isolated temporary-folder tests.
    if (!owner)
        flags |= FOF_NO_UI;
    if (FAILED(op->SetOperationFlags(flags)))
        return {{}, "Could not configure Windows file operations"};
    for (auto& a : batch) {
        if (*stop)
            return {};
        if (a.stamp >= 0 && stamp(a.from) != a.stamp)
            return {{}, "Item changed since the operation. Undo stopped for " + native(a.from)};
        ComPtr<IShellItem> source, folder;
        auto hr = a.kind == Action::Restore
                      ? SHCreateItemFromIDList(reinterpret_cast<PCIDLIST_ABSOLUTE>(a.pidl.constData()),
                                               IID_PPV_ARGS(&source))
                      : SHCreateItemFromParsingName(wide(native(a.from)), nullptr, IID_PPV_ARGS(&source));
        if (FAILED(hr))
            return {{}, "Cannot access " + native(a.from)};
        if (a.kind == Action::Recycle || a.kind == Action::Erase)
            hr = op->DeleteItem(source.Get(), sink.Get());
        else {
            if (a.kind != Action::Restore && !safeDestination(a.from, a.to))
                return {{}, "A folder cannot be transferred into itself."};
            if (a.stamp >= 0 && QFileInfo::exists(a.to))
                return {{}, "Undo destination exists. No files changed."};
            sink->existed[a.to.toLower()] = QFileInfo::exists(a.to);
            auto name = base(a.to);
            if (a.kind == Action::Rename)
                hr = op->RenameItem(source.Get(), wide(name), sink.Get());
            else {
                if (a.kind == Action::Restore)
                    sink->restoring.insert(shellPath(source.Get()).toLower());
                auto dir = QFileInfo(a.to).absolutePath();
                if (FAILED(SHCreateItemFromParsingName(wide(native(dir)), nullptr, IID_PPV_ARGS(&folder))))
                    return {{}, "Cannot open destination " + native(dir)};
                if (a.kind == Action::Copy)
                    hr = op->CopyItem(source.Get(), folder.Get(), wide(name), sink.Get());
                else
                    hr = op->MoveItem(source.Get(), folder.Get(), wide(name), sink.Get());
            }
        }
        if (FAILED(hr))
            return {{}, "Cannot queue " + native(a.from)};
    }
    HRESULT hr = op->PerformOperations();
    BOOL aborted = FALSE;
    op->GetAnyOperationsAborted(&aborted);
    if ((aborted || FAILED(hr)) && sink->result.error.isEmpty())
        sink->result.error = "File operation interrupted or canceled.";
    return sink->result;
}
void shellVerb(QWidget* w, QString path, QString action) {
    auto p = native(path);
    SHELLEXECUTEINFOW info{sizeof(info)};
    info.hwnd = reinterpret_cast<HWND>(w->winId());
    info.fMask = SEE_MASK_INVOKEIDLIST;
    info.lpVerb = wide(action);
    info.lpFile = wide(p);
    info.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&info))
        QMessageBox::warning(w, "Explorer", "Windows could not complete this action.");
}
void shellMenu(QWidget* w, QString path, QPoint point) {
    ComPtr<IShellItem> item;
    ComPtr<IContextMenu> menu;
    if (FAILED(SHCreateItemFromParsingName(wide(native(path)), nullptr, IID_PPV_ARGS(&item))) ||
        FAILED(item->BindToHandler(nullptr, BHID_SFUIObject, IID_PPV_ARGS(&menu))))
        return;
    HMENU h = CreatePopupMenu();
    HWND hwnd = reinterpret_cast<HWND>(w->winId());
    menu->QueryContextMenu(h, 0, 1, 0x7fff, CMF_NORMAL);
    POINT pt{};
    GetCursorPos(&pt);
    Q_UNUSED(point);
    auto command = TrackPopupMenu(h, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr);
    if (command) {
        CMINVOKECOMMANDINFO info{sizeof(info)};
        info.hwnd = hwnd;
        info.nShow = SW_SHOWNORMAL;
        info.lpVerb = MAKEINTRESOURCEA(command - 1);
        menu->InvokeCommand(&info);
    }
    DestroyMenu(h);
}
bool shortcut(QString path, QString target) {
    struct Apartment {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        ~Apartment() {
            if (SUCCEEDED(hr))
                CoUninitialize();
        }
    } apartment;
    ComPtr<IShellLinkW> link;
    ComPtr<IPersistFile> file;
    return SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link))) &&
           SUCCEEDED(link->SetPath(wide(native(path)))) && SUCCEEDED(link.As(&file)) &&
           SUCCEEDED(file->Save(wide(native(target)), TRUE));
}
static const QString effect = "application/x-qt-windows-mime;value=\"Preferred DropEffect\"";
void clipboardFiles(QStringList paths, bool cut) {
    auto* m = new QMimeData;
    QList<QUrl> urls;
    for (auto& p : paths)
        urls.append(QUrl::fromLocalFile(p));
    m->setUrls(urls);
    QByteArray data(4, 0);
    data[0] = cut ? 2 : 1;
    m->setData(effect, data);
    QApplication::clipboard()->setMimeData(m);
}
QStringList localFiles(const QMimeData* m) {
    QStringList list;
    if (m)
        for (auto& u : m->urls())
            if (u.isLocalFile())
                list.append(clean(u.toLocalFile()));
    return list;
}
bool isCut(const QMimeData* m) {
    return m && m->data(effect).startsWith(char(2));
}
QString archive(QStringList paths, QString output, bool extract, bool rar, Stop stop) {
    QProcess p;
    if (paths.isEmpty() || *stop)
        return "Canceled";
    QString program = qEnvironmentVariable("SystemRoot") + "/System32/tar.exe";
    QStringList args;
    if (!extract && QFileInfo::exists(output))
        return "Choose a new archive name. The destination already exists.";
    if (rar) {
        program = qEnvironmentVariable("ProgramFiles") + "/WinRAR/WinRAR.exe";
        if (!QFileInfo::exists(program))
            return "Install WinRAR to use this format.";
        args = extract ? QStringList{"x", "-o-", native(paths.first()), native(output) + "\\"}
                       : QStringList{"a", "-ep1", native(output)};
        if (!extract)
            for (auto& path : paths)
                args.append(native(path));
    } else {
        if (extract)
            args = {"-xkf", native(paths.first()), "-C", native(output)};
        else {
            args = {"-c", "--format", "zip", "-f", native(output)};
            for (auto& path : paths) {
                if (!safeDestination(path, output))
                    return "Choose an archive location outside the selected folders.";
                args << "-C" << native(QFileInfo(path).absolutePath()) << ("./" + base(path));
            }
        }
    }
    p.start(program, args);
    if (!p.waitForStarted())
        return p.errorString();
    while (!p.waitForFinished(150) && p.state() != QProcess::NotRunning)
        if (*stop) {
            p.kill();
            p.waitForFinished();
            return "Canceled";
        }
    if (p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0)
        return "Archive action failed. " + QString::fromLocal8Bit(p.readAllStandardError()).left(600);
    return {};
}
