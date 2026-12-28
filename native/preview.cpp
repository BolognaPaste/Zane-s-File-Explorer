#include "ui.h"
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QVideoWidget>
#include <QPdfDocument>
#include <QPdfView>
class LocalText final : public QTextBrowser {
    QVariant loadResource(int, const QUrl&) override { return {}; }
};
Preview::Preview(QWidget* parent) : QWidget(parent) {
    auto layout = new QVBoxLayout(this);
    setObjectName("preview");
    setAttribute(Qt::WA_StyledBackground);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(12);
    heading = new QLabel("Preview");
    heading->setWordWrap(true);
    heading->setTextFormat(Qt::PlainText);
    heading->setObjectName("previewName");
    content = new QStackedWidget;
    layout->addWidget(content, 1);
    image = new QLabel;
    image->setObjectName("previewImage");
    image->setAlignment(Qt::AlignCenter);
    image->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    content->addWidget(image);
    text = new LocalText;
    text->setOpenLinks(false);
    content->addWidget(text);
    pdf = new QPdfDocument(this);
    pdfView = new QPdfView;
    pdfView->setDocument(pdf);
    pdfView->setPageMode(QPdfView::PageMode::MultiPage);
    pdfView->setZoomMode(QPdfView::ZoomMode::FitToWidth);
    content->addWidget(pdfView);
    video = new QVideoWidget;
    content->addWidget(video);
    player = new QMediaPlayer(this);
    player->setAudioOutput(new QAudioOutput(player));
    player->setVideoOutput(video);
    controls = new QWidget;
    auto row = new QHBoxLayout(controls);
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(button(this, 0xe768, "Play / pause", [this] {
        if (player->isPlaying())
            player->pause();
        else
            player->play();
    }));
    seek = new QSlider(Qt::Horizontal);
    seek->setRange(0, 1000);
    row->addWidget(seek);
    layout->addWidget(controls);
    layout->addWidget(heading);
    controls->hide();
    connect(seek, &QSlider::sliderMoved, this,
            [this](int n) { player->setPosition(player->duration() * n / 1000); });
    connect(player, &QMediaPlayer::positionChanged, this, [this](qint64 pos) {
        if (!seek->isSliderDown() && player->duration())
            seek->setValue(int(pos * 1000 / player->duration()));
    });
    connect(player, &QMediaPlayer::errorOccurred, this,
            [this] { info->setText(player->errorString().toHtmlEscaped()); });
    info = new QLabel;
    info->setWordWrap(true);
    info->setObjectName("previewInfo");
    info->setTextFormat(Qt::RichText);
    info->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    info->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    info->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(info);
    layout->addStretch(0);
    setMinimumWidth(170);
}
void Preview::showItem(Item i, bool details) {
    *stop = true;
    stop = token();
    auto flag = stop;
    player->stop();
    player->setSource({});
    controls->hide();
    pdf->close();
    text->clear();
    image->clear();
    content->setMaximumHeight(QWIDGETSIZE_MAX);
    static_cast<QVBoxLayout*>(layout())->setStretch(layout()->count() - 1, 0);
    content->setCurrentWidget(image);
    heading->setText(i.path.isEmpty() ? "Select an item" : i.name);
    info->clear();
    info->setToolTip({});
    if (i.path.isEmpty()) {
        image->setPixmap(art("prev").pixmap(58, 58));
        content->setMaximumHeight(160);
        static_cast<QVBoxLayout*>(layout())->setStretch(layout()->count() - 1, 1);
        return;
    }
    auto k = i.kind();
    QString fields;
    auto field = [&](QString key, QString value) {
        fields += "<tr><td width='72' style='color:" + muted().name() + "'>" + key + "</td><td>" +
                  value.toHtmlEscaped() + "</td></tr>";
    };
    if (!i.dir() || i.measured)
        field("Size", bytes(i.size));
    auto stamp = [](qint64 time) {
        return QDateTime::fromMSecsSinceEpoch(time).toString("MMM d, yyyy, h:mm AP");
    };
    field("Created", stamp(i.created));
    field("Attributes", i.flags().isEmpty() ? "Normal" : i.flags());
    field("Modified", stamp(i.time));
    auto location = native(QFileInfo(i.path).absolutePath());
    field("Location", location);
    info->setToolTip(native(i.path));
    info->setText("<span style='color:" + muted().name() + "'>" + i.type().toHtmlEscaped() +
                  "</span><br><br><table cellspacing='0' cellpadding='3'>" + fields + "</table>");
    if (details && i.dir()) {
        background(
            this, pools->analysis, [i, flag] { return folderStats(i.path, flag); },
            [this, flag](QString s) {
                if (!*flag)
                    info->setText(info->text() + "<br>" + s.toHtmlEscaped().replace("\n", "<br>"));
            });
    }
    if (!details && i.ext == "pdf") {
        pdf->load(i.path);
        content->setCurrentWidget(pdfView);
        return;
    }
    if (!details && (k == "video" || k == "music")) {
        controls->show();
        player->setSource(QUrl::fromLocalFile(i.path));
        if (k == "video") {
            content->setCurrentWidget(video);
            return;
        }
    }
    if (!details && !i.dir() &&
        QString(" txt md markdown js mjs ts json xml html css cpp c h hpp rs py log ini toml yaml yml csv "
                "ps1 bat java go sh sql svg ")
            .contains(" " + i.ext + " ")) {
        background(
            this, pools->media,
            [i] {
                QFile f(i.path);
                return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.read(512 * 1024)) : f.errorString();
            },
            [this, i, flag](QString s) {
                if (*flag)
                    return;
                content->setCurrentWidget(text);
                if (i.ext == "md" || i.ext == "markdown")
                    text->setMarkdown(s);
                else
                    text->setPlainText(s);
            });
        return;
    }
    auto size = content->size().expandedTo({180, 140});
    background(
        this, pools->media,
        [i, size, flag] {
            if (*flag)
                return QPair<QImage, QString>{};
            return qMakePair(thumbnail(i, qMax(size.width(), size.height())),
                             i.kind() == "picture" ? photoDetails(i.path) : QString());
        },
        [this, flag, i](QPair<QImage, QString> result) {
            if (*flag)
                return;
            if (result.first.isNull()) {
                content->setMaximumHeight(160);
                static_cast<QVBoxLayout*>(layout())->setStretch(layout()->count() - 1, 1);
                image->setPixmap(itemArt(i).pixmap(68, 68));
            } else
                image->setPixmap(QPixmap::fromImage(
                    result.first.scaled(content->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
            if (!result.second.isEmpty())
                info->setText(info->text() + "<br>" + result.second.toHtmlEscaped().replace("\n", "<br>"));
        });
}
void Preview::slideshow(Pane* p) {
    QList<Item> pictures;
    int n = 0;
    auto selected = p->selected().value(0);
    for (auto& i : p->model->dataSet.items)
        if (i.kind() == "picture") {
            if (i.path == selected)
                n = int(pictures.size());
            pictures.append(i);
        }
    if (pictures.isEmpty()) {
        QMessageBox::information(this, "Slideshow", "No pictures in this view.");
        return;
    }
    QDialog d(window());
    d.setWindowTitle("Slideshow");
    auto col = new QVBoxLayout(&d);
    auto slide = new QLabel;
    slide->setAlignment(Qt::AlignCenter);
    slide->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    col->addWidget(slide, 1);
    QTimer timer;
    timer.setInterval(4000);
    auto row = new QHBoxLayout;
    col->addLayout(row);
    auto show = [&](int delta) {
        n = (n + delta + int(pictures.size())) % int(pictures.size());
        auto i = pictures[n];
        d.setWindowTitle(i.name);
        auto size = slide->size();
        background(
            &d, pools->media, [i, size] { return thumbnail(i, qMax(size.width(), size.height())); },
            [slide, &n, index = n](QImage img) {
                if (index == n)
                    slide->setPixmap(QPixmap::fromImage(
                        img.scaled(slide->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
            });
    };
    row->addStretch();
    row->addWidget(button(&d, 0xe72b, "Previous", [&] { show(-1); }));
    row->addWidget(button(&d, 0xe769, "Play / pause", [&] {
        if (timer.isActive())
            timer.stop();
        else
            timer.start();
    }));
    row->addWidget(button(&d, 0xe72a, "Next", [&] { show(1); }));
    row->addStretch();
    connect(&timer, &QTimer::timeout, &d, [&] { show(1); });
    timer.start();
    d.resize(1000, 720);
    QTimer::singleShot(0, &d, [&] { show(0); });
    d.exec();
}
