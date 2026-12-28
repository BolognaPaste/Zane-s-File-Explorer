#pragma once
#include "operations.h"
extern const QStringList columnKeys;
QString formatKey(QString);
int importProfile(QString, bool);
int stressTest(int);
class Window;
class Pane;
class Preview;
class Model final : public QAbstractTableModel {
  public:
    Pane* pane;
    Listing dataSet;
    int columns = 1;
    QList<int> starts;
    explicit Model(Pane*);
    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant headerData(int, Qt::Orientation, int) const override;
    QVariant data(const QModelIndex&, int) const override;
    Qt::ItemFlags flags(const QModelIndex&) const override;
    bool setData(const QModelIndex&, const QVariant&, int) override;
    QMimeData* mimeData(const QModelIndexList&) const override;
    QStringList mimeTypes() const override { return {"text/uri-list"}; }
    Qt::DropActions supportedDragActions() const override { return Qt::CopyAction | Qt::MoveAction; }
    int pos(QModelIndex) const;
    QModelIndex at(int) const;
    const Item* item(QModelIndex index) const;
    void reset(Listing listing, int width, int tile);
};
struct Tab {
    Spec spec;
    QStringList back, forward;
    QString title, color;
    bool locked = false;
    int tile = 148;
    QVariantMap save() const;
    static Tab load(QVariantMap);
};
class Pane : public QWidget {
  public:
    Window* w;
    QString key;
    QTabBar* tabs;
    QList<Tab> states, closed;
    int current = -1;
    QFrame* nav;
    QLineEdit* address;
    QStackedWidget* pathBox;
    QWidget* crumbs;
    QTableView* table;
    QScrollArea* pc = nullptr;
    quint64 pcRevision = 0;
    bool isPC() { return current >= 0 && path() == "::pc"; }
    void focusList() {
        if (isPC())
            pc->setFocus();
        else
            table->setFocus();
    }
    void showPC();
    void up();
    void filterPC();
    QList<QPushButton*> cards;
    int pcColumns = 0;
    void arrangePC();
    Model* model;
    QLabel *status, *space;
    QLabel *folderCount, *fileCount;
    QToolButton *back, *forward;
    QFileSystemWatcher watch;
    QTimer refreshTimer, resizeTimer;
    Stop stop = token();
    QCache<QString, QPixmap> cache{32768};
    QSet<QString> pending;
    bool loading = false, changing = false, headerReady = false;
    bool clock24 = false;
    QByteArray savedHeader;
    Listing unfiltered;
    QString unfilteredPath;
    void filterNow(QString query);
    QStringList restoreSelection;
    QString hover;
    explicit Pane(Window*, QString);
    ~Pane() { *stop = true; }
    Tab& tab() { return states[current]; }
    QString path() { return tab().spec.path; }
    QStringList selected() const;
    void pick(QStringList paths);
    void add(Tab, bool activate = true);
    void closeTab(int);
    void switchTab(int);
    void tabMenu(QPoint);
    void save();
    void navigate(QString p, int history = 0, bool linked = false);
    void go(int delta);
    void loadFormat();
    void format(int view = -1, int tile = 0);
    void refresh(bool keep = true);
    void apply(Listing, QStringList, int scroll);
    void updateNav();
    void activate();
    void updateStatus();
    void toggle(Item i);
    void focusAddress();
    void open(QModelIndex, bool middle = false);
    bool eventFilter(QObject*, QEvent*) override;
    const QPixmap* imageFor(const Item&);
};
class Preview : public QWidget {
  public:
    QLabel *heading, *info, *image;
    QTextBrowser* text;
    QStackedWidget* content;
    class QMediaPlayer* player;
    class QVideoWidget* video;
    class QPdfDocument* pdf;
    class QPdfView* pdfView;
    QWidget* controls;
    QSlider* seek;
    Stop stop = token();
    explicit Preview(QWidget*);
    ~Preview() { *stop = true; }
    void showItem(Item item, bool details);
    void slideshow(Pane*);
};
class Window : public QMainWindow {
  public:
    QSettings prefs;
    Pane *left = nullptr, *right = nullptr, *active = nullptr;
    QSplitter *split = nullptr, *outer;
    QToolBar *top, *commands, *favorites;
    QLineEdit* search;
    QToolButton* archiveButton = nullptr;
    void resizeEvent(QResizeEvent*) override;
    QTimer filterTimer, previewTimer;
    QTreeView* tree;
    QFileSystemModel* fs;
    QWidget* side;
    QListWidget* places;
    Preview* preview;
    QHash<QString, QAction*> actions;
    QStringList pins, recent;
    QVariantMap collections, labels, queries, groups;
    QByteArray header;
    QString linkLeft, linkRight;
    QList<Batch> undo, redo;
    QQueue<Batch> queue;
    QList<Stop> running;
    QLabel* jobText;
    QToolButton* cancel;
    bool dual = true, details = false, hidden = false, extensions = true, checks = false, compact = true,
         restoring = true;
    bool winKeys = false, serial = true, remember = true, track = true;
    QString theme;
    explicit Window();
    Pane* other() { return active == left ? right : left; }
    void setupMenus();
    void setupSidebar();
    void rebuildLinks();
    void activate(Pane*);
    void follow(Pane*);
    void refresh();
    void updatePreview();
    void setTheme(QString);
    void setDual(bool);
    void showPath(QString);
    void open(QString);
    void transfer(QStringList, QString, bool);
    void submit(Batch, int history = 0);
    void undoJob(bool);
    void jobDone(Stop);
    void runTask(QString, std::function<QString(Stop)>, std::function<void(QString)> done = {});
    void fileMenu(QPoint);
    void removeItems(bool);
    void renameItems();
    void create(bool);
    void archiveItems(bool, bool);
    void analyze(bool);
    void calculateSizes();
    void compare();
    void graph();
    void saved();
    void customize();
    void preferences();
    void home();
    void updateActions();
    void pin(QStringList);
    void closeEvent(QCloseEvent*) override;
    bool eventFilter(QObject*, QEvent*) override;
};
bool night();
QColor muted();
QColor blueInk();
QIcon art(QString name, QColor ink = {});
QIcon itemArt(const Item&);
QIcon placeArt(int);
QIcon symbol(int code, QColor color = QColor("#2675b9"));
QToolButton* button(QWidget*, int, QString, std::function<void()>);
