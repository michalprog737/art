#include "Files.h"
#include <QFile>
#include <QReadWriteLock>
#include <QSaveFile>
#include <QThread>
static QReadWriteLock g_files;
template<class F> static bool tries(F f) { for (int i = 0; i < 6; i++) { if (i) QThread::msleep(20 * i); if (f()) return true; } return false; }
QByteArray Files::get(const QString &p, qint64 max) { QReadLocker l(&g_files); QFile f(p); return f.open(QIODevice::ReadOnly) ? max < 0 ? f.readAll() : f.read(max) : QByteArray(); }
bool Files::put(const QString &p, const QByteArray &b) { return tries([&] { QSaveFile f(p); if (!f.open(QIODevice::WriteOnly) || f.write(b) != b.size()) return false; QWriteLocker l(&g_files); return f.commit(); }); }
bool Files::drop(const QString &p) { return tries([&] { QWriteLocker l(&g_files); return !QFile::exists(p) || QFile::remove(p); }); }
