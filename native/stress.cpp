#include "ui.h"
#include <windows.h>
#include <psapi.h>

namespace {
struct Usage {
    double working, privateMiB;
    DWORD handles, gdi, user;
};
Usage sample() {
    PROCESS_MEMORY_COUNTERS_EX mem{};
    DWORD handles = 0;
    auto process = GetCurrentProcess();
    GetProcessMemoryInfo(process, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem), sizeof(mem));
    GetProcessHandleCount(process, &handles);
    return {mem.WorkingSetSize / 1048576., mem.PrivateUsage / 1048576., handles,
            GetGuiResources(process, GR_GDIOBJECTS), GetGuiResources(process, GR_USEROBJECTS)};
}
double percentile(QList<double> values, double p) {
    if (values.isEmpty())
        return -1;
    std::sort(values.begin(), values.end());
    return values[int((values.size() - 1) * p)];
}
} // namespace
int stressTest(int seconds) {
    QDir().mkpath("out");
    QFile file("out/performance.txt");
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return 2;
    QTextStream log(&file);
    log.setRealNumberPrecision(6);
    QTemporaryDir workspace(QDir::currentPath() + "/out/load-XXXXXX");
    if (!workspace.isValid())
        return 3;
    QString root = workspace.path(), a = root + "/Large", b = root + "/Images", empty = root + "/Empty",
            dest = root + "/Transfers";
    for (auto folder : {a, b, empty, dest})
        if (!QDir().mkpath(folder))
            return 4;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, root);
    QSettings settings;
    settings.setValue("left/start", a);
    settings.setValue("right/start", b);
    settings.setValue("theme", "Dark");
    settings.setValue("rowHeight", 22);
    settings.setValue("hidden", true);
    settings.sync();
    QElapsedTimer build;
    build.start();
    log << "Preparing isolated data" << Qt::endl;
    for (int n = 0; n < 10000; ++n) {
        QFile f(join(a, QString("Report %1.txt").arg(n)));
        if (!f.open(QIODevice::WriteOnly | QIODevice::NewOnly) || f.write(QByteArray::number(n)) <= 0)
            return 5;
    }
    for (int n = 0; n < 240; ++n) {
        QImage img(480, 320, QImage::Format_RGB32);
        img.fill(QColor::fromHsv(n, 145, 220));
        if (!img.save(join(b, QString("Photo %1.jpg").arg(n))))
            return 6;
    }
    QFile payload(root + "/payload.dat");
    if (!payload.open(QIODevice::WriteOnly) ||
        payload.write(QByteArray(4 * 1024 * 1024, 'E')) != 4 * 1024 * 1024)
        return 7;
    payload.close();
    log << "Fixture: 10000 files, 240 JPEGs, 4 MiB transfer payload. Setup ms " << build.elapsed()
        << Qt::endl;
    QList<double> heartbeat, loads, filters;
    QElapsedTimer timer;
    timer.start();
    Window window;
    window.show();
    auto l = window.left, r = window.right;
    auto wait = [&](auto ready, int timeout = 15000) {
        QElapsedTimer until;
        until.start();
        while (!ready() && until.elapsed() < timeout) {
            qApp->processEvents(QEventLoop::AllEvents, 10);
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            QThread::msleep(2);
        }
        return ready();
    };
    if (!wait([&] { return !l->loading && !r->loading && r->pending.isEmpty(); }) ||
        l->model->rowCount() != 10000 || !r->model->dataSet.grid)
        return 8;
    log << "Window construction through first listings ms " << timer.elapsed() << Qt::endl;
    auto origin = sample();
    Usage peak = origin;
    auto snapshot = [&](QString name) {
        auto u = sample();
        peak.working = qMax(peak.working, u.working);
        peak.privateMiB = qMax(peak.privateMiB, u.privateMiB);
        log << name << " working_MiB " << u.working << " private_MiB " << u.privateMiB << " handles "
            << u.handles << " GDI " << u.gdi << " USER " << u.user << " cache_KiB " << r->cache.totalCost()
            << " widgets " << QApplication::allWidgets().size() << Qt::endl;
    };
    snapshot("initial");
    QTimer tick;
    tick.setInterval(10);
    tick.setTimerType(Qt::PreciseTimer);
    QElapsedTimer elapsed;
    elapsed.start();
    qint64 last = 0;
    QObject::connect(&tick, &QTimer::timeout, &window, [&] {
        auto now = elapsed.nsecsElapsed();
        heartbeat.append((now - last) / 1e6);
        last = now;
    });
    tick.start();
    int cycle = 0, nav = 0, copies = 0, watch = 0;
    auto fail = [&](QString why) {
        log << "FAIL " << why << " cycle " << cycle << Qt::endl;
        return 9;
    };
    auto loaded = [&] { return !l->loading; };
    while (elapsed.elapsed() < seconds * 1000LL || cycle < 3) {
        if (cycle % 5 == 0 && copies < 40) {
            auto to = join(dest, QString("Transfer %1.dat").arg(copies));
            window.submit({{Action::Copy, payload.fileName(), to}});
            ++copies;
        }
        for (int j = 0; j < 6; ++j) {
            l->navigate(j % 2 ? empty : a);
            ++nav;
        }
        l->navigate(a);
        ++nav;
        timer.restart();
        if (!wait(loaded) || l->model->rowCount() != 10000 ||
            l->model->dataSet.items.last().name != "Report 9999.txt")
            return fail("rapid navigation");
        loads.append(timer.nsecsElapsed() / 1e6);
        l->table->verticalScrollBar()->setValue(l->table->verticalScrollBar()->maximum() / 2);
        if (cycle % 5 == 0) {
            l->table->selectAll();
            if (l->selected().size() != 10000)
                return fail("selection");
            l->table->clearSelection();
        }
        timer.restart();
        l->tab().spec.query = "name:*99.txt";
        l->refresh(false);
        if (!wait(loaded) || l->model->rowCount() != 100)
            return fail("filter");
        filters.append(timer.nsecsElapsed() / 1e6);
        l->tab().spec.query.clear();
        if (cycle % 4 == 0) {
            l->navigate("::pc");
            if (!l->isPC() || !r->table->isVisible() || qApp->activeModalWidget())
                return fail("This PC");
            l->go(-1);
            if (!wait(loaded) || l->path() != a)
                return fail("history");
        }
        if (cycle % 8 == 0) {
            l->navigate(empty);
            if (!wait(loaded))
                return fail("watch start");
            QFile f(join(empty, QString("change-%1").arg(watch)));
            if (!f.open(QIODevice::WriteOnly))
                return fail("watch fixture");
            f.close();
            ++watch;
            if (!wait([&] { return !l->loading && l->model->rowCount() == watch; }, 5000))
                return fail("watch delivery");
        }
        if (cycle % 6 == 0) {
            Tab t;
            t.spec.path = empty;
            l->add(t);
            l->closeTab(l->current);
            if (l->states.size() != 1)
                return fail("tab cleanup");
        }
        auto scroll = r->table->verticalScrollBar();
        scroll->setValue((cycle * 387) % qMax(1, scroll->maximum()));
        // Render even when the test process has been launched with a hidden window.
        r->table->viewport()->grab();
        l->table->viewport()->grab();
        if (!wait([&] { return r->pending.isEmpty() && window.running.isEmpty(); }))
            return fail("worker timeout");
        if (r->cache.isEmpty() || r->cache.totalCost() > 32768 || r->model->dataSet.items.size() != 240)
            return fail("thumbnail budget or cross-pane corruption");
        ++cycle;
        if (cycle % 20 == 0 || cycle == 5)
            snapshot(QString("cycle %1").arg(cycle));
    }
    tick.stop();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    snapshot("finish");
    log << "Elapsed ms " << elapsed.elapsed() << " cycles " << cycle << " rapid navigation requests " << nav
        << " watcher changes " << watch << " copies " << copies << Qt::endl;
    auto report = [&](QString name, const QList<double>& v) {
        log << name << " ms p50 " << percentile(v, .5) << " p95 " << percentile(v, .95) << " p99 "
            << percentile(v, .99) << " max " << percentile(v, 1) << " count " << v.size() << Qt::endl;
    };
    report("10k listing", loads);
    report("filter", filters);
    report("10ms timer interval", heartbeat);
    log << "Sampled peak working MiB " << peak.working << " private MiB " << peak.privateMiB << Qt::endl;
    auto expected = digest(payload.fileName(), token());
    for (int n = 0; n < copies; ++n)
        if (expected.isEmpty() || digest(join(dest, QString("Transfer %1.dat").arg(n)), token()) != expected)
            return fail("copy integrity");
    if (!window.close())
        return fail("shutdown");
    log << "PASS" << Qt::endl;
    return 0;
}
