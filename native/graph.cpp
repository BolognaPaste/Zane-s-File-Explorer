#include "ui.h"
#include <cmath>
namespace {
struct Vertex {
    QString path;
    int parent = -1;
    bool dir = true, open = false;
    QGraphicsRectItem* box = nullptr;
    QGraphicsLineItem* edge = nullptr;
    QPointF velocity;
};
class Diagram final : public QGraphicsView {
  public:
    std::function<void()> expand;
    using QGraphicsView::QGraphicsView;
    void mouseDoubleClickEvent(QMouseEvent* e) override {
        if (itemAt(e->pos()))
            expand();
        else
            QGraphicsView::mouseDoubleClickEvent(e);
    }
    void wheelEvent(QWheelEvent* e) override {
        double s = e->angleDelta().y() > 0 ? 1.16 : 1. / 1.16;
        if (transform().m11() * s > .12 && transform().m11() * s < 5)
            scale(s, s);
    }
};
} // namespace
void Window::graph() {
    QDialog d(this);
    d.resize(990, 670);
    d.setWindowTitle("Folder graph");
    auto col = new QVBoxLayout(&d);
    QGraphicsScene scene;
    auto view = new Diagram(&scene);
    view->setRenderHint(QPainter::Antialiasing);
    view->setDragMode(QGraphicsView::ScrollHandDrag);
    view->setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    view->setSceneRect(-6000, -6000, 12000, 12000);
    col->addWidget(view);
    auto row = new QHBoxLayout;
    col->addLayout(row);
    auto toggle = new QCheckBox("Include files");
    row->addWidget(toggle);
    auto slider = [&](QString title, int min, int max, int value) {
        row->addWidget(new QLabel(title));
        auto control = new QSlider(Qt::Horizontal);
        control->setRange(min, max);
        control->setValue(value);
        row->addWidget(control);
        return control;
    };
    auto repulsion = slider("Repulsion", 1, 100, 42), distance = slider("Link length", 70, 450, 180);
    auto expandButton = new QPushButton("Expand / collapse");
    auto go = new QPushButton("Open");
    row->addWidget(expandButton);
    row->addWidget(go);
    auto status =
        new QLabel("Double-click to expand a folder. Drag nodes to reposition them. Scroll to zoom.");
    col->addWidget(status);
    QMap<int, Vertex> nodes;
    int next = 0;
    auto add = [&](int parent, QString path, bool dir, QPointF pos) {
        auto id = next++;
        auto box =
            scene.addRect(-64, -14, 128, 28, QPen(QColor(dir ? "#3985ce" : "#8c9cac")), palette().base());
        box->setFlags(QGraphicsItem::ItemIsSelectable | QGraphicsItem::ItemIsMovable);
        box->setData(0, id);
        box->setPos(pos);
        box->setToolTip(native(path));
        auto label = scene.addSimpleText(
            fontMetrics().elidedText(path.isEmpty() ? "This PC" : base(path), Qt::ElideMiddle, 122));
        label->setParentItem(box);
        label->setAcceptedMouseButtons(Qt::NoButton);
        label->setBrush(palette().text());
        label->setPos(-label->boundingRect().width() / 2, -9);
        QGraphicsLineItem* edge = nullptr;
        if (parent >= 0) {
            edge = scene.addLine(QLineF(nodes[parent].box->pos(), pos), QPen(QColor("#7c9bb9")));
            edge->setZValue(-1);
        }
        nodes.insert(id, {path, parent, dir, false, box, edge, {}});
    };
    add(-1, {}, true, {});
    nodes[0].open = true;
    QStringList roots{active->path(),
                      QDir::homePath(),
                      documents(),
                      downloads(),
                      QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
                      QStandardPaths::writableLocation(QStandardPaths::MusicLocation)};
    roots += pins;
    for (auto& drive : QDir::drives())
        roots.append(drive.absoluteFilePath());
    roots.removeAll("::pc");
    roots.removeDuplicates();
    roots.removeAll(QString());
    for (int i = 0; i < qMin(40, int(roots.size())); ++i) {
        auto angle = 6.283185 * i / qMin(40, int(roots.size()));
        add(0, roots[i], true, {290 * std::cos(angle), 200 * std::sin(angle)});
    }
    auto selected = [&] {
        auto list = scene.selectedItems();
        return list.isEmpty() ? -1 : list.first()->data(0).toInt();
    };
    QTimer tick;
    tick.setInterval(24);
    int frames = 0;
    auto restart = [&] {
        frames = 100;
        if (!tick.isActive())
            tick.start();
    };
    connect(repulsion, &QSlider::valueChanged, &d, restart);
    connect(distance, &QSlider::valueChanged, &d, restart);
    connect(&scene, &QGraphicsScene::selectionChanged, &d, restart);
    connect(&tick, &QTimer::timeout, &d, [&] {
        if (scene.mouseGrabberItem())
            frames = 80;
        if (--frames <= 0) {
            tick.stop();
            return;
        }
        for (auto& v : nodes) {
            if (v.parent < 0)
                continue;
            auto delta = nodes[v.parent].box->pos() - v.box->pos();
            double len = std::max(1., std::hypot(delta.x(), delta.y()));
            auto spring = delta * (.018 * (len - distance->value()) / len);
            v.velocity += spring;
            nodes[v.parent].velocity -= spring;
        }
        for (auto a = nodes.begin(); a != nodes.end(); ++a) {
            for (auto b = std::next(a); b != nodes.end(); ++b) {
                auto diff = a->box->pos() - b->box->pos();
                auto sq = QPointF::dotProduct(diff, diff);
                if (sq > 320000)
                    continue;
                auto force = diff * (repulsion->value() * 180. / std::pow(qMax(180., sq), 1.5));
                a->velocity += force;
                b->velocity -= force;
            }
        }
        for (auto& v : nodes) {
            if (v.parent < 0 || v.box == scene.mouseGrabberItem()) {
                v.velocity = {};
                continue;
            }
            v.velocity *= .79;
            v.box->moveBy(v.velocity.x(), v.velocity.y());
            v.edge->setLine(QLineF(nodes[v.parent].box->pos(), v.box->pos()));
        }
    });
    auto stop = token();
    auto expand = [&] {
        auto id = selected();
        if (id <= 0 || !nodes[id].dir)
            return;
        auto& root = nodes[id];
        if (root.open) {
            QSet<int> remove;
            for (auto it = nodes.cbegin(); it != nodes.cend(); ++it)
                if (it->parent == id || remove.contains(it->parent))
                    remove.insert(it.key());
            for (int child : remove) {
                auto v = nodes.take(child);
                delete v.edge;
                delete v.box;
            }
            root.open = false;
            restart();
            return;
        }
        root.open = true;
        Spec spec;
        spec.path = root.path;
        spec.hidden = hidden;
        spec.view = 1;
        status->setText("Reading " + native(spec.path));
        background(
            &d, pools->scan, [spec, stop] { return scanFolder(spec, stop); },
            [&, id](Listing result) {
                if (!nodes.contains(id) || !nodes[id].open)
                    return;
                int count = 0;
                for (auto& i : result.items) {
                    if (!i.dir() && !toggle->isChecked())
                        continue;
                    if (count >= 40 || nodes.size() >= 300)
                        break;
                    auto angle = 2.39996 * count;
                    add(id, i.path, i.dir(),
                        nodes[id].box->pos() + QPointF(130 * std::cos(angle), 115 * std::sin(angle)));
                    ++count;
                }
                status->setText(
                    result.error.isEmpty()
                        ? QString("%1 children shown · up to 40 per branch and 300 nodes total").arg(count)
                        : result.error);
                restart();
            });
    };
    view->expand = expand;
    connect(expandButton, &QPushButton::clicked, &d, expand);
    connect(go, &QPushButton::clicked, &d, [&] {
        auto id = selected();
        if (id <= 0)
            return;
        auto& v = nodes[id];
        if (v.dir)
            active->navigate(v.path);
        else
            open(v.path);
        d.accept();
    });
    restart();
    d.exec();
    *stop = true;
    tick.stop();
    disconnect(&scene, nullptr, &d, nullptr);
}
