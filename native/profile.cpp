#include "ui.h"

const QStringList columnKeys{"name", "size", "type", "mtime", "attributes", "location", "ctime", "extension"};
static QString place(QString text) {
    static const QMap<QString, QString> places{
        {"Home", QDir::homePath()},
        {"pc", "::pc"},
        {"This PC", "::pc"},
        {"::pc", "::pc"},
        {"Downloads", downloads()},
        {"Documents", documents()},
        {"Desktop", QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)},
        {"Pictures", QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)},
        {"Music", QStandardPaths::writableLocation(QStandardPaths::MusicLocation)},
        {"Videos", QStandardPaths::writableLocation(QStandardPaths::MoviesLocation)}};
    if (places.contains(text))
        return places[text];
    return QDir::isAbsolutePath(text) ? clean(text) : QString();
}
static QStringList paths(QVariant v) {
    QStringList list;
    for (auto& entry : v.toList()) {
        auto p = place(entry.toString());
        if (!p.isEmpty())
            list.append(p);
    }
    return list;
}
static QVariantMap format(QVariantMap v, QVariantMap defaults) {
    auto sort = v.value("sk", defaults["sortk"]).toString();
    int group = int(QStringList{"none", "size", "type", "mtime", "name"}.indexOf(
        v.value("gb", defaults["groupby"]).toString()));
    int size = v.value("v").toInt();
    bool automatic = v.isEmpty() || v.value("autoView", false).toBool();
    return {{"view", automatic ? 0
                     : size    ? 2
                               : 1},
            {"tile", size ? qBound(64, size, 320) : 148},
            {"group", qMax(0, group)},
            {"desc", !v.value("asc", defaults.value("asc", true)).toBool()},
            {"sort", qMax(0, int(columnKeys.indexOf(sort)))}};
}
static QVariantMap convert(QVariantMap profile) {
    auto s = profile["settings"].toMap();
    QVariantMap out;
    auto flag = [&](QString old, QString key, bool fallback = false) {
        out[key] = s.value(old, fallback).toBool();
    };
    for (QString field :
         {"single", "sidebar", "hidden", "striped", "windowsKeys", "details", "h24", "dec", "classic"})
        flag(field, field);
    for (QString field :
         {"restore", "dual", "tips", "live", "dblUp", "confirmTrash", "confirmPerm", "motion"})
        flag(field, field, true);
    flag("mediaGrid", "autoMedia", true);
    flag("favbar", "favorites", true);
    flag("recent", "track", true);
    flag("queue", "serial");
    flag("prev", "preview");
    flag("ext", "extensions", true);
    flag("ff", "foldersFirst", true);
    flag("rem", "remember", true);
    flag("chk", "checks");
    out["tabsAbove"] = !s.value("bottomTabs", true).toBool();
    auto theme = s.value("theme", "light").toString().toLower();
    out["theme"] = theme == "dark" ? "Dark" : theme == "system" ? "System" : "Light";
    QColor color(s.value("accent", "#3875ed").toString());
    if (color.isValid())
        out["accent"] = color.name();
    out["fontPixels"] = qBound(9, s.value("fs", 13).toInt(), 24);
    int height = s.value("density", 22).toInt();
    out["rowHeight"] = height <= 24 ? 22 : height <= 30 ? 28 : 34;
    out["compact"] = out["rowHeight"].toInt() == 22;
    out["left/start"] = place(s.value("start", "Home").toString());
    out["right/start"] = place(s.value("rightStart", "Downloads").toString());
    out["defaultFormat"] = format({}, s);
    if (profile.contains("layout"))
        out["legacyLayout"] = profile["layout"].toMap();
    out["stacked"] = s.value("stacked", false).toBool();
    if (profile.contains("cols"))
        out["columnWidths"] = profile["cols"].toMap();
    if (profile.contains("columns"))
        out["columnOrder"] = profile["columns"].toStringList();
    if (profile.contains("collapsed"))
        out["collapsed"] = profile["collapsed"].toStringList();
    if (profile.contains("pins") || profile.contains("favorites")) {
        auto list = paths(profile["pins"]) + paths(profile["favorites"]);
        list.removeDuplicates();
        out["pins"] = list;
        out["favoriteFiles"] = paths(profile["favorites"]);
    }
    if (profile.contains("recent"))
        out["recent"] = paths(profile["recent"]);
    QVariantMap colors{{"Blue", "#4086ee"},
                       {"Green", "#25a680"},
                       {"Orange", "#ed8b37"},
                       {"Purple", "#9865e8"},
                       {"Rose", "#e15e85"}};
    auto views = profile["views"].toMap();
    for (auto it = views.begin(); it != views.end(); ++it) {
        auto path = place(it.key());
        if (!path.isEmpty())
            out[formatKey(path)] = format(it.value().toMap(), s);
    }
    auto tabs = [&](QVariant value) {
        QVariantList list;
        for (auto& entry : value.toList()) {
            auto v = entry.toMap();
            auto p = place(v.isEmpty() ? entry.toString() : v["p"].toString());
            if (p.isEmpty())
                continue;
            auto tab = out.value(formatKey(p), out.value("defaultFormat")).toMap();
            tab["path"] = p;
            tab["lock"] = v["locked"].toBool();
            tab["title"] = v["alias"].toString();
            tab["color"] = colors.value(v["color"].toString(), "");
            list.append(tab);
        }
        return list;
    };
    auto session = profile["session"].toMap();
    auto panes = session["p"].toList();
    if (panes.size() == 2) {
        out["rightActive"] = session["A"].toInt() == 1;
        for (int i = 0; i < 2; ++i) {
            auto pane = panes[i].toMap();
            auto list = tabs(pane["tabs"]);
            if (list.isEmpty())
                continue;
            QString side = i ? "right/" : "left/";
            out[side + "tabs"] = list;
            out[side + "index"] = qBound(0, pane["t"].toInt(), int(list.size() - 1));
        }
    }
    for (QString type : {"searches", "collections", "groups", "labels"}) {
        if (!profile.contains(type))
            continue;
        QVariantMap map;
        for (auto& entry : profile[type].toList()) {
            auto row = entry.toMap();
            auto name = row["name"].toString();
            if (type == "labels") {
                auto pair = entry.toList();
                if (pair.size() == 2 && colors.contains(pair[1].toString()))
                    map[place(pair[0].toString())] = colors[pair[1].toString()];
                continue;
            }
            if (name.isEmpty())
                continue;
            if (type == "groups")
                map[name] = tabs(row["tabs"]);
            if (type == "searches")
                map[name] = QStringList{place(row["p"].toString()), row["q"].toString()};
            if (type == "collections") {
                QStringList entries;
                for (auto& e : row["entries"].toList())
                    entries.append(place(e.toMap()["p"].toString()));
                entries.removeAll("");
                map[name] = entries;
            }
        }
        out[type == "searches" ? "queries" : type] = map;
    }
    QHash<QString, QString> commands{{"clipcut", "Cut"},
                                     {"clipcopy", "Copy"},
                                     {"paste", "Paste"},
                                     {"ren", "Rename"},
                                     {"del", "Delete"},
                                     {"select", "Select by pattern"},
                                     {"invert", "Invert selection"},
                                     {"flat", "Flat view"},
                                     {"sizes", "Calculate folder sizes"},
                                     {"duplicates", "Find duplicates"},
                                     {"terminal", "Open in terminal"},
                                     {"split", "Dual panes"},
                                     {"bp", "Preview pane"},
                                     {"tree", "Reveal in tree"},
                                     {"collections", "Saved items"},
                                     {"tabs", "Save tab group…"},
                                     {"bg", "Preferences…"},
                                     {"graph", "Folder graph"}};
    for (auto& value : profile["shortcuts"].toList()) {
        auto pair = value.toList();
        if (pair.size() == 2 && commands.contains(pair[0].toString()))
            out["shortcuts/" + commands[pair[0].toString()]] = pair[1].toString();
    }
    for (auto& id : profile["hiddenButtons"].toStringList())
        if (commands.contains(id))
            out["buttons/" + commands[id]] = false;
    return out;
}

// Read only the explicit explorer export. Keep the original and a restorable snapshot of Qt settings.
int importProfile(QString file, bool verify) {
    QFile input(file);
    if (!input.open(QIODevice::ReadOnly) || input.size() > 16 * 1024 * 1024)
        return 2;
    auto root = QJsonDocument::fromJson(input.readAll()).object();
    auto profile = root["profile"].toObject();
    if (root["schema"].toInt() != 1 || !profile["settings"].isObject())
        return 3;
    auto data = convert(profile.toVariantMap());
    QSettings settings;
    if (!verify) {
        auto backupPath = QFileInfo(file).absolutePath() + "/before-import-" +
                          QDateTime::currentDateTime().toString("yyyyMMdd-hhmmss-zzz") + ".ini";
        QSettings backup(backupPath, QSettings::IniFormat);
        for (auto& key : settings.allKeys())
            backup.setValue(key, settings.value(key));
        backup.sync();
        if (backup.status() != QSettings::NoError)
            return 4;
        if (profile.contains("layout"))
            settings.remove("outer");
        settings.remove("split");
        if (profile.contains("cols") || profile.contains("columns")) {
            settings.remove("left/header");
            settings.remove("right/header");
        }
        for (auto it = data.cbegin(); it != data.cend(); ++it)
            settings.setValue(it.key(), it.value());
        settings.setValue("migration/source", file);
        settings.setValue("migration/backup", backupPath);
        settings.sync();
        if (settings.status() != QSettings::NoError)
            return 5;
    }
    QSettings check;
    QStringList mismatch;
    for (auto it = data.cbegin(); it != data.cend(); ++it) {
        auto actual = check.value(it.key());
        if (!actual.isValid() || (!actual.convert(it->metaType())) || actual != it.value())
            mismatch.append(it.key());
    }
    QFile report(QFileInfo(file).absolutePath() + "/import-report.txt");
    if (report.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QTextStream log(&report);
        log << "Source preferences " << profile["settings"].toObject().size() << "\nNative entries "
            << data.size() << "\nMismatch count " << mismatch.size() << '\n';
        for (auto& name : mismatch)
            log << name.section('/', 0, 0) << '\n';
    }
    return mismatch.isEmpty() ? 0 : 6;
}
