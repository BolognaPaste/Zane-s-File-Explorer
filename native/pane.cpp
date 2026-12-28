#include "ui.h"
static QStringList fields{"Name", "Size",     "Type",         "Date modified",
                          "Attr", "Location", "Date created", "Extension"};
QIcon symbol(int code, QColor color) {
    QPixmap pix(40, 40);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    QFont f("Segoe Fluent Icons");
    f.setPixelSize(31);
    p.setFont(f);
    p.setPen(color);
    p.drawText(pix.rect(), Qt::AlignCenter, QString(QChar(code)));
    p.end();
    pix.setDevicePixelRatio(2);
    return QIcon(pix);
}
QToolButton* button(QWidget* parent, int code, QString tip, std::function<void()> fn) {
    auto b = new QToolButton(parent);
    b->setAutoRaise(true);
    b->setToolTip(tip);
    b->setAccessibleName(tip);
    b->setIcon(symbol(code));
    b->setIconSize({19, 19});
    b->setFocusPolicy(Qt::NoFocus);
    QObject::connect(b, &QToolButton::clicked, parent, fn);
    return b;
}
Model::Model(Pane* p) : QAbstractTableModel(p), pane(p) {}
int Model::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : dataSet.grid ? int(starts.size()) : int(dataSet.items.size());
}
int Model::columnCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : dataSet.grid ? columns : int(fields.size());
}
int Model::pos(QModelIndex idx) const {
    if (!idx.isValid() || idx.row() >= rowCount())
        return -1;
    if (!dataSet.grid)
        return idx.row();
    auto n = starts[idx.row()] + idx.column();
    return n >= starts.value(idx.row() + 1, int(dataSet.items.size())) ? -1 : n;
}
QModelIndex Model::at(int n) const {
    if (n < 0 || n >= dataSet.items.size())
        return {};
    if (!dataSet.grid)
        return index(n, 0);
    int r = int(std::upper_bound(starts.begin(), starts.end(), n) - starts.begin()) - 1;
    return index(r, n - starts[r]);
}
const Item* Model::item(QModelIndex idx) const {
    int n = pos(idx);
    return n < 0 || dataSet.items[n].depth < 0 ? nullptr : &dataSet.items[n];
}
void Model::reset(Listing next, int width, int tile) {
    beginResetModel();
    dataSet = std::move(next);
    starts.clear();
    columns = qMax(1, width / tile);
    if (dataSet.grid) {
        int n = 0;
        while (n < dataSet.items.size()) {
            starts.append(n);
            int end = n + columns;
            if (dataSet.items.at(n).depth) {
                ++n;
                continue;
            }
            ++n;
            while (n < end && n < dataSet.items.size() && !dataSet.items.at(n).depth)
                ++n;
        }
    }
    endResetModel();
}
QVariant Model::headerData(int n, Qt::Orientation o, int role) const {
    if (o == Qt::Horizontal && role == Qt::TextAlignmentRole && n == 1)
        return int(Qt::AlignRight | Qt::AlignVCenter);
    return o == Qt::Horizontal && role == Qt::DisplayRole ? fields.value(n) : QVariant();
}
QVariant Model::data(const QModelIndex& idx, int role) const {
    auto i = item(idx);
    if (!i)
        return {};
    int c = dataSet.grid ? 0 : idx.column();
    if (role == Qt::EditRole)
        return i->name;
    if (role == Qt::DisplayRole) {
        switch (c) {
        case 0:
            return !pane->w->extensions && !i->dir() && !i->ext.isEmpty()
                       ? i->name.left(i->name.size() - i->ext.size() - 1)
                       : i->name;
        case 1:
            return i->dir() && !i->measured ? QString() : bytes(i->size);
        case 2:
            return i->type();
        case 3:
        case 6: {
            auto date = QDateTime::fromMSecsSinceEpoch(c == 3 ? i->time : i->created);
            int days = int(date.date().daysTo(QDate::currentDate()));
            QString label = days == 0 ? "Today" : days == 1 ? "Yesterday" : date.toString("MMM d, yyyy");
            return label + date.toString(pane->clock24 ? ", HH:mm" : ", h:mm AP");
        }
        case 7:
            return i->ext;
        case 4:
            return i->flags();
        case 5:
            return native(QFileInfo(i->path).absolutePath());
        }
    }
    if (role == Qt::TextAlignmentRole && c == 1)
        return int(Qt::AlignRight | Qt::AlignVCenter);
    if (role == Qt::ForegroundRole && pane->w->labels.contains(i->path))
        return QColor(pane->w->labels.value(i->path).toString());
    return {};
}
Qt::ItemFlags Model::flags(const QModelIndex& i) const {
    if (!item(i))
        return Qt::NoItemFlags;
    if (item(i)->depth)
        return Qt::ItemIsEnabled;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled |
           ((!i.column() || dataSet.grid) ? Qt::ItemIsEditable : Qt::NoItemFlags);
}
static bool validName(QString name) {
    return !name.isEmpty() && name != "." && name != ".." && !name.endsWith('.') && !name.endsWith(' ') &&
           !name.contains(QRegularExpression(R"([\\/:*?"<>|])"));
}
bool Model::setData(const QModelIndex& idx, const QVariant& v, int role) {
    auto i = item(idx);
    auto name = v.toString();
    if (!i || role != Qt::EditRole || name == i->name || !validName(name))
        return false;
    auto dest = join(QFileInfo(i->path).absolutePath(), name);
    pane->w->submit({{Action::Rename, i->path, dest}});
    return true;
}
QMimeData* Model::mimeData(const QModelIndexList& indexes) const {
    auto m = new QMimeData;
    QList<QUrl> urls;
    for (auto& idx : indexes)
        if (dataSet.grid || idx.column() == 0)
            if (auto i = item(idx); i && !i->depth)
                urls.append(QUrl::fromLocalFile(i->path));
    m->setUrls(urls);
    return m;
}
class Cells : public QStyledItemDelegate {
    Pane* p;

  public:
    Cells(Pane* pane) : QStyledItemDelegate(pane), p(pane) {}
    void paint(QPainter* a, const QStyleOptionViewItem& o, const QModelIndex& idx) const override {
        auto m = p->model;
        auto i = m->item(idx);
        auto pos = m->pos(idx);
        if (pos >= 0 && m->dataSet.items.at(pos).depth < 0) {
            a->save();
            a->fillRect(o.rect, o.palette.window());
            if (idx.column() == 0) {
                auto font = o.font;
                font.setBold(true);
                a->setFont(font);
                a->setPen(o.palette.text().color());
                a->drawText(o.rect.adjusted(8, 0, -3, 0), Qt::AlignVCenter, m->dataSet.items.at(pos).name);
            }
            a->restore();
            return;
        }
        if (!i)
            return;
        bool grid = m->dataSet.grid;
        a->save();
        QRect r = o.rect;
        a->setClipRect(r);
        bool selected = o.state & QStyle::State_Selected;
        bool big = grid && !i->depth;
        auto tint = qApp->palette().highlight().color();
        if (selected || o.state & QStyle::State_MouseOver) {
            tint.setAlpha(selected ? 46 : 22);
            a->fillRect(r, tint);
            if (selected) {
                tint.setAlpha(156);
                a->setPen(tint);
                a->drawLine(r.topLeft(), r.topRight());
                a->drawLine(r.bottomLeft(), r.bottomRight());
                if (grid || !idx.column())
                    a->drawLine(r.topLeft(), r.bottomLeft());
                if (grid)
                    a->drawLine(r.topRight(), r.bottomRight());
            }
        }
        auto ink = i->dir() ? blueInk() : o.palette.text().color();
        if (p->w->labels.contains(i->path))
            ink = QColor(p->w->labels[i->path].toString());
        if (i->hidden())
            a->setOpacity(.6);
        if (!grid && idx.column()) {
            auto box = r.adjusted(5, 0, -6, 0);
            auto f = o.font;
            f.setPixelSize(qMax(12, QFontInfo(f).pixelSize() - 1));
            a->setFont(f);
            a->setPen(muted());
            auto value = idx.data().toString();
            a->drawText(box, Qt::AlignVCenter | (idx.column() == 1 ? Qt::AlignRight : Qt::AlignLeft),
                        a->fontMetrics().elidedText(value, Qt::ElideRight, box.width()));
            a->restore();
            return;
        }
        int x = r.left() + i->depth * 18 + 3, y = big ? r.top() + 13 : r.center().y();
        if (p->w->checks && !i->depth) {
            QStyleOptionButton check;
            check.rect = QRect(x, y - 7, 15, 15);
            check.state = QStyle::State_Enabled | (selected ? QStyle::State_On : QStyle::State_Off);
            p->style()->drawControl(QStyle::CE_CheckBox, &check, a);
            x += 20;
        }
        if (i->depth > 0) {
            a->setPen(night() ? QColor("#363c46") : QColor("#d2dbe8"));
            for (int d = 0; d < i->depth; ++d) {
                int branch = r.left() + 10 + d * 18;
                a->drawLine(branch, r.top(), branch, r.bottom());
            }
        }
        if (i->dir() && !i->link()) {
            a->save();
            a->setRenderHint(QPainter::Antialiasing);
            a->setPen(QPen(blueInk(), 1.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            a->translate(x + 6, y);
            if (p->tab().spec.expanded.contains(i->path))
                a->rotate(90);
            a->drawPolyline(QPolygon{QPoint(-1, -3), QPoint(2, 0), QPoint(-1, 3)});
            a->restore();
        }
        x += 15;
        QRect label;
        auto k = i->kind();
        if (big) {
            QRect box = r.adjusted(15, 21, -15, -40);
            auto img = p->imageFor(*i);
            if (img && !img->isNull()) {
                QSize sz = img->size().scaled(box.size(), Qt::KeepAspectRatio);
                QRect target(QPoint(), sz);
                target.moveCenter(box.center());
                if (i->dir() || k == "music") {
                    target.translate(6, 0);
                    a->fillRect(target.adjusted(-14, -1, 1, 1), QColor("#8a919b"));
                    a->fillRect(target.adjusted(-13, 0, 0, 0), QColor("#222933"));
                    a->fillRect(target.adjusted(-11, 0, 0, 0), QColor("#535963"));
                    a->fillRect(target.adjusted(-10, 0, 0, 0), QColor("#272d37"));
                    a->fillRect(target.adjusted(-2, 0, 0, 0), QColor("#999fa7"));
                }
                a->setRenderHint(QPainter::SmoothPixmapTransform);
                a->drawPixmap(target, *img);
            } else {
                int side = qMin(68, qMin(box.width(), box.height()));
                QRect icon(0, 0, side, side);
                icon.moveCenter(box.center());
                itemArt(*i).paint(a, icon);
            }
            label = r.adjusted(5, r.height() - 34, -5, -1);
        } else {
            QRect box(x, y - 8, 16, 16);
            auto img = (k == "picture" || k == "music" || k == "video") ? p->imageFor(*i) : nullptr;
            if (img && !img->isNull()) {
                a->setRenderHint(QPainter::SmoothPixmapTransform);
                auto size = img->size().scaled(box.size(), Qt::KeepAspectRatioByExpanding);
                QRect target(QPoint(), size);
                target.moveCenter(box.center());
                a->save();
                a->setClipRect(box, Qt::IntersectClip);
                a->drawPixmap(target, *img);
                a->restore();
            } else
                itemArt(*i).paint(a, box);
            label = QRect(x + 21, r.top(), qMax(0, r.right() - x - 23), r.height());
        }
        a->setPen(ink);
        auto name = idx.data().toString();
        if (big)
            a->drawText(label, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWrapAnywhere,
                        o.fontMetrics.elidedText(name, Qt::ElideMiddle, label.width() * 2 - 14));
        else
            a->drawText(label, Qt::AlignVCenter,
                        o.fontMetrics.elidedText(name, Qt::ElideMiddle, label.width()));
        a->restore();
    }
    void updateEditorGeometry(QWidget* e, const QStyleOptionViewItem& o, const QModelIndex&) const override {
        auto r = o.rect;
        if (p->model->dataSet.grid)
            r.setTop(r.bottom() - 36);
        else
            r.setLeft(r.left() + 38);
        e->setGeometry(r);
    }
    void setEditorData(QWidget* e, const QModelIndex& idx) const override {
        QStyledItemDelegate::setEditorData(e, idx);
        if (auto edit = qobject_cast<QLineEdit*>(e)) {
            auto n = edit->text().lastIndexOf('.');
            if (n > 0 && !p->model->item(idx)->dir())
                edit->setSelection(0, int(n));
        }
    }
};
QVariantMap Tab::save() const {
    return {{"path", spec.path}, {"title", title},      {"color", color},
            {"lock", locked},    {"view", spec.view},   {"sort", spec.sort},
            {"desc", spec.desc}, {"group", spec.group}, {"tile", tile}};
}
Tab Tab::load(QVariantMap v) {
    Tab t;
    t.spec.path = v["path"].toString();
    t.title = v["title"].toString();
    t.color = v["color"].toString();
    t.locked = v["lock"].toBool();
    t.spec.view = v["view"].toInt();
    t.spec.sort = v["sort"].toInt();
    t.spec.desc = v["desc"].toBool();
    t.spec.group = v["group"].toInt();
    t.tile = qBound(64, v.value("tile", 148).toInt(), 320);
    return t;
}
Pane::Pane(Window* window, QString name) : QWidget(window), w(window), key(name) {
    setMinimumWidth(215);
    auto col = new QVBoxLayout(this);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(0);
    nav = new QFrame;
    nav->setObjectName("nav");
    col->addWidget(nav);
    auto row = new QHBoxLayout(nav);
    row->setContentsMargins(4, 3, 4, 3);
    row->setSpacing(0);
    auto tool = [&](int code, QString tip, std::function<void()> fn) {
        auto b = button(nav, code, tip, [this, fn] {
            activate();
            fn();
        });
        static const QHash<int, QString> icons{{0xe72b, "back"},    {0xe72a, "fwd"},  {0xe74a, "up"},
                                               {0xe72c, "refresh"}, {0xe80f, "home"}, {0xe70d, "dn"}};
        b->setIcon(art(icons.value(code, key == "left" ? "fwd" : "back"), Qt::white));
        b->setIconSize({16, 16});
        b->setFixedSize(24, 26);
        row->addWidget(b);
        return b;
    };
    back = tool(0xe72b, "Back", [this] { go(-1); });
    forward = tool(0xe72a, "Forward", [this] { go(1); });
    tool(0xe74a, "Up", [this] { up(); });
    tool(0xe72c, "Refresh", [this] {
        cache.clear();
        refresh();
    });
    tool(0xe80f, "Home and drives", [this] { w->home(); });
    pathBox = new QStackedWidget;
    crumbs = new QWidget;
    crumbs->setObjectName("crumbs");
    new QHBoxLayout(crumbs);
    crumbs->layout()->setContentsMargins(5, 0, 2, 0);
    crumbs->layout()->setSpacing(0);
    pathBox->addWidget(crumbs);
    address = new QLineEdit;
    pathBox->addWidget(address);
    row->addWidget(pathBox, 1);
    pathBox->setMinimumWidth(28);
    pathBox->setFixedHeight(qMax(26, fontMetrics().height() + 6));
    crumbs->installEventFilter(this);
    address->installEventFilter(this);
    connect(address, &QLineEdit::returnPressed, this, [this] {
        auto p = expandedPath(address->text());
        if (p.compare("This PC", Qt::CaseInsensitive) == 0 || p == "::pc")
            p = "::pc";
        else if (QDir::isRelativePath(p))
            p = clean(join(isPC() ? QDir::homePath() : path(), p));
        navigate(p);
        focusList();
    });
    auto history = tool(0xe70d, "Folder history", [] {});
    connect(history, &QToolButton::clicked, this, [this, history] {
        QMenu m;
        auto show = [this, &m](const QStringList& list, int dir) {
            for (int i = int(list.size()) - 1; i >= 0; --i)
                m.addAction(art(dir < 0 ? "back" : "fwd"), list[i] == "::pc" ? "This PC" : native(list[i]),
                            [this, dir, i] {
                                auto& from = dir < 0 ? tab().back : tab().forward;
                                auto& to = dir < 0 ? tab().forward : tab().back;
                                if (i >= from.size())
                                    return;
                                if (tab().locked) {
                                    navigate(from[i], dir);
                                    return;
                                }
                                int start = int(to.size());
                                while (from.size() > i + 1)
                                    to.append(from.takeLast());
                                navigate(from.takeLast(), dir);
                                to.move(to.size() - 1, start);
                            });
        };
        show(tab().back, -1);
        m.addAction(art("folder"), base(path()))->setEnabled(false);
        show(tab().forward, 1);
        m.exec(history->mapToGlobal(QPoint(0, history->height())));
    });
    tool(0xe8ab, "Open this folder on the other side", [this] {
        w->setDual(true);
        w->other()->navigate(path());
    });
    table = new QTableView;
    model = new Model(this);
    table->setModel(model);
    table->setItemDelegate(new Cells(this));
    table->setShowGrid(false);
    table->setFrameShape(QFrame::NoFrame);
    table->setWordWrap(false);
    table->setMouseTracking(true);
    table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setDragEnabled(true);
    table->setAcceptDrops(true);
    table->setDragDropMode(QAbstractItemView::DragDrop);
    table->setDefaultDropAction(Qt::CopyAction);
    table->verticalHeader()->hide();
    table->verticalHeader()->setMinimumSectionSize(18);
    table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    auto h = table->horizontalHeader();
    h->setFixedHeight(qMax(26, fontMetrics().height() + 6));
    h->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    h->setMinimumSectionSize(36);
    h->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(h, &QHeaderView::customContextMenuRequested, this, [this, h](QPoint pos) {
        QMenu menu;
        for (int n = 1; n < fields.size(); ++n) {
            auto act = menu.addAction(fields[n]);
            act->setCheckable(true);
            act->setChecked(!h->isSectionHidden(n));
            connect(act, &QAction::toggled, this, [h, n](bool visible) { h->setSectionHidden(n, !visible); });
        }
        menu.addAction("Fit columns", table, &QTableView::resizeColumnsToContents);
        menu.exec(h->mapToGlobal(pos));
    });
    connect(h, &QHeaderView::sectionClicked, this, [this](int n) {
        activate();
        auto& s = tab().spec;
        s.desc = s.sort == n && !s.desc;
        s.sort = n;
        format();
    });
    table->installEventFilter(this);
    table->viewport()->installEventFilter(this);
    connect(table, &QTableView::doubleClicked, this, [this](QModelIndex i) {
        if (!w->prefs.value("single", false).toBool())
            open(i);
    });
    connect(table, &QTableView::clicked, this, [this](QModelIndex i) {
        if (w->prefs.value("single", false).toBool() && !QApplication::keyboardModifiers())
            open(i);
    });
    connect(table->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] {
        if (!changing) {
            updateStatus();
            if (w->active == this)
                w->previewTimer.start();
        }
    });
    col->addWidget(table, 1);
    pc = new QScrollArea;
    pc->setWidgetResizable(true);
    pc->setFrameShape(QFrame::NoFrame);
    pc->setObjectName("thisPC");
    pc->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    pc->hide();
    pc->setFocusPolicy(Qt::StrongFocus);
    pc->installEventFilter(this);
    pc->viewport()->installEventFilter(this);
    col->addWidget(pc, 1);
    auto tabStrip = new QWidget;
    tabStrip->setObjectName("tabStrip");
    auto bottom = new QHBoxLayout(tabStrip);
    bottom->setContentsMargins(3, 0, 0, 0);
    bottom->setSpacing(0);
    class FolderTabs final : public QTabBar {
        QSize minimumSizeHint() const override { return QTabBar::minimumSizeHint().boundedTo(sizeHint()); }
    };
    tabs = new FolderTabs;
    tabs->setShape(QTabBar::RoundedSouth);
    tabs->setIconSize({14, 14});
    tabs->setExpanding(false);
    tabs->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
    tabs->setMovable(true);
    tabs->setUsesScrollButtons(true);
    tabs->setElideMode(Qt::ElideMiddle);
    tabs->setContextMenuPolicy(Qt::CustomContextMenu);
    bottom->addWidget(tabs);
    auto plus = button(this, 0xe710, "New tab", [this] {
        activate();
        Tab t;
        t.spec.path = path();
        add(t);
    });
    plus->setIcon(art("plus"));
    plus->setIconSize({16, 16});
    plus->setFixedSize(26, 26);
    bottom->addWidget(plus);
    bottom->addStretch();
    if (w->prefs.value("tabsAbove", false).toBool()) {
        col->insertWidget(1, tabStrip);
        tabs->setShape(QTabBar::RoundedNorth);
    } else
        col->addWidget(tabStrip);
    connect(tabs, &QTabBar::currentChanged, this, [this](int n) {
        if (!changing && n >= 0) {
            activate();
            switchTab(n);
        }
    });
    connect(tabs, &QTabBar::tabMoved, this, [this](int a, int b) {
        states.move(a, b);
        current = tabs->currentIndex();
    });
    connect(tabs, &QTabBar::customContextMenuRequested, this, &Pane::tabMenu);
    tabs->installEventFilter(this);
    auto strip = new QWidget;
    strip->setObjectName("statusStrip");
    auto foot = new QHBoxLayout(strip);
    foot->setSpacing(5);
    auto counter = [foot](QIcon icon) {
        auto group = new QWidget;
        auto row = new QHBoxLayout(group);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(4);
        auto text = new QLabel;
        auto label = new QLabel;
        label->setPixmap(icon.pixmap(14, 14));
        row->addWidget(label);
        row->addWidget(text);
        text->setProperty("counter", true);
        foot->addWidget(group);
        return text;
    };
    folderCount = counter(art("gold"));
    fileCount = counter(art("file"));

    strip->setMinimumHeight(26);
    status = new QLabel;
    space = new QLabel;
    space->setObjectName("freeSpace");
    status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    foot->addWidget(status, 1);
    foot->addWidget(space);
    status->setTextFormat(Qt::PlainText);
    auto meter = new QProgressBar;
    meter->setTextVisible(false);
    meter->setFixedSize(44, 8);
    meter->setObjectName("diskMeter");
    foot->addWidget(meter);
    auto mode = new QWidget;
    auto toggles = new QHBoxLayout(mode);
    toggles->setContentsMargins(0, 0, 0, 0);
    toggles->setSpacing(1);
    for (bool grid : {false, true}) {
        auto b = button(mode, 0, grid ? "Thumbnails" : "Details", [this, grid] {
            activate();
            format(grid ? 2 : 1);
        });
        b->setCheckable(true);
        b->setIcon(art(grid ? "view" : "list"));
        b->setIconSize({16, 16});
        b->setFixedSize(24, 23);
        toggles->addWidget(b);
    }
    foot->addWidget(mode);
    foot->setContentsMargins(6, 0, 4, 0);
    auto sync = [this, strip, meter, mode] {
        if (current < 0)
            return;
        bool room = strip->width() >= 610 && !isPC();
        mode->setVisible(room);
        auto& r = model->dataSet;
        meter->setVisible(room && r.total > 0);
        if (r.total > 0) {
            meter->setValue(qBound(0, int(100. - 100. * r.free / r.total), 100));
            meter->setToolTip(bytes(r.free) + " free of " + bytes(r.total));
        }
        auto controls = mode->findChildren<QToolButton*>();
        controls[0]->setChecked(!r.grid);
        controls[1]->setChecked(r.grid);
    };
    connect(model, &QAbstractItemModel::modelReset, this, sync);
    connect(&resizeTimer, &QTimer::timeout, this, sync);
    col->addWidget(strip);
    refreshTimer.setSingleShot(true);
    refreshTimer.setInterval(240);
    resizeTimer.setSingleShot(true);
    resizeTimer.setInterval(85);
    connect(&watch, &QFileSystemWatcher::directoryChanged, this, [this] { refreshTimer.start(); });
    connect(&refreshTimer, &QTimer::timeout, this, [this] { refresh(); });
    connect(&resizeTimer, &QTimer::timeout, this, [this, h] {
        if (pathBox->currentWidget() == crumbs)
            updateNav();
        if (headerReady && !model->dataSet.grid && !isPC() &&
            h->property("fittedWidth").toInt() == h->sectionSize(0)) {
            int width = qMax(145, h->sectionSize(0) + table->viewport()->width() - h->length() - 2);
            h->setProperty("fittedWidth", width);
            h->resizeSection(0, width);
        }
        if (!loading && model->dataSet.grid &&
            model->columns != qMax(1, table->viewport()->width() / tab().tile))
            apply(model->dataSet, selected(), table->verticalScrollBar()->value());
    });
    if (w->prefs.value("restore", true).toBool())
        for (auto& v : w->prefs.value(key + "/tabs").toList())
            add(Tab::load(v.toMap()), false);
    if (states.isEmpty()) {
        Tab t;
        t.spec.path =
            w->prefs.value(key + "/start", key == "left" ? QDir::homePath() : downloads()).toString();
        if (t.spec.path.isEmpty())
            t.spec.path = QDir::homePath();
        add(t, false);
    }
    switchTab(qBound(0, w->prefs.value(key + "/index").toInt(), int(states.size() - 1)));
}
void Pane::activate() {
    w->activate(this);
}
void Pane::save() {
    QVariantList list;
    for (auto& t : states)
        list.append(t.save());
    w->prefs.setValue(key + "/tabs", list);
    w->prefs.setValue(key + "/index", current);
    if (!model->dataSet.grid && headerReady)
        savedHeader = table->horizontalHeader()->saveState();
    if (!savedHeader.isEmpty())
        w->prefs.setValue(key + "/header", savedHeader);
}
void Pane::add(Tab t, bool show) {
    changing = true;
    states.append(t);
    int n = tabs->addTab(art(t.spec.path == "::pc" ? "pc" : "folder", blueInk()),
                         t.title.isEmpty() ? base(t.spec.path) : t.title);
    tabs->setTabToolTip(n, native(t.spec.path));
    if (!t.color.isEmpty())
        tabs->setTabTextColor(n, QColor(t.color));
    changing = false;
    if (show)
        switchTab(n);
}
void Pane::closeTab(int n) {
    if (n < 0 || states.size() < 2 || states[n].locked)
        return;
    closed.prepend(states[n]);
    if (closed.size() > 16)
        closed.removeLast();
    changing = true;
    states.removeAt(n);
    tabs->removeTab(n);
    changing = false;
    switchTab(tabs->currentIndex());
}
void Pane::switchTab(int n) {
    if (n < 0 || n >= states.size())
        return;
    changing = true;
    current = n;
    tabs->setCurrentIndex(n);
    changing = false;
    w->linkLeft.clear();
    w->linkRight.clear();
    if (!w->restoring)
        w->activate(this);
    refresh(false);
}
void Pane::tabMenu(QPoint pos) {
    int n = tabs->tabAt(pos);
    if (n < 0)
        return;
    activate();
    switchTab(n);
    QMenu m;
    m.addAction("New tab", [this] {
        Tab t;
        t.spec.path = path();
        add(t);
    });
    m.addAction("Duplicate tab", [this] {
        Tab duplicate = tab();
        duplicate.locked = false;
        add(duplicate);
    });
    m.addAction("Open in new window",
                [this] { QProcess::startDetached(QCoreApplication::applicationFilePath(), {path()}); });
    m.addAction("Move tab to other pane", [this] {
        if (states.size() < 2 || tab().locked)
            return;
        w->setDual(true);
        auto dest = w->other();
        auto t = tab();
        closeTab(current);
        dest->add(t);
        dest->focusList();
    });
    m.addAction(tab().locked ? "Unlock" : "Lock to folder", [this] {
        tab().locked = !tab().locked;
        updateNav();
    });
    m.addAction("Rename tab…", [this] {
        bool ok;
        auto s = QInputDialog::getText(this, "Rename tab", "Title", QLineEdit::Normal, tab().title, &ok);
        if (ok) {
            tab().title = s;
            updateNav();
        }
    });
    m.addAction("Tab color…", [this] {
        auto c = QColorDialog::getColor(Qt::blue, this);
        if (c.isValid()) {
            tab().color = c.name();
            tabs->setTabTextColor(current, c);
        }
    });
    m.addAction("Save tab group…", [this] {
        auto s = QInputDialog::getText(this, "Save group", "Group name");
        if (s.isEmpty())
            return;
        QVariantList list;
        for (auto& t : states)
            list.append(t.save());
        w->groups[s] = list;
    });
    auto group = m.addMenu("Open group");
    for (auto& k : w->groups.keys())
        group->addAction(k, [this, k] {
            for (auto& t : w->groups[k].toList())
                add(Tab::load(t.toMap()));
        });
    m.addSeparator();
    m.addAction("Close other unlocked tabs", [this] {
        for (int j = int(states.size()) - 1; j >= 0; --j)
            if (j != current)
                closeTab(j);
    });
    m.addAction("Close tab", [this] { closeTab(current); });
    m.exec(tabs->mapToGlobal(pos));
}
void Pane::go(int d) {
    auto& from = d < 0 ? tab().back : tab().forward;
    if (!from.isEmpty()) {
        auto target = from.last();
        if (!tab().locked)
            from.removeLast();
        navigate(target, d);
    }
}
QString formatKey(QString p) {
    return "format/" +
           QString::fromLatin1(
               QCryptographicHash::hash(p.toLower().toUtf8(), QCryptographicHash::Sha256).toHex());
}
void Pane::loadFormat() {
    if (!w->remember) {
        auto t = Tab::load(w->prefs.value("defaultFormat").toMap());
        tab().spec.view = 0;
        tab().spec.sort = t.spec.sort;
        tab().spec.desc = t.spec.desc;
        tab().spec.group = t.spec.group;
        return;
    }
    auto v = w->prefs.value(formatKey(path()), w->prefs.value("defaultFormat")).toMap();
    auto t = Tab::load(v);
    auto& s = tab().spec;
    s.view = t.spec.view;
    s.sort = t.spec.sort;
    s.desc = t.spec.desc;
    s.group = t.spec.group;
    tab().tile = t.tile;
}
void Pane::format(int view, int tile) {
    if (view >= 0)
        tab().spec.view = view;
    if (tile)
        tab().tile = qBound(64, tile, 320);
    if (w->remember)
        w->prefs.setValue(formatKey(path()), tab().save());
    refresh();
}
void Pane::navigate(QString p, int history, bool linked) {
    if (p.isEmpty())
        return;
    p = clean(p);
    if (tab().locked && p != path()) {
        Tab t;
        t.spec.path = p;
        add(t);
        return;
    }
    if (p == "::pc") {
        w->linkLeft.clear();
        w->linkRight.clear();
    }
    if (p != path()) {
        if (tab().back.size() > 255)
            tab().back.removeFirst();
        if (history >= 0)
            tab().back.append(path());
        if (history < 0)
            tab().forward.append(path());
        if (!history)
            tab().forward.clear();
        tab().spec.path = p;
        tab().spec.expanded.clear();
        tab().spec.query.clear();
        tab().spec.recursive = false;
        loadFormat();
    }
    if (w->active == this) {
        QSignalBlocker guard(w->search);
        w->search->clear();
        w->filterTimer.stop();
    }
    refresh(false);
    if (!linked)
        w->follow(this);
}
void Pane::focusAddress() {
    activate();
    pathBox->setCurrentWidget(address);
    address->setText(native(path()));
    address->setFocus();
    address->selectAll();
}
void Pane::updateNav() {
    back->setEnabled(!tab().back.isEmpty());
    forward->setEnabled(!tab().forward.isEmpty());
    tabs->setTabText(current, (tab().locked ? QString("🔒 ") : QString()) +
                                  (tab().title.isEmpty() ? base(path()) : tab().title));
    tabs->setTabToolTip(current, native(path()));
    tabs->setTabIcon(current, art(isPC() ? "pc" : "folder", blueInk()));
    pathBox->setCurrentWidget(crumbs);
    QStringList parts;
    QString p = path();
    while (!p.isEmpty() && parts.size() < 4) {
        parts.prepend(p);
        if (p == "::pc")
            break;
        auto parent = QFileInfo(p).absolutePath();
        if (parent == p) {
            parts.prepend("::pc");
            break;
        }
        p = parent;
    }
    // Show the nearest parents first and keep the current folder readable.
    int budget = crumbs->width() - 36;
    for (int n = int(parts.size()) - 1; n >= 0; --n) {
        budget -= qMin(155, fontMetrics().horizontalAdvance(base(parts[n]))) + 26;
        if (budget < 0) {
            parts = parts.mid(qMin(n + 1, int(parts.size()) - 1));
            break;
        }
    }
    // Reuse a bounded set of controls even if many navigations happen in a single event turn.
    auto layout = static_cast<QHBoxLayout*>(crumbs->layout());
    if (!layout->count()) {
        for (int i = 0; i < 5; ++i) {
            auto button = new QToolButton(crumbs);
            button->setAutoRaise(true);
            button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            connect(button, &QToolButton::clicked, this, [this, button] {
                activate();
                const auto part = button->property("path").toString();
                if (part == path())
                    focusAddress();
                else
                    navigate(part);
            });
            layout->addWidget(button);
        }
        layout->addStretch();
    }
    for (int i = 0; i < 5; ++i) {
        auto button = static_cast<QToolButton*>(layout->itemAt(i)->widget());
        button->setVisible(i < parts.size());
        if (i >= parts.size())
            continue;
        auto part = parts[i];
        if (button->property("path").toString() == part && button->property("first").toBool() == (i == 0) &&
            button->font().bold() == (i == parts.size() - 1) && button->property("dark").toBool() == night())
            continue;
        button->setProperty("dark", night());
        button->setProperty("path", part);
        button->setProperty("first", i == 0);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setIcon(i ? QIcon() : art(isPC() ? "pc" : "folder", blueInk()));
        button->setIconSize({16, 16});
        auto f = button->font();
        f.setBold(i == parts.size() - 1);
        button->setFont(f);
        button->setText((i ? "›  " : "") +
                        fontMetrics().elidedText(base(part), Qt::ElideMiddle, 155).replace("&", "&&"));
        button->setToolTip(native(part));
        layout->setStretch(i, qMax(35, button->sizeHint().width()));
        button->setMaximumWidth(button->sizeHint().width() + 2);
    }
    layout->activate();
}
void Pane::filterNow(QString query) {
    auto& spec = tab().spec;
    spec.query = query;
    spec.recursive = false;
    if (isPC()) {
        filterPC();
        return;
    }
    if (spec.group || !spec.expanded.isEmpty() || unfilteredPath != path()) {
        refresh(false);
        return;
    }
    *stop = true;
    stop = token();
    auto generation = stop;
    loading = true;
    status->setText("Filtering…");
    background(
        this, pools->scan,
        [all = unfiltered, query, generation] { return filterListing(all, query, generation); },
        [this, generation](Listing result) {
            if (*generation)
                return;
            loading = false;
            apply(std::move(result), {}, 0);
        });
}
void Pane::refresh(bool keep) {
    unfilteredPath.clear();
    unfiltered = {};
    clock24 = w->prefs.value("h24", false).toBool();
    *stop = true;
    stop = token();
    auto flag = stop;
    ++pcRevision;
    bool hadFocus = table->hasFocus() || pc->hasFocus();
    table->setVisible(!isPC());
    pc->setVisible(isPC());
    if (!w->restoring)
        w->updateActions();
    if (hadFocus)
        focusList();
    if (isPC()) {
        loading = false;
        refreshTimer.stop();
        if (!watch.directories().isEmpty())
            watch.removePaths(watch.directories());
        updateNav();
        apply({}, {}, 0);
        showPC();
        return;
    }
    auto s = tab().spec;
    s.hidden = w->hidden;
    s.foldersFirst = w->prefs.value("foldersFirst", true).toBool();
    if (!s.view && !w->prefs.value("autoMedia", true).toBool())
        s.view = 1;
    QStringList selection = keep ? selected() : QStringList{};
    int scroll = keep ? table->verticalScrollBar()->value() : 0;
    loading = true;
    status->setText(s.recursive ? "Searching…" : "Reading folder…");
    refreshTimer.stop();
    if (!keep) {
        updateNav();
        if (!model->dataSet.items.isEmpty()) {
            changing = true;
            model->reset({}, table->viewport()->width(), tab().tile);
            changing = false;
        }
        status->setText("Reading folder…");
    }
    background(
        this, pools->scan, [s, flag] { return scanFolder(s, flag); },
        [this, flag, selection, scroll](Listing result) {
            if (*flag)
                return;
            loading = false;
            if (!w->prefs.value("live", true).toBool()) {
                if (!watch.directories().isEmpty())
                    watch.removePaths(watch.directories());
            } else if (!watch.directories().contains(path())) {
                if (!watch.directories().isEmpty())
                    watch.removePaths(watch.directories());
                if (result.error.isEmpty())
                    watch.addPath(path());
            }
            if (!result.error.isEmpty() && !w->linkLeft.isEmpty()) {
                w->linkLeft.clear();
                w->linkRight.clear();
            }
            const auto& currentSpec = tab().spec;
            if (result.error.isEmpty() && currentSpec.query.isEmpty() && !currentSpec.recursive &&
                currentSpec.expanded.isEmpty() && !currentSpec.group) {
                unfiltered = result;
                unfilteredPath = path();
            }
            apply(std::move(result), selection, scroll);
        });
}
void Pane::apply(Listing result, QStringList selection, int scroll) {
    changing = true;
    bool grid = result.grid;
    auto h = table->horizontalHeader();
    auto v = table->verticalHeader();
    if (grid && headerReady && h->count() == fields.size()) {
        savedHeader = h->saveState();
        headerReady = false;
    }
    table->setAlternatingRowColors(w->prefs.value("striped", false).toBool() && !grid);
    table->clearSpans();
    model->reset(std::move(result), table->viewport()->width(), tab().tile);
    h->setVisible(!grid);
    h->setSectionsMovable(!grid);
    h->setSectionsClickable(!grid);
    h->setSortIndicatorShown(!grid);
    table->setSelectionBehavior(grid ? QTableView::SelectItems : QTableView::SelectRows);
    v->setDefaultSectionSize(grid ? tab().tile + 35
                                  : w->prefs.value("rowHeight", w->compact ? 23 : 31).toInt());
    h->setSectionResizeMode(grid ? QHeaderView::Stretch : QHeaderView::Interactive);
    if (grid) {
        for (int i = 0; i < h->count(); ++i)
            h->showSection(i);
        for (int r = 0; r < model->starts.size(); ++r) {
            bool child = model->dataSet.items.at(model->starts[r]).depth != 0;
            int height = child ? 28 : tab().tile + 35;
            if (v->sectionSize(r) != height)
                v->resizeSection(r, height);
            if (child && model->columns > 1)
                table->setSpan(r, 0, 1, model->columns);
        }
    } else {
        if (v->count() && v->sectionSize(0) != v->defaultSectionSize())
            v->reset();
        if (!headerReady && savedHeader.isEmpty())
            savedHeader = w->prefs.value(key + "/header").toByteArray();
        if (!headerReady && (!h->restoreState(savedHeader) || h->count() != fields.size())) {
            int sizes[]{190, 68, 75, 140, 45, 240, 140, 92};
            auto widths = w->prefs.value("columnWidths").toMap();
            auto order = w->prefs.value("columnOrder", columnKeys.mid(0, 5)).toStringList();
            for (int c = 0; c < fields.size(); ++c) {
                h->setSectionHidden(c, c && !order.contains(columnKeys[c]));
                h->resizeSection(c, qBound(40, widths.value(columnKeys[c], sizes[c]).toInt(), 3000));
            }
            for (int j = 0; j < order.size(); ++j) {
                int logical = int(columnKeys.indexOf(order[j]));
                if (logical >= 0 && j < h->count())
                    h->moveSection(h->visualIndex(logical), j);
            }
        }
        if (!headerReady && h->length() <= table->viewport()->width()) {
            auto width = h->sectionSize(0) + table->viewport()->width() - h->length();
            h->setProperty("fittedWidth", width);
            h->resizeSection(0, width);
        }
        headerReady = true;
        h->setSortIndicator(tab().spec.sort, tab().spec.desc ? Qt::DescendingOrder : Qt::AscendingOrder);
    }
    if (!loading && !restoreSelection.isEmpty()) {
        selection = restoreSelection;
        restoreSelection.clear();
    }
    pick(selection);
    table->verticalScrollBar()->setValue(scroll);
    if (!selection.isEmpty() && table->currentIndex().isValid() && !scroll)
        table->scrollTo(table->currentIndex());
    changing = false;
    updateStatus();
    if (w->active == this)
        w->previewTimer.start();
}
QStringList Pane::selected() const {
    QStringList out;
    auto sel = table->selectionModel();
    auto indexes = model->dataSet.grid ? sel->selectedIndexes() : sel->selectedRows();
    for (auto& idx : indexes)
        if (auto i = model->item(idx); i && !i->depth)
            out.append(i->path);
    return out;
}
void Pane::pick(QStringList paths) {
    QSet<QString> set(paths.begin(), paths.end());
    QItemSelection s;
    QModelIndex first;
    if (!set.isEmpty())
        for (int n = 0; n < model->dataSet.items.size(); ++n)
            if (set.contains(model->dataSet.items.at(n).path)) {
                auto idx = model->at(n);
                if (!first.isValid())
                    first = idx;
                int end = n;
                while (end + 1 < model->dataSet.items.size() &&
                       (!model->dataSet.grid || model->at(end + 1).row() == idx.row()) &&
                       set.contains(model->dataSet.items.at(end + 1).path))
                    ++end;
                s.select(idx,
                         model->dataSet.grid ? model->at(end) : model->index(end, int(fields.size()) - 1));
                n = end;
            }
    table->selectionModel()->select(s, QItemSelectionModel::ClearAndSelect);
    table->selectionModel()->setCurrentIndex(first, QItemSelectionModel::NoUpdate);
}
void Pane::updateStatus() {
    const auto& r = model->dataSet;
    int n = 0, folders = 0;
    qint64 size = 0;
    QHash<QString, int> types;
    auto sm = table->selectionModel();
    auto indexes = r.grid ? sm->selectedIndexes() : sm->selectedRows();
    for (auto& idx : indexes)
        if (auto i = model->item(idx); i && !i->depth) {
            ++n;
            size += i->size;
            if (i->dir())
                ++folders;
            else if (!i->ext.isEmpty())
                ++types[i->ext];
        }
    if (w->active == this)
        w->updateActions();
    for (auto label : {fileCount, folderCount})
        label->parentWidget()->setVisible(!isPC());
    folderCount->setText(QString("%1 / %2").arg(folders).arg(r.folders));
    fileCount->setText(QString("%1 / %2").arg(n - folders).arg(r.files));
    QStringList hints;
    for (auto k : types.keys())
        hints.append(QString("%1 %2").arg(types[k]).arg(k));
    hints.sort();
    QString msg = bytes(size) + " / " + bytes(r.size);
    if (!hints.isEmpty())
        msg = hints.mid(0, 3).join(", ") + "   |   " + msg;
    if (r.hidden)
        msg += QString("   %1 hidden").arg(r.hidden);
    if (r.skipped)
        msg += QString("   %1 unreadable").arg(r.skipped);
    if (r.limited)
        msg = "First 5,000   " + msg;
    if (!r.error.isEmpty())
        msg = r.error;
    status->setText(msg);
    status->setToolTip(QString("%1 selected • %2 folders, %3 files\n").arg(n).arg(r.folders).arg(r.files) +
                       msg + "\n" + hints.join("   "));
    space->setText(r.free >= 0 ? bytes(r.free) + " free" : "");
    space->setMinimumWidth(space->fontMetrics().horizontalAdvance(space->text()) + 3);
    status->parentWidget()->layout()->activate();
}
void Pane::toggle(Item i) {
    if (!i.dir() || i.link())
        return;
    auto& e = tab().spec.expanded;
    if (!e.remove(i.path))
        e.insert(i.path);
    refresh();
}
void Pane::open(QModelIndex idx, bool middle) {
    auto i = model->item(idx);
    if (!i)
        return;
    auto p = i->path;
    if (i->dir()) {
        if (middle) {
            Tab t;
            t.spec.path = p;
            add(t, false);
        } else
            navigate(p);
    } else
        w->open(p);
}
const QPixmap* Pane::imageFor(const Item& i) {
    int side = model->dataSet.grid ? tab().tile * 2 : 32;
    auto id = i.path + QString::number(i.time) + "/" + QString::number(side);
    if (auto img = cache.object(id))
        return img;
    if (pending.size() >= 12 || pending.contains(id))
        return nullptr;
    pending.insert(id);
    auto flag = stop;
    background(
        this, pools->media, [i, side, flag] { return *flag ? QImage() : thumbnail(i, side); },
        [this, id, flag](QImage image) {
            pending.remove(id);
            if (!*flag)
                cache.insert(id, new QPixmap(QPixmap::fromImage(image)),
                             qMax(1, int(image.sizeInBytes() / 1024)));
            table->viewport()->update();
        });
    return nullptr;
}
bool Pane::eventFilter(QObject* o, QEvent* e) {
    if (!pc || current < 0)
        return false;
    auto type = e->type();
    if (type == QEvent::MouseButtonPress || type == QEvent::FocusIn)
        activate();
    if ((o == pc->viewport() || o == pc) && type == QEvent::MouseButtonPress) {
        auto mouse = static_cast<QMouseEvent*>(e);
        if (mouse->button() == Qt::BackButton || mouse->button() == Qt::ForwardButton) {
            go(mouse->button() == Qt::BackButton ? -1 : 1);
            return true;
        }
    }
    if (o == crumbs && type == QEvent::Resize)
        resizeTimer.start();
    if (o == crumbs && type == QEvent::MouseButtonPress) {
        focusAddress();
        return true;
    }
    if (o == address) {
        if (type == QEvent::FocusOut)
            pathBox->setCurrentWidget(crumbs);
        if (type == QEvent::KeyPress && static_cast<QKeyEvent*>(e)->key() == Qt::Key_Escape) {
            focusList();
            return true;
        }
    }
    if (o == tabs && type == QEvent::MouseButtonPress) {
        auto m = static_cast<QMouseEvent*>(e);
        if (m->button() == Qt::MiddleButton) {
            closeTab(tabs->tabAt(m->pos()));
            return true;
        }
    }

    if (o == pc->viewport() && type == QEvent::Resize)
        arrangePC();
    if ((o == table || o == pc || o->objectName() == "placeCard") && type == QEvent::KeyPress) {
        auto keyEvent = static_cast<QKeyEvent*>(e);
        auto idx = table->currentIndex();
        auto i = model->item(idx);
        if (keyEvent->modifiers() == Qt::ControlModifier && keyEvent->key() >= Qt::Key_1 &&
            keyEvent->key() <= Qt::Key_9) {
            switchTab(keyEvent->key() == Qt::Key_9 ? int(states.size() - 1) : keyEvent->key() - Qt::Key_1);
            return true;
        }
        if ((keyEvent->key() == Qt::Key_Tab || keyEvent->key() == Qt::Key_Backtab) && w->dual) {
            w->other()->focusList();
            return true;
        }
        if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
            if (o == table)
                open(idx);
            else if (o == pc) {
                for (auto card : cards)
                    if (card->isVisible()) {
                        card->click();
                        break;
                    }
            } else
                static_cast<QPushButton*>(o)->click();
            return true;
        }
        if (isPC() && (keyEvent->key() == Qt::Key_Down || keyEvent->key() == Qt::Key_Up ||
                       keyEvent->key() == Qt::Key_Right || keyEvent->key() == Qt::Key_Left)) {
            QList<QPushButton*> visible;
            for (auto card : cards)
                if (card->isVisible())
                    visible.append(card);
            if (visible.isEmpty())
                return true;
            int at = int(visible.indexOf(qobject_cast<QPushButton*>(o)));
            bool next = keyEvent->key() == Qt::Key_Down || keyEvent->key() == Qt::Key_Right;
            int step = 1;
            if (at >= 0 && (keyEvent->key() == Qt::Key_Down || keyEvent->key() == Qt::Key_Up) &&
                visible[at]->property("section") == "Quick access")
                step = qMax(1, pcColumns);
            auto dest = visible[qBound(0, at < 0 ? 0 : at + (next ? step : -step), int(visible.size()) - 1)];
            dest->setFocus();
            pc->ensureWidgetVisible(dest);
            return true;
        }
        if (keyEvent->key() == Qt::Key_Backspace) {
            if (w->winKeys || isPC())
                go(-1);
            else
                up();
            return true;
        }
        if (keyEvent->key() == Qt::Key_Escape) {
            if (!tab().spec.query.isEmpty()) {
                tab().spec.query.clear();
                tab().spec.recursive = false;
                w->search->clear();
                refresh();
            } else
                table->clearSelection();
            return true;
        }
        if (i && i->dir() && !model->dataSet.grid &&
            (keyEvent->key() == Qt::Key_Left || keyEvent->key() == Qt::Key_Right)) {
            if (tab().spec.expanded.contains(i->path) != (keyEvent->key() == Qt::Key_Right))
                toggle(*i);
            return true;
        }
    }
    if (o != table->viewport())
        return false;
    if (type == QEvent::Resize && current >= 0)
        resizeTimer.start();
    if (type == QEvent::Leave)
        hover.clear();
    if (type == QEvent::ContextMenu) {
        activate();
        w->fileMenu(static_cast<QContextMenuEvent*>(e)->globalPos());
        return true;
    }
    if (type == QEvent::Wheel) {
        auto wheel = static_cast<QWheelEvent*>(e);
        if (wheel->modifiers() & Qt::ControlModifier) {
            if (wheel->angleDelta().y() <= 0 && tab().tile <= 96)
                format(1);
            else
                format(2, tab().tile + (wheel->angleDelta().y() > 0 ? 16 : -16));
            return true;
        }
    }
    if (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick) {
        auto mouse = static_cast<QMouseEvent*>(e);
        if (mouse->button() == Qt::BackButton || mouse->button() == Qt::ForwardButton) {
            go(mouse->button() == Qt::BackButton ? -1 : 1);
            return true;
        }
        auto idx = table->indexAt(mouse->pos());
        auto i = model->item(idx);
        if (mouse->button() == Qt::MiddleButton) {
            open(idx, true);
            return true;
        }
        if (!i && type == QEvent::MouseButtonDblClick && mouse->button() == Qt::LeftButton &&
            w->prefs.value("dblUp", true).toBool()) {
            up();
            return true;
        }
        if (i && mouse->button() == Qt::LeftButton && (!idx.column() || model->dataSet.grid)) {
            auto at = mouse->pos() - table->visualRect(idx).topLeft();
            int x = at.x() - i->depth * 18;
            if (!model->dataSet.grid || i->depth || at.y() < 31) {
                if (w->checks && !i->depth && x >= 0 && x < 20) {
                    auto flags = QItemSelectionModel::SelectionFlags(QItemSelectionModel::Toggle);
                    if (!model->dataSet.grid)
                        flags |= QItemSelectionModel::Rows;
                    table->selectionModel()->select(idx, flags);
                    return true;
                }
                if (w->checks && !i->depth)
                    x -= 20;
                if (x >= 0 && x < 21 && i->dir() && !i->link()) {
                    if (type == QEvent::MouseButtonPress)
                        toggle(*i);
                    return true;
                }
            }
            if (i->depth && mouse->modifiers() == Qt::NoModifier) {
                open(idx);
                return true;
            }
        }
    }
    if (type == QEvent::DragEnter || type == QEvent::DragMove || type == QEvent::Drop) {
        auto drop = static_cast<QDropEvent*>(e);
        if (!drop->mimeData()->hasUrls())
            return false;
        bool move = drop->modifiers() & Qt::ShiftModifier;
        if (type == QEvent::Drop) {
            auto i = model->item(table->indexAt(drop->position().toPoint()));
            auto sources = localFiles(drop->mimeData());
            auto dest = i && i->dir() ? i->path : path();
            if (drop->modifiers() & Qt::AltModifier) {
                w->runTask("Create shortcuts", [sources, dest](Stop cancel) {
                    for (auto& source : sources) {
                        if (*cancel)
                            break;
                        auto to = join(dest, base(source) + " - Shortcut.lnk");
                        if (QFileInfo::exists(to) || !shortcut(source, to))
                            return "Could not create " + native(to);
                    }
                    return QString();
                });
            } else {
                if (drop->source() && drop->modifiers() == Qt::NoModifier && !sources.isEmpty())
                    move = dest.left(3).compare(sources.first().left(3), Qt::CaseInsensitive) == 0;
                if (drop->modifiers() & Qt::ControlModifier)
                    move = false;
                w->transfer(sources, dest, move);
            }
        }
        // The app performs a move itself. The drag source must never delete the originals.
        drop->setDropAction(Qt::CopyAction);
        drop->accept();
        return true;
    }
    if (type == QEvent::ToolTip && w->prefs.value("tips", true).toBool()) {
        auto help = static_cast<QHelpEvent*>(e);
        auto i = model->item(table->indexAt(help->pos()));
        if (!i)
            return true;
        hover = i->path;
        auto global = help->globalPos();
        QString desc = native(i->path).toHtmlEscaped() + "<br>" + bytes(i->size) + " · " +
                       QDateTime::fromMSecsSinceEpoch(i->time).toString();
        QToolTip::showText(global, desc, table);
        if (i->kind() == "picture") {
            auto item = *i;
            background(
                this, pools->media,
                [item] {
                    auto img = thumbnail(item, 184);
                    QByteArray b;
                    QBuffer buffer(&b);
                    buffer.open(QIODevice::WriteOnly);
                    img.save(&buffer, "PNG");
                    return QString("<img src='data:image/png;base64,%1'><br>%2")
                        .arg(QString::fromLatin1(b.toBase64()),
                             photoDetails(item.path).toHtmlEscaped().replace("\n", "<br>"));
                },
                [this, global, desc, item](QString html) {
                    if (hover == item.path && (QCursor::pos() - global).manhattanLength() < 8)
                        QToolTip::showText(global, desc + "<br>" + html, table);
                });
        }
        return true;
    }
    return false;
}
void Pane::up() {
    if (isPC())
        return;
    auto parent = QFileInfo(path()).absolutePath();
    navigate(parent == path() ? "::pc" : parent);
}
