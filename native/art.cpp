#include "ui.h"
#include <QSvgRenderer>

// The explorer's original 24-unit paths from index.html and panes.js.
static const QHash<QString, QString> paths{
    {"back", R"(<path d="M19 12H5m6-6-6 6 6 6"/>)"},
    {"fwd", R"(<path d="M5 12h14m-6-6 6 6-6 6"/>)"},
    {"up", R"(<path d="M12 19V5m-6 6 6-6 6 6"/>)"},
    {"refresh", R"(<path d="M20 12a8 8 0 1 1-2.34-5.66L20 8.5M20 4v4.5h-4.5"/>)"},
    {"search", R"(<circle cx="11" cy="11" r="6.5"/><path d="m20 20-4.2-4.2"/>)"},
    {"side", R"(<rect x="3" y="4" width="18" height="16" rx="2.5"/><path d="M9.5 4v16"/>)"},
    {"prev", R"(<rect x="3" y="4" width="18" height="16" rx="2.5"/><path d="M14.5 4v16"/>)"},
    {"panes", R"(<rect x="3" y="4" width="18" height="16" rx="2.5"/><path d="M12 4v16"/>)"},
    {"plus", R"(<path d="M12 5v14M5 12h14"/>)"},
    {"x", R"(<path d="m6.5 6.5 11 11m0-11-11 11"/>)"},
    {"dn", R"(<path d="m6 9.5 6 6 6-6"/>)"},
    {"folder",
     R"(<path d="M3 7.5A2.5 2.5 0 0 1 5.5 5H9l2 2.2h7.5A2.5 2.5 0 0 1 21 9.7v7.8a2.5 2.5 0 0 1-2.5 2.5h-13A2.5 2.5 0 0 1 3 17.5z"/>)"},
    {"file",
     R"(<path d="M14 3H7.5A2.5 2.5 0 0 0 5 5.5v13A2.5 2.5 0 0 0 7.5 21h9a2.5 2.5 0 0 0 2.5-2.5V8z"/><path d="M14 3v5h5"/>)"},
    {"docs",
     R"(<path d="M14 3H7.5A2.5 2.5 0 0 0 5 5.5v13A2.5 2.5 0 0 0 7.5 21h9a2.5 2.5 0 0 0 2.5-2.5V8z"/><path d="M14 3v5h5"/><path d="M9 13h6M9 16.5h6"/>)"},
    {"note",
     R"(<path d="M14 3H7.5A2.5 2.5 0 0 0 5 5.5v13A2.5 2.5 0 0 0 7.5 21h9a2.5 2.5 0 0 0 2.5-2.5V8z"/><path d="M14 3v5h5"/><path d="m10.6 11.5-1.1 7M14.6 11.5l-1.1 7M8.8 13.6h6.8M8.4 16.4h6.8"/>)"},
    {"code",
     R"(<path d="M14 3H7.5A2.5 2.5 0 0 0 5 5.5v13A2.5 2.5 0 0 0 7.5 21h9a2.5 2.5 0 0 0 2.5-2.5V8z"/><path d="M14 3v5h5"/><path d="m10 12.5-2 2.25 2 2.25M14 12.5l2 2.25-2 2.25"/>)"},
    {"pics",
     R"(<rect x="3" y="4" width="18" height="16" rx="2.5"/><circle cx="9" cy="10" r="1.8"/><path d="m21 15.5-4.5-4.5L6 20"/>)"},
    {"vids", R"(<rect x="3" y="5.5" width="13" height="13" rx="2.5"/><path d="m16 10.5 5-3v9l-5-3"/>)"},
    {"music",
     R"(<path d="M9 18V5.5l11-2V16"/><circle cx="6.5" cy="18" r="2.5"/><circle cx="17.5" cy="16" r="2.5"/>)"},
    {"zip",
     R"(<rect x="3.5" y="4" width="17" height="5" rx="1.5"/><path d="M5 9v9.5A1.5 1.5 0 0 0 6.5 20h11a1.5 1.5 0 0 0 1.5-1.5V9M10 13h4"/>)"},
    {"app",
     R"(<rect x="3" y="4" width="18" height="16" rx="2.5"/><path d="M3 9h18M6.5 6.5h.01M9 6.5h.01"/>)"},
    {"pc", R"(<rect x="2.5" y="4" width="19" height="12.5" rx="2"/><path d="M8 20.5h8M12 16.5v4"/>)"},
    {"desk", R"(<rect x="3" y="4" width="18" height="12.5" rx="2"/><path d="M3 13h18M9 20.5h6M12 16.5v4"/>)"},
    {"down", R"(<path d="M12 4v11m-5-5 5 5 5-5M5 20h14"/>)"},
    {"home", R"(<path d="M3.5 11 12 4l8.5 7M5.5 9.5v10h4.5v-6h4v6h4.5v-10"/>)"},
    {"star", R"(<path d="m12 3.8 2.5 5.2 5.7.8-4.1 4 1 5.6-5.1-2.7-5.1 2.7 1-5.6-4.1-4 5.7-.8z"/>)"},
    {"cut",
     R"(<circle cx="6.5" cy="6.5" r="2.5"/><circle cx="6.5" cy="17.5" r="2.5"/><path d="M8.6 8 20 18M8.6 16 20 6"/>)"},
    {"copy",
     R"(<rect x="8.5" y="8.5" width="12" height="12" rx="2"/><path d="M15.5 8.5V6a2 2 0 0 0-2-2H6a2 2 0 0 0-2 2v7.5a2 2 0 0 0 2 2h2.5"/>)"},
    {"paste",
     R"(<path d="M9 4.5H7a2 2 0 0 0-2 2V19a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2V6.5a2 2 0 0 0-2-2h-2"/><rect x="9" y="3" width="6" height="3.5" rx="1"/>)"},
    {"ren", R"(<path d="m4 20 1-4.2L16.3 4.5a2.1 2.1 0 0 1 3 3L8 18.8zM14 7l3 3"/>)"},
    {"trash",
     R"(<path d="M4 7h16M10 11v6M14 11v6M6 7l.9 11.6a2 2 0 0 0 2 1.9h6.2a2 2 0 0 0 2-1.9L18 7M9 7V4.5h6V7"/>)"},
    {"view",
     R"(<rect x="3.5" y="3.5" width="7" height="7" rx="1.5"/><rect x="13.5" y="3.5" width="7" height="7" rx="1.5"/><rect x="3.5" y="13.5" width="7" height="7" rx="1.5"/><rect x="13.5" y="13.5" width="7" height="7" rx="1.5"/>)"},
    {"list", R"(<path d="M8.5 6h12M8.5 12h12M8.5 18h12M4 6h.01M4 12h.01M4 18h.01"/>)"},
    {"info", R"(<circle cx="12" cy="12" r="8.5"/><path d="M12 11v5.5M12 7.8h.01"/>)"},
    {"graph",
     R"(<circle cx="6" cy="7" r="2.5"/><circle cx="18" cy="6.5" r="2.5"/><circle cx="13" cy="18" r="2.5"/><path d="m8.5 6.9 7-.3M7.4 9.1l4.3 6.7M17.1 8.9l-3.2 6.8"/>)"},
    {"filter", R"(<path d="M3.5 5h17l-6.5 7.5V19l-4 1.5v-8z"/>)"},
    {"sendCopy",
     R"(<rect x="3" y="6" width="12" height="14" rx="2"/><path d="M7 6V4a1 1 0 0 1 1-1h10a1 1 0 0 1 1 1v3M9 13h13m-3-3 3 3-3 3"/>)"},
    {"sendMove", R"(<path d="M11 5H4v14h7M9 12h12m-5-5 5 5-5 5"/>)"},
};
bool night() {
    return qApp->palette().base().color().lightness() < 128;
}
QColor muted() {
    return QColor(night() ? "#a7b4c6" : "#516582");
}
QColor blueInk() {
    return QColor(night() ? "#82bcff" : "#2869ee");
}
static QIcon render(QString body, int w = 24, int h = 24) {
    QSvgRenderer svg(QString(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %1 %2">%3</svg>)")
                         .arg(w)
                         .arg(h)
                         .arg(body)
                         .toUtf8());
    QIcon result;
    for (int width : {16, 32, 64, 128}) {
        QPixmap pix(width, width * h / w);
        pix.fill(Qt::transparent);
        QPainter painter(&pix);
        svg.render(&painter);
        painter.end();
        result.addPixmap(pix);
        QPixmap faded(pix.size());
        faded.fill(Qt::transparent);
        QPainter f(&faded);
        f.setOpacity(.44);
        f.drawPixmap(0, 0, pix);
        f.end();
        result.addPixmap(faded, QIcon::Disabled);
    }
    return result;
}
QIcon art(QString name, QColor ink) {
    if (!ink.isValid())
        ink = muted();
    const auto key = name + ink.name();
    static QHash<QString, QIcon> cache;
    if (auto it = cache.constFind(key); it != cache.cend())
        return *it;
    QString fill = "none";
    if (name == "gold" || name == "star") {
        fill = night() ? "#ffce60" : "#f8c464";
        ink = QColor(night() ? "#dca43c" : "#d08c23");
        if (name == "gold")
            name = "folder";
    }
    auto svg =
        QString(
            R"(<g fill="%1" stroke="%2" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round">%3</g>)")
            .arg(fill, ink.name(), paths.value(name));
    return cache.insert(key, render(svg)).value();
}
// Folder and drive artwork from workspace.js.
QIcon placeArt(int n) {
    static const QStringList colors{"#448bfa", "#627eea", "#11ae98", "#9564e5", "#eb668e", "#ed893b"};
    static const QStringList glyphs{"desk", "docs", "down", "pics", "music", "vids"};
    static const QIcon disk = render(
        R"(<path d="M4 30 12 9Q13 6 17 6H47Q51 6 52 9L60 30Z" fill="#acbcd1"/><rect x="3" y="27" width="58" height="17" rx="5" fill="#637795"/><path stroke="#dfe7f4" stroke-linecap="round" stroke-width="3" d="M11 35h19"/><circle cx="51" cy="35" r="2.5" fill="#6bf1bb"/>)",
        64, 50);
    if (n < 0)
        return disk;
    static QHash<int, QIcon> cache;
    n = qMin(n, 6);
    if (!cache.contains(n)) {
        QString body =
            QString(R"svg(<path fill="currentColor" d="M3 10Q3 4 9 4H24L31 10H54Q60 10 60 16V43H3Z"/>
    <rect x="8" y="13" width="47" height="30" rx="3" fill="#fff" opacity=".78"/>
    <path fill="currentColor" d="M2 22Q2 18 6 18H58Q63 18 62 23L59 45Q58 50 53 50H11Q6 50 5 45Z"/>
    <path fill="white" opacity=".15" d="M2 22Q2 18 6 18H58Q63 18 62 23L59 45Q58 50 53 50H11Q6 50 5 45Z"/>
    <g transform="translate(21 23) scale(.9)" stroke="white" fill="none" stroke-width="2" stroke-linejoin="round" stroke-linecap="round">)svg")
                .replace("currentColor", colors.value(n, "#e5a32c")) +
            paths.value(glyphs.value(n, "folder")) + "</g>";
        cache.insert(n, render(body, 64, 54));
    }
    return cache.value(n);
}
QIcon itemArt(const Item& item) {
    auto kind = item.kind();
    if (item.dir())
        return art("gold");
    if (kind == "archive")
        return art("zip", QColor(night() ? "#ffcf60" : "#c08a02"));
    if (kind == "picture" || kind == "video")
        return art(kind == "picture" ? "pics" : "vids", QColor("#10b494"));
    if (kind == "music" || item.ext == "md")
        return art(kind == "music" ? "music" : "note", QColor(night() ? "#c192fc" : "#9157d4"));
    if (item.ext == "pdf")
        return art("docs", QColor(night() ? "#ff6666" : "#e83737"));
    if (QString(" css js html cpp h ts py rs json xml ").contains(" " + item.ext + " "))
        return art("code", QColor("#21bcb6"));
    return art("docs", blueInk());
}
