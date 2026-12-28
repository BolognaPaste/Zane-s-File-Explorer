#pragma once
#include "files.h"
enum class Action { Copy, Move, Rename, Recycle, Erase, Restore };
struct Op {
    Action kind;
    QString from, to;
    QByteArray pidl;
    qint64 stamp = -1;
};
using Batch = QList<Op>;
struct Result {
    Batch inverse;
    QString error;
    int completed = 0;
    bool recycleUnavailable = false;
};
Result perform(Batch batch, Stop stop, WId owner = 0);
Batch recoveryMoves(Batch batch, QString root);
bool safeDestination(QString from, QString to);
void shellVerb(QWidget*, QString path, QString action);
void shellMenu(QWidget*, QString path, QPoint point);
bool shortcut(QString path, QString target);
void clipboardFiles(QStringList paths, bool cut);
QStringList localFiles(const QMimeData* m);
bool isCut(const QMimeData* m);
QString archive(QStringList paths, QString output, bool extract, bool rar, Stop stop);
