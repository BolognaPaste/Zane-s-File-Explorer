#pragma once
#include <QtWidgets>
#include <QtConcurrent>
#include <atomic>
using Stop = std::shared_ptr<std::atomic_bool>;
inline Stop token() {
    return std::make_shared<std::atomic_bool>(false);
}
struct Pools {
    QThreadPool scan, media, jobs, analysis;
    Pools() {
        scan.setMaxThreadCount(3);
        media.setMaxThreadCount(2);
        jobs.setMaxThreadCount(2);
        analysis.setMaxThreadCount(2);
        media.setThreadPriority(QThread::LowPriority);
        analysis.setThreadPriority(QThread::LowPriority);
    }
};
extern Pools* pools;
template <class F, class G> void background(QObject* owner, QThreadPool& pool, F work, G done) {
    using T = std::invoke_result_t<F>;
    auto* w = new QFutureWatcher<T>(owner);
    QObject::connect(w, &QFutureWatcher<T>::finished, owner, [w, done] {
        w->deleteLater();
        if (!w->isCanceled())
            done(w->future().takeResult());
    });
    w->setFuture(QtConcurrent::run(&pool, std::move(work)));
}
inline QString native(QString p) {
    return p == "::pc" ? "This PC" : QDir::toNativeSeparators(p);
}
inline QString clean(QString p) {
    return QDir::cleanPath(QDir::fromNativeSeparators(p));
}
inline QString join(const QString& p, const QString& n) {
    return p.endsWith('/') ? p + n : p + '/' + n;
}
inline QString base(const QString& p) {
    if (p == "::pc")
        return "This PC";
    auto f = QFileInfo(p).fileName();
    return f.isEmpty() ? native(p) : f;
}
inline std::atomic_bool decimalUnits{false};
inline QString bytes(qint64 n) {
    return QLocale().formattedDataSize(
        n, 1, decimalUnits.load() ? QLocale::DataSizeSIFormat : QLocale::DataSizeTraditionalFormat);
}
inline QString documents() {
    return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
}
inline QString downloads() {
    return QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
}
struct Item {
    QString path, name, ext;
    qint64 size = 0, time = 0, created = 0;
    bool measured = false;
    quint32 attr = 0;
    int depth = 0;
    bool dir() const { return attr & 16; }
    bool link() const { return attr & 1024; }
    bool hidden() const { return attr & 2; }
    QString kind() const;
    QString type() const { return dir() ? "File folder" : ext.isEmpty() ? "File" : ext.toUpper() + " file"; }
    QString flags() const;
};
struct Spec {
    QString path, query;
    QSet<QString> expanded;
    bool hidden = false, recursive = false, desc = false, foldersFirst = true;
    int sort = 0, group = 0, view = 0;
};
struct Listing {
    QList<Item> items;
    QString error;
    int hidden = 0, folders = 0, files = 0, skipped = 0;
    qint64 size = 0, free = -1, total = -1;
    bool grid = false, limited = false;
};
Listing filterListing(const Listing&, QString, Stop);
Listing scanFolder(Spec spec, Stop stop);
QImage thumbnail(const Item&, int);
QString digest(QString path, Stop stop);
qint64 folderSize(QString path, Stop stop);
QStringList duplicates(QString path, Stop stop);
QString folderStats(QString path, Stop stop);
QString expandedPath(QString path);
QString photoDetails(QString path);
