#include "ui.h"
static QString recoveryFolder() {
    return join(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation), "Recovery");
}
static QWidget* spacer() {
    auto s = new QWidget;
    s->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    return s;
}
static QMenu* menuButton(QToolBar* bar, QString title, QString icon = {}) {
    auto b = new QToolButton(bar);
    b->setText(title);
    if (!icon.isEmpty())
        b->setIcon(art(icon));
    b->setProperty("plain", QStringList{"File", "Edit", "Tools", "Settings"}.contains(title));
    b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    b->setPopupMode(QToolButton::InstantPopup);
    b->setAutoRaise(true);
    auto m = new QMenu(b);
    b->setMenu(m);
    bar->addWidget(b);
    return m;
}
static QIcon commandArt(QString name, int glyph = 0) {
    static const QHash<QString, QString> icons{{"Details", "list"},
                                               {"Large thumbnails", "view"},
                                               {"Navigation pane", "side"},
                                               {"Dual panes", "panes"},
                                               {"Preview pane", "prev"},
                                               {"Cut", "cut"},
                                               {"Copy", "copy"},
                                               {"Paste", "paste"},
                                               {"Copy Files", "sendCopy"},
                                               {"Move", "sendMove"},
                                               {"Rename", "ren"},
                                               {"New folder", "gold"},
                                               {"Delete", "trash"},
                                               {"Properties", "info"},
                                               {"Slideshow", "pics"},
                                               {"Keyboard and mouse", "info"}};
    if (icons.contains(name)) {
        QColor color = name == "Delete"                          ? QColor("#ed5757")
                       : (name == "Move" || name == "Slideshow") ? QColor("#0eb492")
                       : (name == "Copy Files" || name == "Rename" || name == "Properties" ||
                          name == "Keyboard and mouse")
                           ? blueInk()
                           : muted();
        return art(icons[name], color);
    } else if (glyph)
        return symbol(glyph, blueInk());

    return {};
}
Window::Window() {
    QFont font("Segoe UI", prefs.value("fontSize", 9).toInt());
    if (prefs.contains("fontPixels"))
        font.setPixelSize(prefs.value("fontPixels").toInt());
    qApp->setFont(font);
    decimalUnits = prefs.value("dec", false).toBool();
    setWindowTitle("Zane’s File Explorer");
    resize(1330, 820);
    auto opt = [&](QString key, bool fallback) { return prefs.value(key, fallback).toBool(); };
    hidden = opt("hidden", false);
    extensions = opt("extensions", true);
    checks = opt("checks", false);
    compact = opt("compact", true);
    serial = opt("serial", true);
    remember = opt("remember", true);
    winKeys = opt("windowsKeys", false);
    track = opt("track", true);
    details = opt("details", false);
    pins = prefs.value("pins").toStringList();
    recent = prefs.value("recent").toStringList();
    collections = prefs.value("collections").toMap();
    labels = prefs.value("labels").toMap();
    queries = prefs.value("queries").toMap();
    groups = prefs.value("groups").toMap();
    setTheme(prefs.value("classic", false).toBool() ? "Space" : prefs.value("theme", "Light").toString());
    top = addToolBar("Navigation");
    addToolBarBreak();
    commands = addToolBar("File actions");
    addToolBarBreak();
    favorites = addToolBar("Favorites");
    for (auto bar : {top, commands, favorites}) {
        bar->setMovable(false);
        bar->setIconSize({bar == commands ? 17 : 16, bar == commands ? 17 : 16});
        bar->setFixedHeight(qMax(bar == favorites ? 32 : 36, QFontMetrics(font).height() + 13));
        bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    }
    commands->setObjectName("commands");
    favorites->setObjectName("favorites");
    favorites->setAcceptDrops(true);
    favorites->installEventFilter(this);
    search = new QLineEdit;
    search->setClearButtonEnabled(true);
    search->setFixedHeight(qMax(26, QFontMetrics(font).height() + 6));
    search->setToolTip("Filter this pane as you type. Press Enter to search subfolders.");
    search->addAction(art("search"), QLineEdit::LeadingPosition);
    auto filter = search->addAction(art("filter"), QLineEdit::TrailingPosition);
    filter->setToolTip("Search filters");
    connect(filter, &QAction::triggered, this, [this] {
        QMenu menu;
        if (!active->isPC()) {
            for (QString term : {"kind:folder", "kind:picture", "kind:video", "kind:music", "kind:document",
                                 "kind:archive", "modified:7d", "size:>100mb"}) {
                menu.addAction(term, [this, term] {
                    search->setText((search->text().trimmed() + " " + term).trimmed());
                    search->setFocus();
                    filterTimer.start();
                });
            }
            menu.addSeparator();
            menu.addAction(actions.value("Save search…"));
        }
        menu.addAction("Clear filter", [this] {
            search->clear();
            filterTimer.start();
        });
        menu.exec(search->mapToGlobal(QPoint(0, search->height())));
    });
    search->installEventFilter(this);
    filterTimer.setSingleShot(true);
    filterTimer.setInterval(160);
    previewTimer.setSingleShot(true);
    previewTimer.setInterval(135);
    outer = new QSplitter;
    outer->setHandleWidth(4);
    outer->setChildrenCollapsible(false);
    setCentralWidget(outer);
    setupSidebar();
    split = new QSplitter;
    split->setHandleWidth(5);
    split->setChildrenCollapsible(false);
    outer->addWidget(split);
    left = new Pane(this, "left");
    right = new Pane(this, "right");
    split->addWidget(left);
    split->addWidget(right);
    split->handle(1)->installEventFilter(this);
    preview = new Preview(this);
    outer->addWidget(preview);
    outer->setStretchFactor(1, 1);
    auto legacyLayout = prefs.value("legacyLayout").toMap();
    outer->setSizes(
        {legacyLayout.value("side", 212).toInt(), 840, legacyLayout.value("preview", 305).toInt()});
    if (prefs.contains("outer"))
        outer->restoreState(prefs.value("outer").toByteArray());
    if (prefs.contains("split"))
        split->restoreState(prefs.value("split").toByteArray());
    else {
        int pos = qBound(150, int(1000 * legacyLayout.value("split", 0.5).toDouble()), 850);
        split->setSizes({pos, 1000 - pos});
        split->setOrientation(opt("stacked", false) ? Qt::Vertical : Qt::Horizontal);
    }
    side->setVisible(opt("sidebar", false));
    preview->setVisible(opt("preview", false));
    dual = opt("dual", true);
    right->setVisible(dual);
    active = left;
    setupMenus();
    rebuildLinks();
    favorites->setVisible(opt("favorites", true));
    commands->setVisible(opt("commands", true));
    if (left->isPC())
        left->refresh();
    if (right->isPC())
        right->refresh();
    auto bar = statusBar();
    bar->setSizeGripEnabled(false);
    jobText = new QLabel;
    bar->addWidget(jobText, 1);
    cancel = button(this, 0xe711, "Cancel background jobs", [this] {
        queue.clear();
        for (auto& s : running)
            *s = true;
    });
    bar->addWidget(cancel);
    bar->hide();
    connect(search, &QLineEdit::textEdited, this, [this] { filterTimer.start(); });
    connect(&filterTimer, &QTimer::timeout, this, [this] { active->filterNow(search->text()); });
    connect(search, &QLineEdit::returnPressed, this, [this] {
        filterTimer.stop();
        auto& s = active->tab().spec;
        s.query = search->text();
        s.recursive = !active->isPC() && !s.query.isEmpty();
        active->refresh(false);
        active->focusList();
    });
    connect(&previewTimer, &QTimer::timeout, this, &Window::updatePreview);
    restoreGeometry(prefs.value("geometry").toByteArray());
    restoring = false;
    activate(dual && opt("rightActive", false) ? right : left);
    active->focusList();
}
void Window::setTheme(QString name) {
    theme = name;
    QPalette pal = QApplication::style()->standardPalette();
    bool dark = name == "Dark" || name == "Space" ||
                (name == "System" && QApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark);
    bool cosmic = name == "Space";
    if (name != "System") {
        auto ink = dark ? QColor("#f1f5fc") : QColor("#142947");
        auto bg = dark ? QColor(cosmic ? "#1b1b37" : "#171a1f") : QColor("#f6f7f9");
        pal.setColor(QPalette::Base, dark ? QColor(cosmic ? "#101126" : "#1d2026") : QColor("#ffffff"));
        for (auto role : {QPalette::Window, QPalette::Button})
            pal.setColor(role, bg);
        for (auto role : {QPalette::WindowText, QPalette::ButtonText, QPalette::Text})
            pal.setColor(role, ink);
        pal.setColor(QPalette::AlternateBase, dark ? QColor("#222730") : QColor("#f6f9ff"));
        pal.setColor(QPalette::Highlight,
                     cosmic ? QColor("#7555bf") : QColor(prefs.value("accent", "#3976ef").toString()));
        pal.setColor(QPalette::HighlightedText,
                     pal.highlight().color().lightness() > 145 ? QColor("#0c2131") : QColor("#ffffff"));
        pal.setColor(QPalette::PlaceholderText, dark ? QColor("#97a7bc") : QColor("#687d96"));
    }
    qApp->setPalette(pal);
    auto edge = dark ? "#30343b" : "#cfd7e3";
    auto accent = pal.highlight().color();
    auto tint = QString("rgba(%1,%2,%3,37)").arg(accent.red()).arg(accent.green()).arg(accent.blue());
    setStyleSheet(QString(R"(
 QToolBar {background:palette(window);border:0;border-bottom:1px solid %1;spacing:1px;padding:0 6px;}
 QToolButton {padding:3px 5px;border:1px solid transparent;border-radius:5px;}
 QToolBar QToolButton {padding:3px 4px;}
 QToolButton[popupMode="2"] {padding-right:12px;}
 QToolButton::menu-indicator {subcontrol-position:right center;right:2px;width:7px;height:7px;}
 QToolButton[plain="true"]::menu-indicator {image:none;width:0;height:0;}
 QToolBar QToolButton[plain="true"] {padding:3px 4px;}
 QToolButton::menu-button{border:0;width:13px;border-radius:3px;}
 QToolButton::menu-button:hover{background:%4;}
 QToolButton:hover,QToolButton:checked,QToolButton:pressed{background:%4;}
 QToolButton:disabled {color:%5;}
 QToolBar::separator{background:%1;width:1px;margin:6px 5px;}
 QToolBar#commands QToolButton{padding:3px 7px;}
 QToolBar#commands QToolButton[popupMode="2"]{padding-right:15px;}
 QToolBar#favorites QToolButton, #hint,#statusStrip QLabel,QTabBar::tab {font-size:%8px;}
 #hint {color:%5;font-style:italic;}
 #nav{background:%2;} #nav[active="true"]{background:%3;}
 #nav QToolButton{padding:0;border:none;border-radius:3px;}
 #nav QToolButton:hover{background:rgba(255,255,255,34);}
 QLineEdit,#crumbs{background:palette(base);border:1px solid %1;border-radius:4px;padding:1px 4px;}
 #crumbs{background:%6;padding:0;}
 #crumbs QToolButton{padding:0 3px;}
 QLineEdit:focus{border:1px solid %7;}
 QHeaderView {background:palette(base);border:0;}
 QHeaderView::section{background:palette(base);padding:2px 6px;border:0;border-bottom:1px solid %1;border-right:1px solid %1;font-size:%8px;font-weight:600;}
 QHeaderView::section:hover{background:%4;}
 QTableView{border:0;outline:0;selection-background-color:transparent;selection-color:palette(text);}
 QSplitter::handle{background:%1;} QSplitter::handle:hover{background:%7;}
 #tabStrip,#statusStrip{border-top:1px solid %1;background:palette(window);}
 #statusStrip QLabel[counter="true"]{border-right:1px solid %1;padding-right:6px;}
 #freeSpace,#capacity{color:%5;}
 QTabBar::tab{padding:4px 7px;border:1px solid transparent;border-top:2px solid transparent;max-width:185px;border-radius:4px;}
 QTabBar::tab:hover{background:%4;}
 QTabBar::tab:selected{background:palette(base);border:1px solid %1;border-top:2px solid %7;font-weight:600;}
 QMenu{padding:4px;}QMenu::item{padding:6px 27px 6px 25px;} QMenu::item:selected{background:palette(highlight);color:palette(highlighted-text);}
 QProgressBar{border:1px solid %1;background:palette(base);}QProgressBar::chunk{background:%7;}
 QListWidget,QTreeView{border:0;}QListWidget::item,QTreeView::item{padding:3px;}
 QScrollBar:vertical{background:transparent;width:8px;margin:2px 1px;}
 QScrollBar:horizontal{background:transparent;height:8px;margin:1px 2px;}
 QScrollBar::handle{background:%9;min-height:22px;min-width:22px;border-radius:2px;}
 QScrollBar::handle:hover{background:%7;}
 QScrollBar::add-line,QScrollBar::sub-line{width:0;height:0;}
 QScrollBar::add-page,QScrollBar::sub-page{background:transparent;}
 #thisPC,#placesPage,#preview{background:palette(base);border:0;}
 #pcTitle{font-size:23px;font-weight:600;}
 QLabel[pcHeading="true"]{font-size:15px;font-weight:600;}
 #placeCard{background:palette(base);border:1px solid %1;border-radius:12px;}
 #placeCard:hover,#placeCard:focus{background:%4;border-color:%7;}
 #placeName{font-size:14px;font-weight:600;}
 #diskMeter,#placeCard QProgressBar{background:%10;border:0;border-radius:3px;}
 #diskMeter::chunk,#placeCard QProgressBar::chunk{border-radius:3px;}
 #previewImage{background:%10;border-radius:12px;}
 #previewName{font-size:17px;font-weight:600;}
 #previewInfo{border-top:1px solid %1;padding:10px 0;}
 )")
                      .arg(edge, dark ? "#474f5a" : "#afb5bd",
                           dark ? (cosmic ? "#54447d" : "#3d628e") : "#6999c9", tint, muted().name(),
                           dark ? "#212832" : "#edf2f9", accent.name(),
                           QString::number(qMax(12, QFontInfo(qApp->font()).pixelSize() - 1)),
                           dark ? "#485468" : "#c2d4fb")
                      .arg(dark ? "#252a32" : "#e9eef5"));
    if (left && right) {
        for (auto a : actions) {
            auto icon = commandArt(a->text());
            if (!icon.isNull())
                a->setIcon(icon);
        }
        for (auto a : top->actions())
            if (auto source = actions.value(a->text()))
                a->setIcon(source->icon());
        for (auto pane : {left, right}) {
            if (pane->pathBox->currentWidget() == pane->crumbs)
                pane->updateNav();
            for (int i = 0; i < pane->states.size(); ++i)
                pane->tabs->setTabIcon(i,
                                       art(pane->states[i].spec.path == "::pc" ? "pc" : "folder", blueInk()));
        }
    }
}
void Window::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    if (left && search)
        search->setFixedWidth(qBound(150, qMin(width() * 26 / 100, width() - 774), 440));
}
void Window::activate(Pane* p) {
    if (restoring || !p)
        return;
    if (active != p)
        filterTimer.stop();
    active = p;
    updateActions();
    for (auto pane : {left, right}) {
        pane->nav->setProperty("active", pane == p);
        pane->nav->style()->unpolish(pane->nav);
        pane->nav->style()->polish(pane->nav);
        pane->nav->update();
    }
    QSignalBlocker guard(search);
    search->setText(active->tab().spec.query);
    previewTimer.start();
}
void Window::setDual(bool on) {
    dual = on;
    if (!on) {
        activate(left);
        linkLeft.clear();
        linkRight.clear();
    }
    right->setVisible(on);
    if (actions.contains("Dual panes"))
        actions["Dual panes"]->setChecked(on);
}
void Window::follow(Pane* p) {
    if (p->isPC()) {
        linkLeft.clear();
        linkRight.clear();
        return;
    }
    if (linkLeft.isEmpty())
        return;
    auto a = p == left ? linkLeft : linkRight, b = p == left ? linkRight : linkLeft;
    auto rel = QDir(a).relativeFilePath(p->path());
    if (rel == ".." || rel.startsWith("../") || QDir::isAbsolutePath(rel)) {
        linkLeft.clear();
        linkRight.clear();
        return;
    }
    (p == left ? right : left)->navigate(clean(join(b, rel)), 0, true);
}
void Window::refresh() {
    left->refresh();
    right->refresh();
}
void Window::updatePreview() {
    if (preview->isHidden())
        return;
    auto idx = active->table->currentIndex();
    auto i = active->model->item(idx);
    preview->showItem(i && active->table->selectionModel()->isSelected(idx) ? *i : Item{}, details);
}
void Window::open(QString path) {
    if (track) {
        recent.removeAll(path);
        recent.prepend(path);
        recent = recent.mid(0, 40);
    }
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
        QMessageBox::warning(this, "Open", "No application opened " + native(path));
}
void Window::showPath(QString path) {
    auto p = active;
    background(
        this, pools->scan, [path] { return QFileInfo(path).isDir(); },
        [p, path](bool dir) {
            if (!dir)
                p->restoreSelection = {path};
            p->navigate(dir ? path : QFileInfo(path).absolutePath());
        });
}
bool Window::eventFilter(QObject* o, QEvent* e) {
    if (o == favorites && (e->type() == QEvent::DragEnter || e->type() == QEvent::Drop)) {
        auto d = static_cast<QDropEvent*>(e);
        if (!d->mimeData()->hasUrls())
            return false;
        if (e->type() == QEvent::Drop)
            pin(localFiles(d->mimeData()));
        d->setDropAction(Qt::CopyAction);
        d->accept();
        return true;
    }
    if (o == search && e->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(e)->key() == Qt::Key_Escape) {
        search->clear();
        filterTimer.stop();
        active->tab().spec.query.clear();
        active->tab().spec.recursive = false;
        active->refresh(false);
        active->focusList();
        return true;
    }
    if (split && o == split->handle(1) && e->type() == QEvent::MouseButtonDblClick) {
        split->setSizes({500, 500});
        return true;
    }
    return false;
}
void Window::setupSidebar() {
    side = new QWidget;
    auto col = new QVBoxLayout(side);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(2);
    auto label = new QLabel("  Quick access");
    label->setFixedHeight(30);
    col->addWidget(label);
    places = new QListWidget;
    places->setMaximumHeight(245);
    col->addWidget(places);
    tree = new QTreeView;
    fs = new QFileSystemModel(tree);
    fs->setFilter(QDir::AllDirs | QDir::Drives | QDir::NoDotAndDotDot |
                  (hidden ? QDir::Hidden : QDir::Filters{}));
    fs->setOption(QFileSystemModel::DontUseCustomDirectoryIcons);
    fs->setRootPath("");
    tree->setModel(fs);
    tree->setHeaderHidden(true);
    tree->setUniformRowHeights(true);
    tree->setIndentation(15);
    tree->setAnimated(prefs.value("motion", true).toBool());
    for (int i = 1; i < 4; i++)
        tree->hideColumn(i);
    col->addWidget(tree, 1);
    connect(tree, &QTreeView::clicked, this,
            [this](QModelIndex idx) { active->navigate(fs->filePath(idx)); });
    connect(places, &QListWidget::itemClicked, this, [this](QListWidgetItem* i) {
        auto p = i->data(Qt::UserRole).toString();
        if (p == "::pc")
            home();
        else if (p.startsWith("shell:"))
            QProcess::startDetached("explorer.exe", {p});
        else
            showPath(p);
    });
    outer->addWidget(side);
}
void Window::pin(QStringList list) {
    for (auto& p : list)
        if (p != "::pc" && !pins.contains(p))
            pins.append(p);
    rebuildLinks();
}
void Window::rebuildLinks() {
    for (auto action : favorites->actions()) {
        favorites->removeAction(action);
        action->deleteLater();
    }
    places->clear();
    auto place = [this](QString title, QString p, int glyph) {
        static const QHash<QString, QString> names{
            {"This PC", "pc"},     {"Home", "home"},      {"Desktop", "desk"},
            {"Documents", "docs"}, {"Downloads", "down"}, {"Pictures", "pics"},
            {"Music", "music"},    {"Videos", "vids"},    {"Recycle Bin", "trash"}};
        auto icon = names.contains(title) ? art(names[title], blueInk())
                    : glyph == 0xe734     ? art("star")
                                          : symbol(glyph, blueInk());
        auto i = new QListWidgetItem(icon, title, places);
        i->setData(Qt::UserRole, p);
        i->setToolTip(native(p));
    };
    place("This PC", "::pc", 0xe80f);
    place("Home", QDir::homePath(), 0xe80f);
    for (auto id : {QStandardPaths::DesktopLocation, QStandardPaths::DocumentsLocation,
                    QStandardPaths::DownloadLocation, QStandardPaths::PicturesLocation,
                    QStandardPaths::MusicLocation, QStandardPaths::MoviesLocation}) {
        auto p = QStandardPaths::writableLocation(id);
        if (!p.isEmpty())
            place(base(p), p, 0xe8b7);
    }
    place("Network", "shell:NetworkPlacesFolder", 0xe968);
    place("Recycle Bin", "shell:RecycleBinFolder", 0xe74d);
    favorites->addAction("Favorites bar", [this] { pin({active->path()}); })
        ->setToolTip("Pin current folder");
    if (pins.isEmpty()) {
        auto hint = new QLabel("Drop folders here to pin them");
        hint->setObjectName("hint");
        favorites->addWidget(hint);
    }
    for (auto& p : pins) {
        place(base(p), p, 0xe734);
        auto a = favorites->addAction(base(p), [this, p] { showPath(p); });
        a->setToolTip(native(p));
    }
    favorites->addWidget(spacer());
    auto m = menuButton(favorites, "Favorites", "star");
    m->addAction("Pin current folder", [this] { pin({active->path()}); });
    for (auto& p : pins)
        m->addAction("Remove " + base(p), [this, p] {
            pins.removeAll(p);
            QTimer::singleShot(0, this, &Window::rebuildLinks);
        });
    auto quick = menuButton(favorites, "Quick access", "gold");
    for (int n = 0; n < places->count(); ++n) {
        auto i = places->item(n);
        quick->addAction(i->icon(), i->text(), [this, n] { places->itemClicked(places->item(n)); });
    }
}
void Window::setupMenus() {
    auto file = menuButton(top, "File"), edit = menuButton(top, "Edit"), tools = menuButton(top, "Tools"),
         settings = menuButton(top, "Settings");
    top->addWidget(spacer());
    auto view = menuButton(top, "View");
    auto beforeSort = top->addSeparator();
    auto sort = menuButton(top, "Sort");
    auto folder = menuButton(top, "Folder");
    top->addSeparator();
    auto layout = menuButton(top, "Layout");
    auto beforeCut = top->addSeparator();
    auto add = [this](QMenu* m, QString name, QString key, int glyph, std::function<void()> fn) {
        auto a = new QAction(name, this);
        a->setIcon(commandArt(name, glyph));
        QList<QKeySequence> keys;
        for (auto& s : prefs.value("shortcuts/" + name, key).toString().split('|', Qt::SkipEmptyParts))
            keys.append(QKeySequence(s));
        a->setShortcuts(keys);
        connect(a, &QAction::triggered, this, fn);
        addAction(a);
        m->addAction(a);
        actions[name] = a;
        return a;
    };
    auto toggle = [&](QMenu* m, QString name, QString keys, int glyph, bool state,
                      std::function<void(bool)> fn) {
        auto a = add(m, name, keys, glyph, [] {});
        a->setCheckable(true);
        a->setChecked(state);
        connect(a, &QAction::triggered, this, fn);
        return a;
    };
    auto selected = [this] { return active->selected(); };
    auto first = [selected] { return selected().value(0); };
    add(file, "New window", "Ctrl+N", 0xe78b,
        [this] { QProcess::startDetached(QCoreApplication::applicationFilePath(), {active->path()}); });
    add(file, "New tab", "Ctrl+T", 0xe710, [this] {
        Tab t;
        t.spec.path = active->path();
        active->add(t);
    });
    add(file, "Reopen closed tab", "Ctrl+Shift+T", 0, [this] {
        if (!active->closed.isEmpty())
            active->add(active->closed.takeFirst());
    });
    add(file, "Close tab", "Ctrl+W", 0xe711, [this] { active->closeTab(active->current); });
    for (int delta : {1, -1})
        add(file, delta == 1 ? "Next tab" : "Previous tab", delta == 1 ? "Ctrl+Tab" : "Ctrl+Shift+Tab", 0,
            [this, delta] {
                int n = int(active->states.size());
                active->switchTab((active->current + delta + n) % n);
            });
    file->addSeparator();
    add(file, "New folder", "Ctrl+Shift+N|F7", 0xe8f4, [this] { create(true); });
    add(file, "New file", "Ctrl+Alt+N", 0xe8a5, [this] { create(false); });
    add(file, "Properties", "Alt+Return", 0xe946, [this, first] {
        auto p = first();
        shellVerb(this, p.isEmpty() ? active->path() : p, "properties");
    });
    add(file, "Open in terminal", "Ctrl+Alt+T", 0xe756, [this] {
        if (!QProcess::startDetached("wt.exe", {"-d", native(active->path())}))
            QProcess::startDetached("cmd.exe", {}, active->path());
    });
    add(file, "Exit", "Alt+F4", 0, [this] { close(); });
    add(edit, "Undo", "Ctrl+Z", 0xe7a7, [this] { undoJob(false); });
    add(edit, "Redo", "Ctrl+Y|Ctrl+Shift+Z", 0xe7a6, [this] { undoJob(true); });
    edit->addSeparator();
    for (bool cut : {true, false})
        add(edit, cut ? "Cut" : "Copy", cut ? "Ctrl+X" : "Ctrl+C", cut ? 0xe8c6 : 0xe8c8, [selected, cut] {
            auto paths = selected();
            if (!paths.isEmpty())
                clipboardFiles(paths, cut);
        });
    add(edit, "Paste", "Ctrl+V", 0xe77f, [this] {
        auto m = qApp->clipboard()->mimeData();
        auto paths = localFiles(m);
        bool move = isCut(m);
        if (move && QMessageBox::question(this, "Paste", "Move the cut items here?") != QMessageBox::Yes)
            return;
        transfer(paths, active->path(), move);
    });
    add(edit, "Copy path", "Ctrl+Shift+C", 0, [selected] {
        auto list = selected();
        for (auto& p : list)
            p = QString('"') + native(p) + '"';
        if (!list.isEmpty())
            qApp->clipboard()->setText(list.join("\r\n"));
    });
    for (bool move : {false, true})
        add(edit, move ? "Move" : "Copy Files",
            winKeys ? ""
            : move  ? "F6"
                    : "F5",
            move ? 0xe8de : 0xe8c8, [this, selected, move] {
                auto list = selected();
                if (list.isEmpty())
                    return;
                auto dest = dual && !other()->isPC()
                                ? other()->path()
                                : QFileDialog::getExistingDirectory(this, "Destination", active->path());
                transfer(list, dest, move);
            });
    add(edit, "Rename", "F2", 0xe8ac, [this] { renameItems(); });
    add(edit, "Delete", "Del|Ctrl+D", 0xe74d, [this] { removeItems(false); });
    add(edit, "Delete permanently", "Shift+Del", 0, [this] { removeItems(true); });
    add(edit, "Select all", "Ctrl+A", 0, [this] { active->table->selectAll(); });
    add(edit, "Select by pattern", "", 0, [this] {
        auto pattern =
            QInputDialog::getText(this, "Select by pattern", "Wildcard", QLineEdit::Normal, "*.txt");
        if (pattern.isEmpty())
            return;
        auto re = QRegularExpression::fromWildcard(pattern);
        QStringList paths;
        for (auto& i : std::as_const(active->model->dataSet.items))
            if (!i.depth && re.match(i.name).hasMatch())
                paths.append(i.path);
        active->pick(paths);
    });
    add(view, "Flat view", "", 0, [this] {
        auto& s = active->tab().spec;
        bool flat = s.recursive && s.query == "kind:file";
        s.recursive = !flat;
        s.query = flat ? "" : "kind:file";
        search->setText(s.query);
        active->refresh(false);
    });
    add(tools, "Calculate folder sizes", "", 0, [this] { calculateSizes(); });
    add(file, "Save tab group…", "", 0, [this] {
        auto name = QInputDialog::getText(this, "Save tabs", "Group name");
        if (name.isEmpty())
            return;
        QVariantList list;
        for (auto& t : active->states)
            list.append(t.save());
        groups[name] = list;
    });
    add(edit, "Invert selection", "Ctrl+I", 0, [this] {
        auto m = active->model;
        if (m->rowCount())
            active->table->selectionModel()->select(
                QItemSelection(m->index(0, 0), m->index(m->rowCount() - 1, m->columnCount() - 1)),
                QItemSelectionModel::Toggle);
    });
    add(view, "Automatic media view", "", 0xeb9f, [this] { active->format(0); });
    add(view, "Extra large thumbnails", "Ctrl+Shift+1", 0xe8a9, [this] { active->format(2, 256); });
    add(view, "Medium thumbnails", "Ctrl+Shift+3", 0xe80a, [this] { active->format(2, 132); });
    add(view, "Large thumbnails", "Ctrl+Shift+2", 0xe8a9, [this] { active->format(2, 180); });
    add(view, "Small thumbnails", "Ctrl+Shift+4", 0xe80a, [this] { active->format(2, 96); });
    add(view, "Details", "Ctrl+Shift+6", 0xe8fd, [this] { active->format(1); });
    add(view, "Fit columns", "Ctrl++", 0, [this] {
        if (!active->model->dataSet.grid)
            active->table->resizeColumnsToContents();
    });
    view->addSeparator();
    toggle(view, "Hidden items", "Ctrl+H", 0, hidden, [this](bool b) {
        hidden = b;
        fs->setFilter(QDir::AllDirs | QDir::Drives | QDir::NoDotAndDotDot |
                      (hidden ? QDir::Hidden : QDir::Filters{}));
        refresh();
    });
    toggle(view, "File extensions", "", 0, extensions, [this](bool b) {
        extensions = b;
        refresh();
    });
    toggle(view, "Item checkboxes", "", 0, checks, [this](bool b) {
        checks = b;
        refresh();
    });
    toggle(view, "Compact rows", "", 0, compact, [this](bool b) {
        compact = b;
        prefs.setValue("rowHeight", b ? 22 : 28);
        refresh();
    });
    add(view, "Slideshow", "F9", 0xe8b2, [this] { preview->slideshow(active); });
    for (auto pair : QList<QPair<QString, int>>{{"Name", 0},
                                                {"Size", 1},
                                                {"Type", 2},
                                                {"Date modified", 3},
                                                {"Attributes", 4},
                                                {"Location", 5},
                                                {"Date created", 6},
                                                {"Extension", 7}})
        add(sort, "Sort by " + pair.first, "", 0, [this, pair] {
            auto& s = active->tab().spec;
            s.sort = pair.second;
            s.desc = false;
            active->format();
        });
    add(sort, "Reverse order", "", 0, [this] {
        auto& s = active->tab().spec;
        s.desc = !s.desc;
        active->format();
    });
    auto group = sort->addMenu("Group by");
    for (int n : {0, 2, 3, 1, 4})
        group->addAction(QStringList{"None", "Size", "Type", "Date modified", "Name"}[n], [this, n] {
            active->tab().spec.group = n;
            active->format();
        });
    add(folder, "Location", "Ctrl+L|Alt+D|F4", 0xe8b7, [this] { active->focusAddress(); });
    add(folder, "Back", "Alt+Left", 0xe72b, [this] { active->go(-1); });
    add(folder, "Forward", "Alt+Right", 0xe72a, [this] { active->go(1); });
    add(folder, "Up", "Alt+Up", 0xe74a, [this] { active->up(); });
    add(folder, "Refresh", winKeys ? "F5|Ctrl+R" : "Ctrl+R", 0xe72c, [this] {
        active->cache.clear();
        active->refresh();
    });
    add(folder, "Pin folder", "", 0xe734, [this] { pin({active->path()}); });
    auto drives = folder->addMenu("This PC");
    connect(drives, &QMenu::aboutToShow, this, [this, drives] {
        drives->clear();
        drives->addAction("Home and drives…", this, &Window::home);
        for (auto& drive : QDir::drives()) {
            auto root = drive.absoluteFilePath();
            drives->addAction(style()->standardIcon(QStyle::SP_DriveHDIcon), native(root),
                              [this, root] { active->navigate(root); });
        }
    });
    add(folder, "Find", "Ctrl+F|Ctrl+E|F3|*", 0xe721, [this] {
        search->setFocus();
        search->selectAll();
    });
    add(folder, "Save search…", "", 0, [this] {
        if (search->text().isEmpty())
            return;
        auto name = QInputDialog::getText(this, "Save search", "Name", QLineEdit::Normal, search->text());
        if (!name.isEmpty())
            queries[name] = QStringList{active->path(), search->text()};
    });
    toggle(layout, "Navigation pane", "Ctrl+Shift+B", 0xe700, !side->isHidden(),
           [this](bool b) { side->setVisible(b); });
    add(layout, "Reveal in tree", "Ctrl+Shift+E", 0, [this] {
        side->show();
        actions["Navigation pane"]->setChecked(true);
        auto idx = fs->index(active->path());
        tree->setCurrentIndex(idx);
        tree->scrollTo(idx);
    });
    toggle(layout, "Dual panes", "Ctrl+Shift+D", 0xe89f, dual, [this](bool b) { setDual(b); });
    toggle(layout, "Stack vertically", "", 0xe8a0, split->orientation() == Qt::Vertical, [this](bool b) {
        split->setOrientation(b ? Qt::Vertical : Qt::Horizontal);
        split->setSizes({500, 500});
    });
    add(layout, "Switch pane", winKeys ? "F6" : "", 0, [this] {
        if (dual)
            other()->focusList();
    });
    add(layout, "Swap folders", "Ctrl+U", 0, [this] {
        QString a = left->path(), b = right->path();
        left->navigate(b, 0, true);
        right->navigate(a, 0, true);
    });
    auto link = toggle(layout, "Link navigation", "", 0xe71b, false, [this](bool b) {
        if (b)
            setDual(true);
        linkLeft = b ? left->path() : "";
        linkRight = b ? right->path() : "";
    });
    connect(layout, &QMenu::aboutToShow, this, [this, link] { link->setChecked(!linkLeft.isEmpty()); });
    for (bool d : {false, true})
        toggle(layout, d ? "Details pane" : "Preview pane", d ? "Alt+Shift+P" : "Alt+P", 0xe8a1,
               !preview->isHidden() && d == details, [this, d](bool b) {
                   details = d;
                   actions[d ? "Preview pane" : "Details pane"]->setChecked(false);
                   preview->setVisible(b);
                   if (b)
                       updatePreview();
                   else
                       preview->showItem({}, false);
               });
    toggle(layout, "Favorites bar", "", 0, prefs.value("favorites", true).toBool(),
           [this](bool b) { favorites->setVisible(b); });
    toggle(layout, "Command bar", "", 0, prefs.value("commands", true).toBool(),
           [this](bool b) { commands->setVisible(b); });
    add(layout, "Maximize", "F11", 0, [this] {
        if (isMaximized())
            showNormal();
        else
            showMaximized();
    });
    add(tools, "Compare and sync…", "", 0xe895, [this] { compare(); });
    add(tools, "Find duplicates", "", 0xe721, [this] { analyze(true); });
    add(tools, "Folder size", "", 0, [this] { analyze(false); });
    add(tools, "Recovery folder", "", 0xe8b7, [this] {
        auto root = recoveryFolder();
        if (QDir().mkpath(root))
            active->navigate(root);
    });
    add(tools, "SHA-256 checksum", "", 0, [this, first] {
        auto p = first();
        if (!p.isEmpty())
            runTask("Calculating checksum", [p](Stop stop) { return digest(p, stop); });
    });
    add(tools, "Saved items", "", 0xe8b7, [this] { saved(); });
    add(tools, "Folder graph", "Ctrl+G", 0xe8f1, [this] { graph(); });
    auto archives = tools->addMenu("Archives");
    for (bool rar : {false, true})
        for (bool extract : {false, true})
            add(archives, QString(extract ? "Extract " : "Create ") + (rar ? "RAR" : "ZIP"), "", 0xf012,
                [this, extract, rar] { archiveItems(extract, rar); });
    auto appearance = settings->addMenu("Appearance");
    for (QString name : {"Light", "Dark", "System", "Space"})
        appearance->addAction(name, [this, name] { setTheme(name); });
    toggle(settings, "Remember folder views", "", 0, remember, [this](bool b) { remember = b; });
    toggle(settings, "Queue file operations", "", 0, serial, [this](bool b) { serial = b; });
    toggle(settings, "Track recent files", "", 0, track, [this](bool b) {
        track = b;
        if (!b)
            recent.clear();
    });
    toggle(settings, "Windows F5 and F6 keys (restart)", "", 0, winKeys, [this](bool b) { winKeys = b; });
    add(settings, "Preferences…", "", 0xe713, [this] { preferences(); });
    add(settings, "Customize…", "Ctrl+,", 0xe713, [this] { customize(); });
    add(settings, "Keyboard and mouse", "F1", 0xe897, [this] { customize(); });
    for (QString s : {"Details", "Large thumbnails", "Navigation pane", "Dual panes", "Preview pane", "Cut",
                      "Copy", "Paste"}) {
        auto source = actions[s];
        auto a = new QAction(source->icon(), s, top);
        if (s == "Details" || s == "Large thumbnails")
            top->insertAction(beforeSort, a);
        else if (s == "Cut" || s == "Copy" || s == "Paste")
            top->addAction(a);
        else
            top->insertAction(beforeCut, a);
        if (s == "Details" || s == "Large thumbnails")
            a->setCheckable(true);
        source->setProperty("topButton", true);
        a->setVisible(prefs.value("buttons/" + s, true).toBool());
        a->setToolTip(s);
        connect(source, &QAction::enabledChanged, a, &QAction::setEnabled);
        connect(a, &QAction::triggered, source, &QAction::trigger);
        auto b = qobject_cast<QToolButton*>(top->widgetForAction(a));
        b->setToolButtonStyle(Qt::ToolButtonIconOnly);
        if (source->isCheckable()) {
            a->setCheckable(true);
            a->setChecked(source->isChecked());
            connect(source, &QAction::toggled, a, &QAction::setChecked);
        }
    }
    top->addWidget(spacer());
    top->addWidget(search);
    for (QString name : {"Copy Files", "Move", "Rename", "New folder", "Delete", "Archive Files",
                         "Properties", "Slideshow", "Keyboard and mouse"}) {
        if (name == "Archive Files") {
            auto m = menuButton(commands, name, "zip");
            archiveButton = qobject_cast<QToolButton*>(m->parentWidget());
            archiveButton->setIcon(art("zip", QColor("#cd9631")));
            m->addActions(archives->actions());
            continue;
        }
        auto a = actions[name];
        if (name == "Keyboard and mouse")
            commands->addWidget(spacer());
        if (name == "New folder")
            a->setIconText("New Folder");
        commands->addAction(a);
        if (name == "New folder") {
            auto b = qobject_cast<QToolButton*>(commands->widgetForAction(a));
            auto menu = new QMenu(b);
            menu->addAction(actions.value("New folder"));
            menu->addAction(actions.value("New file"));
            b->setMenu(menu);
            b->setPopupMode(QToolButton::MenuButtonPopup);
        }
        a->setProperty("toolbar", true);
        commands->widgetForAction(a)->setVisible(prefs.value("buttons/" + name, true).toBool());
        if (name == "Keyboard and mouse")
            a->setIconText("Help");
        if (name == "Rename" || name == "Delete")
            commands->addSeparator();
    }
}
void Window::closeEvent(QCloseEvent* e) {
    if (!running.isEmpty()) {
        e->ignore();
        jobText->setText("Wait for active jobs or cancel them here before closing.");
        return;
    }
    left->save();
    right->save();
    prefs.setValue("geometry", saveGeometry());
    prefs.setValue("split", split->saveState());
    prefs.setValue("outer", outer->saveState());
    prefs.setValue("sidebar", !side->isHidden());
    prefs.setValue("preview", !preview->isHidden());
    prefs.setValue("details", details);
    prefs.setValue("rightActive", active == right);
    prefs.setValue("favorites", !favorites->isHidden());
    prefs.setValue("commands", !commands->isHidden());
    prefs.setValue("dual", dual);
    prefs.setValue("hidden", hidden);
    prefs.setValue("extensions", extensions);
    prefs.setValue("compact", compact);
    prefs.setValue("checks", checks);
    prefs.setValue("theme", theme);
    prefs.setValue("classic", theme == "Space");
    prefs.setValue("track", track);
    prefs.setValue("remember", remember);
    prefs.setValue("serial", serial);
    prefs.setValue("windowsKeys", winKeys);
    prefs.setValue("pins", pins);
    prefs.setValue("recent", recent);
    prefs.setValue("groups", groups);
    prefs.setValue("queries", queries);
    prefs.setValue("collections", collections);
    prefs.setValue("labels", labels);
    prefs.sync();
    QMainWindow::closeEvent(e);
}
void Window::transfer(QStringList paths, QString dest, bool move) {
    if (dest.isEmpty() || dest == "::pc" || paths.isEmpty())
        return;
    Batch job;
    for (auto& p : paths) {
        auto target = join(dest, base(p));
        if (move && p.compare(target, Qt::CaseInsensitive) == 0)
            continue;
        job.append({move ? Action::Move : Action::Copy, p, target});
    }
    submit(job);
}
void Window::submit(Batch job, int history) {
    if (job.isEmpty())
        return;
    if (serial && !running.isEmpty() && !history) {
        queue.enqueue(job);
        jobText->setText(QString("%1 queued").arg(queue.size()));
        return;
    }
    Stop stop = token();
    running.append(stop);
    statusBar()->show();
    jobText->setText(QString("Processing %1 items…").arg(job.size()));
    auto hwnd = winId();
    background(
        this, pools->jobs, [job, stop, hwnd] { return perform(job, stop, hwnd); },
        [this, stop, history, job](Result r) {
            if (!r.inverse.isEmpty()) {
                auto& stack = history == 1 ? redo : undo;
                stack.append(r.inverse);
                if (stack.size() > 50)
                    stack.removeFirst();
            }
            if (!history && r.completed)
                redo.clear();
            if (r.recycleUnavailable && !r.completed && queue.isEmpty() &&
                QMessageBox::question(
                    this, "Recycle Bin unavailable",
                    "Keep these items in the app’s Recovery folder instead? They will remain there until you "
                    "restore or permanently delete them. Open Tools → Recovery folder to review them.",
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) {
                auto fallback = recoveryMoves(job, recoveryFolder());
                if (!fallback.isEmpty()) {
                    jobDone(stop);
                    submit(fallback, history);
                    return;
                }
                r.error = "Recovery requires items on the same drive as the recovery folder and outside it.";
            }
            if (history && !r.completed)
                (history == 1 ? undo : redo).append(job);
            jobDone(stop);
            refresh();
            if (!r.error.isEmpty())
                QMessageBox::warning(this, "File operation", r.error);
        });
}
void Window::undoJob(bool forward) {
    auto& stack = forward ? redo : undo;
    if (!running.isEmpty() || stack.isEmpty())
        return;
    submit(stack.takeLast(), forward ? 2 : 1);
}
void Window::jobDone(Stop s) {
    running.removeAll(s);
    if (running.isEmpty()) {
        statusBar()->hide();
        if (!queue.isEmpty())
            submit(queue.dequeue());
    } else
        jobText->setText(QString("%1 active jobs").arg(running.size()));
}
void Window::runTask(QString title, std::function<QString(Stop)> fn, std::function<void(QString)> done) {
    auto stop = token();
    running.append(stop);
    jobText->setText(title + "…");
    statusBar()->show();
    background(
        this, pools->analysis, [fn, stop] { return fn(stop); },
        [this, stop, title, done](QString msg) {
            jobDone(stop);
            if (*stop)
                return;
            if (done)
                done(msg);
            else if (!msg.isEmpty()) {
                QMessageBox d(QMessageBox::Information, title, msg, QMessageBox::Ok, this);
                d.setTextInteractionFlags(Qt::TextSelectableByMouse);
                d.exec();
            }
        });
}
void Window::removeItems(bool permanent) {
    auto paths = active->selected();
    if (paths.isEmpty())
        return;
    if (prefs.value(permanent ? "confirmPerm" : "confirmTrash", true).toBool() &&
        QMessageBox::question(this, "Delete",
                              QString(permanent ? "Permanently delete %1 items? This cannot be undone."
                                                : "Send %1 items to the Recycle Bin?")
                                  .arg(paths.size()),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    Batch job;
    for (auto& p : paths)
        job.append({permanent ? Action::Erase : Action::Recycle, p, {}});
    submit(job);
}
void Window::create(bool folder) {
    auto name = QInputDialog::getText(this, folder ? "New folder" : "New file", "Name", QLineEdit::Normal,
                                      folder ? "New folder" : "New file.txt");
    if (name.isEmpty() || name.contains(QRegularExpression(R"([\\/:*?"<>|])")) || name == ".." || name == ".")
        return;
    auto path = join(active->path(), name);
    runTask(
        "Create",
        [path, folder](Stop stop) {
            if (*stop)
                return QString();
            QFile f(path);
            bool ok = folder ? QDir().mkdir(path) : f.open(QIODevice::WriteOnly | QIODevice::NewOnly);
            f.close();
            return ok ? QString::number(QFileInfo(path).lastModified().toMSecsSinceEpoch()) : QString();
        },
        [this, path](QString stamp) {
            if (stamp.isEmpty()) {
                QMessageBox::warning(this, "Create", "Could not create " + native(path));
                return;
            }
            undo.append(Batch{{Action::Recycle, path, {}, {}, stamp.toLongLong()}});
            redo.clear();
            refresh();
        });
}
void Window::renameItems() {
    auto paths = active->selected();
    if (paths.isEmpty())
        return;
    if (paths.size() == 1) {
        auto idx = active->table->currentIndex();
        if (!active->model->dataSet.grid)
            idx = idx.siblingAtColumn(0);
        if (!idx.isValid() || !active->table->selectionModel()->isSelected(idx)) {
            active->pick(paths);
            idx = active->table->currentIndex();
        }
        active->table->edit(idx);
        return;
    }
    QDialog d(this);
    d.setWindowTitle("Rename files");
    auto form = new QFormLayout(&d);
    QLineEdit find, replacement;
    QCheckBox regex("Regular expression"), number("Prefix with numbers");
    QComboBox mode;
    mode.addItems({"Keep case", "lowercase", "UPPERCASE"});
    form->addRow("Find", &find);
    form->addRow("Replace with", &replacement);
    form->addRow(&regex);
    form->addRow(&number);
    form->addRow("Case", &mode);
    QListWidget list;
    form->addRow(&list);
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(&buttons);
    Batch batch;
    auto update = [&] {
        list.clear();
        batch.clear();
        int n = 0;
        QSet<QString> seen;
        bool valid = true;
        auto re = QRegularExpression(find.text());
        if (regex.isChecked() && !re.isValid())
            valid = false;
        for (auto& p : paths) {
            QString old = base(p), next = old;
            if (!find.text().isEmpty() && valid) {
                if (regex.isChecked())
                    next.replace(re, replacement.text());
                else
                    next.replace(find.text(), replacement.text());
            }
            if (mode.currentIndex() == 1)
                next = next.toLower();
            if (mode.currentIndex() == 2)
                next = next.toUpper();
            if (number.isChecked())
                next = QString("%1 ").arg(++n, 3, 10, QChar('0')) + next;
            auto to = join(QFileInfo(p).absolutePath(), next);
            if (next.isEmpty() || next == "." || next == ".." ||
                next.contains(QRegularExpression(R"([\\/:*?"<>|])")) || seen.contains(to.toLower()))
                valid = false;
            seen.insert(to.toLower());
            if (next != old)
                batch.append({Action::Rename, p, to});
            list.addItem(old + "   →   " + next);
        }
        buttons.button(QDialogButtonBox::Ok)->setEnabled(valid && !batch.isEmpty());
    };
    for (auto field : {&find, &replacement})
        connect(field, &QLineEdit::textChanged, &d, update);
    for (auto check : {&regex, &number})
        connect(check, &QCheckBox::toggled, &d, update);
    connect(&mode, &QComboBox::currentIndexChanged, &d, update);
    connect(&buttons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    update();
    d.resize(540, 430);
    if (d.exec())
        submit(batch);
}
void Window::archiveItems(bool extract, bool rar) {
    auto paths = active->selected();
    if (paths.isEmpty())
        return;
    QString out;
    if (extract)
        out = QFileDialog::getExistingDirectory(this, "Extract to", active->path());
    else
        out = QFileDialog::getSaveFileName(
            this, "Create archive", join(active->path(), base(paths.first()) + (rar ? ".rar" : ".zip")));
    if (out.isEmpty())
        return;
    runTask("Archive", [=](Stop s) { return archive(paths, out, extract, rar, s); });
}
void Window::fileMenu(QPoint pt) {
    QMenu menu;
    auto paths = active->selected();
    auto p = paths.value(0);
    auto entries = [&](QStringList list) {
        for (auto& k : list)
            menu.addAction(actions[k]);
    };
    if (p.isEmpty()) {
        entries({"New folder", "New file", "Paste", "Refresh", "Properties"});
        menu.exec(pt);
        return;
    }
    menu.addAction("Open", [this] { active->open(active->table->currentIndex()); });
    menu.addAction("Open with…", [this, p] { shellVerb(this, p, "openas"); });
    menu.addAction("Show in Windows Explorer",
                   [p] { QProcess::startDetached("explorer.exe", {"/select,", native(p)}); });
    menu.addSeparator();
    entries({"Cut", "Copy", "Copy path", "Copy Files", "Move", "Rename", "Delete"});
    menu.addAction("Duplicate", [this, paths] { transfer(paths, active->path(), false); });
    menu.addAction("Create shortcut", [this, p] {
        auto dest = join(active->path(), base(p) + " - Shortcut.lnk");
        if (QFileInfo::exists(dest) || !shortcut(p, dest))
            QMessageBox::warning(this, "Shortcut", "Could not create shortcut.");
    });
    menu.addSeparator();
    menu.addAction("Pin to favorites", [this, paths] { pin(paths); });
    auto set = menu.addMenu("Add to collection");
    auto save = [this, paths](QString name) {
        if (name.isEmpty())
            return;
        auto list = collections[name].toStringList() + paths;
        list.removeDuplicates();
        collections[name] = list;
    };
    set->addAction("New collection…",
                   [this, save] { save(QInputDialog::getText(this, "Collection", "Name")); });
    for (auto& k : collections.keys())
        set->addAction(k, [save, k] { save(k); });
    menu.addAction("Color label…", [this, paths] {
        auto c = QColorDialog::getColor(Qt::blue, this);
        if (c.isValid())
            for (auto& path : paths)
                labels[path] = c.name();
        refresh();
    });
    menu.addAction("Clear label", [this, paths] {
        for (auto& path : paths)
            labels.remove(path);
        refresh();
    });
    entries({"SHA-256 checksum", "Properties"});
    menu.addAction("Windows menu…", [this, p, pt] { shellMenu(this, p, pt); });
    menu.exec(pt);
}
void Window::analyze(bool dup) {
    auto path = active->path();
    if (!dup) {
        auto i = active->model->item(active->table->currentIndex());
        if (i && i->dir())
            path = i->path;
        runTask("Folder size", [path](Stop stop) { return folderStats(path, stop); });
        return;
    }
    runTask(
        "Finding duplicates", [path](Stop stop) { return duplicates(path, stop).join('\n'); },
        [this](QString results) {
            if (results.isEmpty()) {
                QMessageBox::information(this, "Duplicates", "No duplicate files found.");
                return;
            }
            QDialog d(this);
            d.setWindowTitle("Duplicate groups · double-click to reveal");
            auto col = new QVBoxLayout(&d);
            auto list = new QListWidget;
            col->addWidget(list);
            list->addItems(results.split('\n'));
            connect(list, &QListWidget::itemDoubleClicked, &d, [&](QListWidgetItem* i) {
                if (!i->text().isEmpty()) {
                    showPath(i->text());
                    d.accept();
                }
            });
            d.resize(730, 460);
            d.exec();
        });
}
void Window::compare() {
    auto from = active->path(), dest = other()->path();
    if (!dual || from.compare(dest, Qt::CaseInsensitive) == 0) {
        QMessageBox::information(this, "Compare", "Open two different folders.");
        return;
    }
    auto stop = token();
    running.append(stop);
    statusBar()->show();
    jobText->setText("Comparing folders…");
    background(
        this, pools->analysis,
        [from, dest, stop] {
            Spec s;
            s.path = from;
            s.view = 1;
            auto a = scanFolder(s, stop);
            s.path = dest;
            auto b = scanFolder(s, stop);
            return qMakePair(a, b);
        },
        [this, stop, dest, from](QPair<Listing, Listing> result) {
            jobDone(stop);
            if (*stop)
                return;
            if (!result.first.error.isEmpty() || !result.second.error.isEmpty()) {
                QMessageBox::warning(this, "Compare", "Unable to read both folders.");
                return;
            }
            QHash<QString, Item> targets;
            for (auto& i : result.second.items)
                targets[i.name.toLower()] = i;
            QDialog d(this);
            d.setWindowTitle("Review changes");
            auto col = new QVBoxLayout(&d);
            col->addWidget(new QLabel(native(from) + "   →   " + native(dest)));
            auto list = new QListWidget;
            col->addWidget(list);
            for (auto& i : result.first.items) {
                if (i.dir() || i.link())
                    continue;
                auto target = targets.value(i.name.toLower());
                bool missing = target.name.isEmpty();
                if (target.dir() || target.link() ||
                    (!missing && i.time == target.time && i.size == target.size))
                    continue;
                auto row = new QListWidgetItem(QString(missing                ? "New"
                                                       : i.time > target.time ? "Newer"
                                                                              : "Different") +
                                                   "   ·   " + i.name,
                                               list);
                row->setData(Qt::UserRole, i.path);
                row->setCheckState(missing || i.time > target.time ? Qt::Checked : Qt::Unchecked);
            }
            if (!list->count()) {
                QMessageBox::information(this, "Compare", "No source changes to copy.");
                return;
            }
            auto apply = new QPushButton("Copy checked files");
            col->addWidget(apply);
            connect(apply, &QPushButton::clicked, &d, &QDialog::accept);
            d.resize(600, 420);
            if (!d.exec())
                return;
            QStringList files;
            for (int n = 0; n < list->count(); ++n)
                if (list->item(n)->checkState() == Qt::Checked)
                    files.append(list->item(n)->data(Qt::UserRole).toString());
            transfer(files, dest, false);
        });
}
void Window::saved() {
    QDialog d(this);
    d.setWindowTitle("Saved items");
    auto col = new QVBoxLayout(&d);
    auto list = new QTreeWidget;
    list->setHeaderHidden(true);
    col->addWidget(list);
    auto section = [list](QString title) {
        auto i = new QTreeWidgetItem(list, {title});
        i->setExpanded(true);
        return i;
    };
    auto files = [](QTreeWidgetItem* root, QStringList paths) {
        for (auto& p : paths) {
            auto i = new QTreeWidgetItem(root, {native(p)});
            i->setData(0, Qt::UserRole, p);
        }
    };
    auto r = section("Recent files"), q = section("Searches"), c = section("Collections"),
         g = section("Tab groups");
    files(r, recent);
    for (auto& name : queries.keys())
        new QTreeWidgetItem(q, {name});
    for (auto& name : groups.keys())
        new QTreeWidgetItem(g, {name});
    for (auto& name : collections.keys())
        files(new QTreeWidgetItem(c, {name}), collections[name].toStringList());
    auto buttons = new QHBoxLayout;
    col->addLayout(buttons);
    auto use = new QPushButton("Open");
    auto remove = new QPushButton("Remove reference");
    buttons->addWidget(use);
    buttons->addWidget(remove);
    auto openItem = [&] {
        auto i = list->currentItem();
        if (!i || !i->parent())
            return;
        auto parent = i->parent();
        auto name = i->text(0);
        if (parent == q) {
            auto pair = queries[name].toStringList();
            active->navigate(pair.value(0));
            active->tab().spec.query = pair.value(1);
            active->tab().spec.recursive = true;
            search->setText(pair.value(1));
            active->refresh(false);
        } else if (parent == g) {
            for (auto& v : groups[name].toList())
                active->add(Tab::load(v.toMap()));
        } else if (parent == c) {
            i->setExpanded(!i->isExpanded());
            return;
        } else {
            auto path = i->data(0, Qt::UserRole).toString();
            if (QFileInfo(path).isDir())
                active->navigate(path);
            else
                open(path);
        }
        d.accept();
    };
    connect(list, &QTreeWidget::itemDoubleClicked, &d, openItem);
    connect(use, &QPushButton::clicked, &d, openItem);
    connect(remove, &QPushButton::clicked, &d, [&] {
        auto i = list->currentItem();
        if (!i || !i->parent())
            return;
        auto parent = i->parent();
        auto name = i->text(0);
        auto p = i->data(0, Qt::UserRole).toString();
        if (parent == q)
            queries.remove(name);
        else if (parent == g)
            groups.remove(name);
        else if (parent == c)
            collections.remove(name);
        else if (parent == r)
            recent.removeAll(p);
        else {
            auto k = parent->text(0);
            auto paths = collections[k].toStringList();
            paths.removeAll(p);
            collections[k] = paths;
        }
        delete i;
    });
    d.resize(630, 480);
    d.exec();
}
void Window::customize() {
    QDialog d(this);
    d.setWindowTitle("Keyboard and toolbar");
    auto col = new QVBoxLayout(&d);
    col->addWidget(new QLabel(
        "Tab switches panes. Middle-click a folder for a background tab. Shift-drag moves files."));
    auto list = new QTableWidget(int(actions.size()), 3);
    list->setHorizontalHeaderLabels({"Command", "Shortcut", "On toolbar"});
    list->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    col->addWidget(list);
    int n = 0;
    auto keys = actions.keys();
    keys.sort();
    for (auto& name : keys) {
        auto a = actions[name];
        auto nameItem = new QTableWidgetItem(name);
        nameItem->setFlags(Qt::ItemIsEnabled);
        list->setItem(n, 0, nameItem);
        auto edit = new QKeySequenceEdit(a->shortcut());
        list->setCellWidget(n, 1, edit);
        if (a->property("toolbar").toBool() || a->property("topButton").toBool()) {
            auto box = new QCheckBox;
            box->setChecked(prefs.value("buttons/" + name, true).toBool());
            list->setCellWidget(n, 2, box);
        }
        ++n;
    }
    auto apply = new QPushButton("Save changes");
    col->addWidget(apply);
    connect(apply, &QPushButton::clicked, &d, [&] {
        QSet<QKeySequence> bound;
        for (int row = 0; row < list->rowCount(); ++row) {
            auto seq = static_cast<QKeySequenceEdit*>(list->cellWidget(row, 1))->keySequence();
            if (!seq.isEmpty() && bound.contains(seq)) {
                QMessageBox::warning(&d, "Shortcut conflict", seq.toString() + " is already in use.");
                return;
            }
            bound.insert(seq);
        }
        for (int row = 0; row < list->rowCount(); ++row) {
            auto name = keys[row];
            auto a = actions[name];
            auto seq = static_cast<QKeySequenceEdit*>(list->cellWidget(row, 1))->keySequence();
            if (a->shortcut() != seq) {
                a->setShortcut(seq);
                prefs.setValue("shortcuts/" + name, seq.toString());
            }
            if (auto box = static_cast<QCheckBox*>(list->cellWidget(row, 2))) {
                prefs.setValue("buttons/" + name, box->isChecked());
                if (a->property("toolbar").toBool())
                    commands->widgetForAction(a)->setVisible(box->isChecked());
                else
                    for (auto b : top->actions())
                        if (b->text() == name)
                            b->setVisible(box->isChecked());
            }
        }
        d.accept();
    });
    d.resize(650, 610);
    d.exec();
}
void Window::preferences() {
    QDialog d(this);
    d.setWindowTitle("Preferences");
    auto form = new QFormLayout(&d);
    QMap<QString, QCheckBox*> options;
    auto box = [&](QString key, QString title, bool value) {
        auto item = new QCheckBox(title);
        form->addRow(item);
        item->setChecked(prefs.value(key, value).toBool());
        options.insert(key, item);
    };
    box("restore", "Restore tabs on startup", true);
    QMap<QString, QLineEdit*> start;
    for (auto pane : {left, right}) {
        auto key = pane->key + "/start";
        auto edit =
            new QLineEdit(native(prefs.value(key, pane == left ? QDir::homePath() : downloads()).toString()));
        auto row = new QHBoxLayout;
        row->addWidget(edit);
        row->addWidget(button(&d, 0xe8b7, "Browse", [edit, this] {
            auto dir = QFileDialog::getExistingDirectory(this, "Startup folder", edit->text());
            if (!dir.isEmpty())
                edit->setText(native(dir));
        }));
        form->addRow(pane == left ? "Left start" : "Right start", row);
        start.insert(key, edit);
    }
    box("single", "Single-click to open", false);
    box("dblUp", "Double-click empty space to go up", true);
    box("tabsAbove", "Place tabs above files (restart)", false);
    box("autoMedia", "Automatically show media thumbnails", true);
    box("foldersFirst", "List folders first", true);
    box("tips", "Show hover previews", true);
    box("live", "Refresh when files change", true);
    box("striped", "Alternate row shading", false);
    box("h24", "24-hour time", false);
    box("dec", "Decimal file sizes", false);
    box("motion", "Animate tree expansion", true);
    box("confirmTrash", "Confirm recycle", true);
    box("confirmPerm", "Confirm permanent deletion", true);
    QComboBox density;
    density.addItems({"22", "28", "34"});
    density.setCurrentText(prefs.value("rowHeight", 22).toString());
    form->addRow("Row height (pixels)", &density);
    QSpinBox fontSize;
    fontSize.setRange(9, 24);
    fontSize.setValue(QFontInfo(qApp->font()).pixelSize());
    form->addRow("Font size (pixels)", &fontSize);
    QColor accent = palette().highlight().color();
    auto choose = new QPushButton(accent.name());
    form->addRow("Selection color", choose);
    connect(choose, &QPushButton::clicked, &d, [&] {
        auto c = QColorDialog::getColor(accent, &d);
        if (c.isValid()) {
            accent = c;
            choose->setText(c.name());
        }
    });
    QDialogButtonBox buttons(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    form->addRow(&buttons);
    connect(&buttons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    d.setMinimumWidth(440);
    if (!d.exec())
        return;
    for (auto it = options.begin(); it != options.end(); ++it)
        prefs.setValue(it.key(), it.value()->isChecked());
    for (auto it = start.begin(); it != start.end(); ++it)
        if (!it.value()->text().isEmpty())
            prefs.setValue(it.key(), it.value()->text().compare("This PC", Qt::CaseInsensitive) == 0
                                         ? "::pc"
                                         : expandedPath(it.value()->text()));
    prefs.setValue("fontPixels", fontSize.value());
    prefs.setValue("rowHeight", density.currentText().toInt());
    compact = density.currentIndex() == 0;
    actions["Compact rows"]->setChecked(compact);
    decimalUnits = prefs.value("dec").toBool();
    tree->setAnimated(prefs.value("motion").toBool());
    prefs.setValue("accent", accent.name());
    QFont font("Segoe UI");
    font.setPixelSize(fontSize.value());
    qApp->setFont(font);
    setTheme(theme);
    refresh();
}

void Window::home() {
    active->navigate("::pc");
    active->focusList();
}
void Window::updateActions() {
    if (restoring)
        return;
    for (QString name :
         {"New folder", "New file", "Delete", "Delete permanently", "Rename", "Properties", "Paste",
          "Open in terminal", "Pin folder", "Find duplicates", "Folder size", "Reveal in tree", "Flat view",
          "Calculate folder sizes", "Select by pattern", "Save search…", "Slideshow", "Up"}) {
        if (auto a = actions.value(name))
            a->setEnabled(!active->isPC());
    }
    for (QString name : {"Link navigation", "Compare and sync…"})
        if (auto a = actions.value(name))
            a->setEnabled(!left->isPC() && !right->isPC());
    bool files = !active->isPC();
    bool selected = files && active->table->selectionModel()->hasSelection();
    for (QString name : {"Copy Files", "Move", "Rename", "Delete", "Delete permanently", "Cut", "Copy"})
        actions[name]->setEnabled(selected);
    if (archiveButton)
        archiveButton->setEnabled(selected);
    for (auto a : top->actions()) {
        if (a->text() == "Details")
            a->setChecked(files && !active->model->dataSet.grid);
        if (a->text() == "Large thumbnails")
            a->setChecked(files && active->model->dataSet.grid);
    }
    search->setPlaceholderText(files ? "Search " + base(active->path()) : "Search This PC shortcuts");
}
void Window::calculateSizes() {
    auto pane = active;
    auto generation = pane->stop;
    auto stop = token();
    running.append(stop);
    jobText->setText("Calculating folder sizes…");
    statusBar()->show();
    auto snapshot = pane->model->dataSet;
    auto spec = pane->tab().spec;
    background(
        this, pools->analysis,
        [snapshot, spec, stop, generation]() mutable {
            for (auto& i : snapshot.items) {
                if (*stop || *generation)
                    break;
                if (i.dir() && !i.depth && !i.link()) {
                    i.size = folderSize(i.path, stop);
                    i.measured = true;
                }
            }
            if (spec.sort == 1 && spec.group == 0 && spec.expanded.isEmpty()) {
                std::stable_sort(snapshot.items.begin(), snapshot.items.end(), [&](auto& a, auto& b) {
                    if (a.dir() != b.dir())
                        return a.dir();
                    return spec.desc ? a.size > b.size : a.size < b.size;
                });
            }
            return snapshot;
        },
        [this, pane, generation, stop](Listing listing) {
            jobDone(stop);
            if (*generation || *stop)
                return;
            pane->apply(std::move(listing), pane->selected(), pane->table->verticalScrollBar()->value());
        });
}
