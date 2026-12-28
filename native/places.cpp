#include "ui.h"

void Pane::arrangePC() {
    auto page = pc->widget();
    if (!page || !isPC())
        return;
    auto grid = static_cast<QGridLayout*>(page->layout());
    int cols = qBound(1, (pc->viewport()->width() - 46) / 208, 4);
    if (cols == pcColumns)
        return;
    pcColumns = cols;
    // Reflow existing controls without restarting drive queries or losing keyboard focus.
    while (auto cell = grid->takeAt(0))
        delete cell;
    grid->addWidget(page->findChild<QWidget*>("heading"), 0, 0, 1, cols);
    int row = 1;
    for (QString section : {"Quick access", "Devices and drives", "Favorites", "Recent files"}) {
        auto title = page->findChild<QLabel*>(section);
        int col = 0, span = section == "Quick access" || section == "Favorites" ? 1 : cols;
        bool empty = true;
        for (auto card : cards) {
            if (card->isHidden() || card->property("section").toString() != section)
                continue;
            if (empty) {
                grid->addWidget(title, row++, 0, 1, cols);
                empty = false;
            }
            grid->addWidget(card, row, col, 1, span);
            col += span;
            if (col == cols) {
                col = 0;
                ++row;
            }
        }
        if (col)
            ++row;
        title->setVisible(!empty);
    }
}
void Pane::filterPC() {
    int visible = 0;
    QString filter = tab().spec.query;
    for (auto card : cards) {
        bool match = card->accessibleName().contains(filter, Qt::CaseInsensitive) ||
                     card->toolTip().contains(filter, Qt::CaseInsensitive);
        card->setVisible(match);
        visible += match;
    }
    pcColumns = 0;
    arrangePC();
    status->setText(QString("%1 locations and files").arg(visible));
    space->clear();
    folderCount->parentWidget()->hide();
    fileCount->parentWidget()->hide();
}
void Pane::showPC() {
    pc->setUpdatesEnabled(false);
    cards.clear();
    if (auto old = pc->takeWidget())
        old->deleteLater();
    auto page = new QWidget;
    page->setObjectName("placesPage");
    auto grid = new QGridLayout(page);
    grid->setContentsMargins(30, 28, 30, 30);
    grid->setSpacing(14);
    grid->setAlignment(Qt::AlignTop);
    auto heading = new QWidget(page);
    heading->setObjectName("heading");
    auto row = new QHBoxLayout(heading);
    row->setContentsMargins(0, 0, 0, 0);
    auto title = new QLabel("This PC");
    title->setObjectName("pcTitle");
    row->addWidget(title, 1);
    auto graph = new QToolButton;
    graph->setIcon(art("graph"));
    graph->setText("Graph view");
    graph->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    row->addWidget(graph);
    connect(graph, &QToolButton::clicked, this, [this] {
        activate();
        w->graph();
    });
    for (QString section : {"Quick access", "Devices and drives", "Favorites", "Recent files"}) {
        auto label = new QLabel(section, page);
        label->setObjectName(section);
        label->setProperty("pcHeading", true);
        label->setContentsMargins(0, 16, 0, 0);
    }
    auto add = [this, page](QString section, QString target, QString name, QIcon icon) {
        bool disk = section == "Devices and drives";
        bool file = section == "Recent files";
        auto card = new QPushButton(page);
        card->setObjectName("placeCard");
        card->setProperty("section", section);
        card->setAccessibleName(name);
        card->setToolTip(native(target));
        card->setCursor(Qt::PointingHandCursor);
        card->setFixedHeight(disk ? 96 : 56);
        card->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        auto layout = new QHBoxLayout(card);
        layout->setContentsMargins(13, 6, 13, 6);
        layout->setSpacing(10);
        auto artLabel = new QLabel;
        int side = disk ? 46 : file ? 24 : 36;
        artLabel->setPixmap(icon.pixmap(QSize(side, side), devicePixelRatioF()));
        layout->addWidget(artLabel);
        auto col = new QVBoxLayout;
        col->setSpacing(6);
        col->setAlignment(Qt::AlignVCenter);
        layout->addLayout(col, 1);
        auto label = new QLabel(name);
        label->setObjectName("placeName");
        label->setTextFormat(Qt::PlainText);
        label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        col->addWidget(label);
        if (disk) {
            auto bar = new QProgressBar;
            bar->setTextVisible(false);
            bar->setFixedHeight(6);
            bar->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            col->addWidget(bar);
            auto detail = new QLabel("Checking space…");
            detail->setObjectName("capacity");
            detail->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            col->addWidget(detail);
            auto revision = pcRevision;
            background(
                this, pools->analysis,
                [target] {
                    QStorageInfo volume(target);
                    return std::make_tuple(volume.displayName(), volume.bytesAvailable(),
                                           volume.bytesTotal());
                },
                [this, revision, target, label, card, bar,
                 detail](std::tuple<QString, qint64, qint64> result) {
                    if (revision != pcRevision || !isPC())
                        return;
                    auto [name, free, total] = result;
                    if (name.isEmpty() || clean(name) == target)
                        name = "Local Disk";
                    label->setText(name + " (" + native(target).chopped(1) + ")");
                    card->setAccessibleName(label->text());
                    if (total > 0) {
                        bar->setValue(qBound(0, int(100. - 100. * free / total), 100));
                        detail->setText(bytes(free) + " free of " + bytes(total));
                    } else {
                        bar->hide();
                        detail->setText("Capacity unavailable");
                    }
                    if (!tab().spec.query.isEmpty())
                        filterPC();
                });
        }
        for (auto child : card->findChildren<QWidget*>())
            child->setAttribute(Qt::WA_TransparentForMouseEvents);
        card->installEventFilter(this);
        connect(card, &QPushButton::clicked, this, [this, file, target] {
            activate();
            if (file)
                w->open(target);
            else
                navigate(target);
        });
        cards.append(card);
    };
    QSet<QString> seen;
    int idx = 0;
    for (int n = 0; n < w->places->count(); ++n) {
        auto entry = w->places->item(n);
        auto target = entry->data(Qt::UserRole).toString();
        if (target == "::pc" || target.startsWith("shell:") || target == QDir::homePath() ||
            seen.contains(target))
            continue;
        seen.insert(target);
        add(idx < 6 ? "Quick access" : "Favorites", target, entry->text(), placeArt(idx));
        ++idx;
    }
    for (auto& drive : QDir::drives())
        add("Devices and drives", drive.absoluteFilePath(), native(drive.absoluteFilePath()), placeArt(-1));
    add("Favorites", QDir::homePath(), "Home", art("home", blueInk()));
    if (w->track)
        for (auto& p : w->recent.mid(0, 8))
            add("Recent files", p, base(p), art("docs", blueInk()));
    pc->setWidget(page);
    filterPC();
    pc->setUpdatesEnabled(true);
}
