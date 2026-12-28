#include "ui.h"
#include <windows.h>
#include <ole2.h>
static_assert(sizeof(void*) == 8);
static bool waitUntil(std::function<bool()> ready) {
    QElapsedTimer t;
    t.start();
    while (!ready() && t.elapsed() < 8000) {
        qApp->processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(5);
    }
    return ready();
}
static int selfTest() {
    QFile file("native-results.txt");
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return 2;
    QTextStream log(&file);
#define CHECK(test)                                                                                          \
    do {                                                                                                     \
        bool passed = bool(test);                                                                            \
        log << (passed ? "PASS " : "FAIL ") << #test << Qt::endl;                                            \
        if (!passed)                                                                                         \
            return 1;                                                                                        \
    } while (0)
    QTemporaryDir temp(QDir::currentPath() + "/test-explorer-XXXXXX");
    CHECK(temp.isValid());
    auto root = temp.path();
    QString a = root + "/Documents", b = root + "/Pictures";
    CHECK(QDir().mkpath(a + "/Folder 2/Child/Leaf"));
    CHECK(QDir().mkpath(a + "/Folder 10"));
    CHECK(QDir().mkpath(b + "/Album"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, root);
    auto write = [](QString p, QByteArray v) {
        QFile f(p);
        return f.open(QIODevice::WriteOnly) && f.write(v) == v.size();
    };
    CHECK(write(a + "/Read me.txt", "hello"));
    CHECK(write(a + "/Folder 2/Second.txt", "hello"));
    CHECK(write(a + "/Budget.csv", "abc123"));
    QImage img(160, 120, QImage::Format_RGB32);
    img.fill(QColor("#377ed3"));
    CHECK(img.save(b + "/Album/cover.jpg"));
    CHECK(img.save(b + "/Landscape.png"));
    Spec spec;
    spec.path = a;
    spec.view = 1;
    auto r = scanFolder(spec, token());
    CHECK(r.folders == 2 && r.files == 2 && r.items[0].name == "Folder 2");
    CHECK(!safeDestination(a, a + "/Folder 2/childcopy"));
    CHECK(safeDestination(a, b + "/Documents"));
    spec.expanded.insert(a + "/Folder 2");
    auto nested = scanFolder(spec, token());
    CHECK(nested.items[1].depth == 1 && nested.items[1].name == "Child");
    spec.recursive = true;
    spec.query = "ext:txt size:>2 -second";
    CHECK(scanFolder(spec, token()).files == 1);
    CHECK(duplicates(a, token()).size() == 2);
    spec.query = "size:5..5";
    CHECK(scanFolder(spec, token()).files == 2);
    auto zip = root + "/test.zip";
    CHECK(QDir().mkpath(root + "/Extracted"));
    auto zipResult = archive({a + "/Read me.txt", a + "/Budget.csv"}, zip, false, false, token());
    log << zipResult << Qt::endl;
    CHECK(zipResult.isEmpty());
    CHECK(archive({zip}, root + "/Extracted", true, false, token()).isEmpty());
    CHECK(digest(root + "/Extracted/Read me.txt", token()) == digest(a + "/Read me.txt", token()));
    auto flag = token();
    *flag = true;
    CHECK(scanFolder(spec, flag).items.isEmpty());
    spec = {};
    spec.path = b;
    r = scanFolder(spec, token());
    CHECK(r.grid);
    CHECK(!thumbnail(r.items[0], 100).isNull());
    QSettings settings;
    for (auto name : QStringList{"left", "right"}) {
        Tab t;
        t.spec.path = name == "left" ? a : b;
        settings.setValue(name + "/tabs", QVariantList{t.save()});
    }
    settings.sync();
    Window window;
    window.show();
    auto l = window.left;
    auto right = window.right;
    CHECK(waitUntil([&] { return !l->loading && !right->loading && right->pending.isEmpty(); }));
    CHECK(window.dual && l->path() == a && right->path() == b);
    CHECK(l->model->rowCount() == 4 && right->model->dataSet.grid);
    l->filterNow("*.txt");
    CHECK(waitUntil([&] { return !l->loading; }));
    CHECK(l->model->rowCount() == 1 && l->model->dataSet.items.first().name == "Read me.txt");
    l->filterNow("");
    CHECK(waitUntil([&] { return !l->loading; }));
    CHECK(l->model->rowCount() == 4);
    window.activate(l);
    window.actions["Calculate folder sizes"]->trigger();
    CHECK(waitUntil([&] { return window.running.isEmpty(); }));
    CHECK(l->model->dataSet.items.first().measured && l->model->dataSet.items.first().size == 5);
    window.actions["Flat view"]->trigger();
    CHECK(waitUntil([&] { return !l->loading; }));
    CHECK(l->model->dataSet.files == 3 && l->model->dataSet.folders == 0);
    window.actions["Flat view"]->trigger();
    CHECK(waitUntil([&] { return !l->loading; }));
    CHECK(l->table->rowHeight(0) == 23);
    l->toggle(l->model->dataSet.items.first());
    CHECK(waitUntil([&] { return !l->loading; }));
    CHECK(l->model->rowCount() == 5);
    window.grab();
    CHECK(waitUntil([&] { return right->pending.isEmpty(); }));
    CHECK(window.grab().save("native-ui.png"));
    CHECK(right->cache.size() >= 2);
    l->pick({a + "/Budget.csv"});
    window.activate(l);
    window.setTheme("Dark");
    window.actions["Details pane"]->trigger();
    CHECK(waitUntil([&] {
        return window.preview->isVisible() && window.preview->heading->text() == "Budget.csv" &&
               !window.preview->image->pixmap().isNull();
    }));
    qApp->processEvents();
    CHECK(window.preview->info->text().contains("Modified"));
    CHECK(waitUntil([&] { return !l->resizeTimer.isActive() && !right->resizeTimer.isActive(); }));
    qApp->processEvents();
    CHECK(window.grab().save("native-ui-details.png"));
    window.actions["Details pane"]->trigger();
    window.setTheme("Light");
    l->table->selectAll();
    CHECK(l->selected().size() == 4);
    right->toggle(right->model->dataSet.items[0]);
    CHECK(waitUntil([&] { return !right->loading; }));
    right->format(1);
    CHECK(waitUntil([&] { return !right->loading; }));
    CHECK(right->table->rowHeight(0) == 23);
    right->table->viewport()->grab();
    CHECK(waitUntil([&] { return right->pending.isEmpty(); }));
    CHECK(right->cache.size() >= 3);
    l->navigate(b);
    l->navigate(a);
    CHECK(waitUntil([&] { return !l->loading; }));
    CHECK(l->model->dataSet.folders == 2);
    l->pick({a + "/Read me.txt"});
    CHECK(l->selected() == QStringList{a + "/Read me.txt"});
    window.activate(l);
    window.actions["New tab"]->trigger();
    CHECK(l->states.size() == 2);
    l->tab().locked = true;
    l->navigate(b);
    CHECK(l->states.size() == 3 && l->path() == b);
    window.actions["Close tab"]->trigger();
    CHECK(l->path() == a && l->tab().locked);
    l->tab().locked = false;
    window.actions["Close tab"]->trigger();
    CHECK(waitUntil([&] { return !l->loading; }));
    CHECK(l->states.size() == 1);
    bool graphShown = false;
    QTimer::singleShot(200, &window, [&] {
        if (auto dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
            graphShown = dialog->findChild<QGraphicsView*>() != nullptr;
            dialog->reject();
        }
    });
    window.graph();
    CHECK(graphShown);
    const QString otherPath = right->path();
    window.home();
    CHECK(l->isPC() && l->pc->isVisible() && !l->table->isVisible());
    CHECK(!QApplication::activeModalWidget() && right->path() == otherPath && right->table->isVisible());
    CHECK(l->cards.size() >= 7 && !l->pc->findChildren<QProgressBar*>().isEmpty());
    CHECK(!window.actions["New folder"]->isEnabled());
    l->go(-1);
    CHECK(l->path() == a);
    l->go(1);
    CHECK(l->isPC());
    l->go(-1);
    CHECK(waitUntil([&] { return !l->loading; }));
    CHECK(l->path() == a && l->table->isVisible());
    l->tab().spec.group = 2;
    l->format(1);
    CHECK(waitUntil([&] { return !l->loading; }));
    CHECK(l->model->rowCount() == 7 && !l->model->item(l->model->index(0, 0)));
    l->table->selectAll();
    CHECK(l->selected().size() == 4);
    l->tab().spec.group = 0;
    l->format(1);
    CHECK(waitUntil([&] { return !l->loading; }));
    auto source = a + "/Read me.txt", dest = b + "/Copy.txt";
    window.submit({{Action::Copy, source, b + "/Worker1.txt"}});
    window.submit({{Action::Copy, source, b + "/Worker2.txt"}});
    CHECK(window.queue.size() == 1);
    CHECK(waitUntil([&] { return window.running.isEmpty() && window.queue.isEmpty(); }));
    CHECK(window.undo.size() == 2 && QFileInfo::exists(b + "/Worker1.txt") &&
          QFileInfo::exists(b + "/Worker2.txt"));
    auto stale = window.undo.last();
    stale.first().stamp = 1;
    CHECK(!perform(stale, token()).error.isEmpty() && QFileInfo::exists(stale.first().from));
    auto op = perform({{Action::Copy, source, dest}}, token());
    log << op.error << Qt::endl;
    CHECK(QFileInfo::exists(dest) && QFileInfo::exists(source) && op.inverse.size() == 1);
    auto rename = perform({{Action::Rename, dest, b + "/Renamed.txt"}}, token());
    CHECK(QFileInfo::exists(b + "/Renamed.txt") && rename.inverse.size() == 1);
    auto rollback = perform(rename.inverse, token());
    CHECK(QFileInfo::exists(dest) && rollback.error.isEmpty());
    auto move = perform({{Action::Move, dest, a + "/Moved.txt"}}, token());
    CHECK(QFileInfo::exists(a + "/Moved.txt") && !QFileInfo::exists(dest) && move.inverse.size() == 1);
    CHECK(perform(move.inverse, token()).error.isEmpty());
    CHECK(QFileInfo::exists(dest));
    CHECK(perform({{Action::Copy, source, b + "/Canceled.txt"}}, flag).completed == 0 &&
          !QFileInfo::exists(b + "/Canceled.txt"));
    auto trash = perform({{Action::Recycle, dest, {}}}, token());
    log << trash.error << " still there " << QFileInfo::exists(dest) << " completed " << trash.completed
        << " inverses " << trash.inverse.size() << Qt::endl;
    if (trash.recycleUnavailable) {
        CHECK(QFileInfo::exists(dest) && trash.completed == 0);
        trash = perform(recoveryMoves({{Action::Recycle, dest, {}}}, root + "/Recovery"), token());
    }
    CHECK(!QFileInfo::exists(dest) && trash.inverse.size() == 1);
    auto restore = perform(trash.inverse, token());
    log << restore.error << Qt::endl;
    CHECK(QFileInfo::exists(dest));
    CHECK(window.close());
    {
        Window reopened;
        CHECK(reopened.left->path() == a && reopened.right->path() == b);
        CHECK(reopened.right->tab().spec.view == 1);
        reopened.close();
    }
    Listing large;
    large.items.reserve(50000);
    for (int n = 0; n < 50000; ++n) {
        Item i;
        i.name = QString("Record %1.txt").arg(n);
        i.path = join(a, i.name);
        i.ext = "txt";
        large.items.append(i);
    }
    QElapsedTimer timing;
    timing.start();
    l->model->reset(std::move(large), 640, 138);
    CHECK(l->model->rowCount() == 50000);
    log << "50,000 preloaded records, model reset only: " << timing.nsecsElapsed() / 1000 << " us"
        << Qt::endl;
    // Exercise persisted migration, including a real folder on one side and the virtual PC location on the
    // other.
    QJsonObject profile{
        {"settings", QJsonObject{{"start", "Home"},
                                 {"rightStart", "Downloads"},
                                 {"restore", true},
                                 {"dual", true},
                                 {"single", true},
                                 {"accent", "#46c8a1"},
                                 {"theme", "dark"},
                                 {"fs", "13"},
                                 {"density", "22"},
                                 {"hidden", true},
                                 {"queue", false}}},
        {"session",
         QJsonObject{
             {"A", 0},
             {"p", QJsonArray{QJsonObject{{"t", 0},
                                          {"tabs", QJsonArray{QJsonObject{{"p", a}, {"alias", "Original"}}}}},
                              QJsonObject{{"t", 0}, {"tabs", QJsonArray{QJsonObject{{"p", "::pc"}}}}}}}}},
        {"columns", QJsonArray{"name", "size", "ctime", "extension"}},
        {"cols", QJsonObject{{"size", 115}}},
        {"pins", QJsonArray{b}},
        {"recent", QJsonArray{source}}};
    auto exportFile = root + "/legacy.json";
    CHECK(write(exportFile, QJsonDocument(QJsonObject{{"schema", 1}, {"profile", profile}}).toJson()));
    CHECK(importProfile(exportFile, false) == 0);
    CHECK(importProfile(exportFile, true) == 0);
    {
        Window migrated;
        migrated.show();
        migrated.resize(1330, 820);
        migrated.split->setSizes({660, 660});
        CHECK(waitUntil([&] { return !migrated.left->loading; }));
        CHECK(migrated.dual && migrated.left->path() == a && migrated.left->tab().title == "Original");
        CHECK(migrated.right->isPC() && migrated.right->pc->isVisible() &&
              !migrated.right->table->isVisible());
        CHECK(migrated.theme == "Dark" && migrated.hidden && !migrated.serial &&
              migrated.left->table->rowHeight(0) == 22);
        CHECK(migrated.left->table->columnWidth(1) == 115 && !migrated.left->table->isColumnHidden(6));
        CHECK(migrated.pins.contains(b) && migrated.recent.contains(source));
        CHECK(waitUntil([&] { return migrated.right->pcColumns == 2; }));
        migrated.left->pick({a + "/Budget.csv"});
        qApp->processEvents();
        CHECK(migrated.left->space->geometry().right() < migrated.left->width());
        CHECK(migrated.left->fileCount->width() >=
              migrated.left->fileCount->fontMetrics().horizontalAdvance(migrated.left->fileCount->text()));
        CHECK(migrated.grab().save("native-ui-thispc.png"));
        auto p = migrated.right;
        QPushButton* firstPlace = nullptr;
        for (auto card : p->cards)
            if (card->accessibleName() == "Home")
                firstPlace = card;
        CHECK(firstPlace != nullptr);
        p->filterNow("home");
        CHECK(!firstPlace->isHidden());
        CHECK(p->cards.first()->isHidden());
        p->filterNow("");
        CHECK(!migrated.actions["Paste"]->isEnabled() || migrated.active == migrated.left);
        migrated.activate(p);
        CHECK(!migrated.actions["Paste"]->isEnabled());
        auto oldSizes = migrated.split->sizes();
        migrated.split->setSizes({1000, 320});
        CHECK(waitUntil([&] { return p->pcColumns == 1; }));
        migrated.split->setSizes(oldSizes);
        CHECK(waitUntil([&] { return p->pcColumns == 2; }));
        firstPlace->click();
        CHECK(p->path() == QDir::homePath() && migrated.left->path() == a);
        p->go(-1);
        CHECK(p->isPC());
        p->navigate(b);
        p->go(-1);
        CHECK(p->isPC() && migrated.left->path() == a);
        for (int n = 0; n < 1000; ++n)
            p->updateNav();
        CHECK(p->crumbs->findChildren<QToolButton*>().size() <= 5);
        CHECK(migrated.close());
    }
    log << "All native checks passed" << Qt::endl;
    return 0;
}
static int checkSession(QString source) {
    int status = importProfile(source, true);
    if (status)
        return status;
    QSettings prefs;
    bool expectedRight = prefs.value("rightActive", false).toBool();
    Window w;
    w.show();
    if (!waitUntil([&] { return !w.left->loading && !w.right->loading; }))
        return 10;
    if (w.dual != prefs.value("dual", true).toBool() || (w.active == w.right) != expectedRight)
        return 11;
    for (auto p : {w.left, w.right}) {
        auto entries = prefs.value(p->key + "/tabs").toList();
        if (entries.size() != p->states.size() || p->current != prefs.value(p->key + "/index").toInt())
            return 12;
        if (p->path() != entries[p->current].toMap()["path"].toString())
            return 13;
        if (p->isPC() && (!p->pc->isVisible() || p->table->isVisible()))
            return 14;
        if (!p->isPC() && !p->model->dataSet.error.isEmpty())
            return 15;
    }
    return QApplication::activeModalWidget() ? 16 : 0;
}
int main(int argc, char** argv) {
    auto hr = OleInitialize(nullptr);
    int result = 0;
    {
        QApplication app(argc, argv);
        app.setOrganizationName("ZanesExplorer");
        app.setApplicationName("ZanesExplorer");
        app.setStyle("Fusion");
        app.setFont(QFont("Segoe UI", 9));
        Pools workers;
        pools = &workers;
        auto args = app.arguments();
        if (args.size() == 3 && (args[1] == "--import-legacy" || args[1] == "--verify-legacy"))
            result = importProfile(args[2], args[1] == "--verify-legacy");
        else if (args.size() == 3 && args[1] == "--check-session")
            result = checkSession(args[2]);
        else if (args.value(1) == "--stress")
            result = stressTest(qBound(10, args.value(2, "120").toInt(), 1800));
        else if (app.arguments().contains("--self-test"))
            result = selfTest();
        else {
            Window w;

            if (args.size() > 1)
                w.left->navigate(expandedPath(args[1]));
            if (args.size() > 2) {
                w.setDual(true);
                w.right->navigate(expandedPath(args[2]));
            }
            w.show();
            result = app.exec();
        }
    }
    if (SUCCEEDED(hr))
        OleUninitialize();
    return result;
}
