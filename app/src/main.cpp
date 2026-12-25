#include "Document.h"
#include "Library.h"
#include "Sidecar.h"
#include "Thumbs.h"
#include "Viewport.h"
#include <QCommandLineParser>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
int main(int argc, char **argv) {
    QGuiApplication app(argc, argv); app.setApplicationName("Lico"); app.setOrganizationName("Lico"); app.setApplicationVersion(LICO_VERSION); app.setWindowIcon(QIcon(":/lico.png"));
    QCommandLineParser cl; cl.addHelpOption(); cl.addPositionalArgument("plik", "Zdjęcie RAW");
    QCommandLineOption ex("export", "Eksport bez okna", "plik"), sh("screenshot", "Zrzut okna i wyjście", "plik"), st("set", "Ustawienie, np. exposure=1", "nazwa=wartość"), tb("tab", "Karta na zrzucie: browse, develop, retouch, db, edit", "karta", "develop"); cl.addOptions({ex, sh, st, tb}); cl.process(app);
    const QString file = cl.positionalArguments().value(0);
    if (cl.isSet(ex)) {
        QString e; auto im = RawLoader::load(file, false, &e); if (!im) { qCritical("%s", qPrintable(e)); return 1; }
        Edit d = Sidecar::load(file).edit(file, Develop::defaults(im->color)); for (auto &s : cl.values(st)) if (auto *f = d.dev.field(s.section('=', 0, 0))) *f = s.section('=', 1).toDouble();
        e = Output::save(*im, d, {cl.value(ex)}); if (!e.isEmpty()) { qCritical("%s", qPrintable(e)); return 1; }
        qInfo("%s %dx%d %.0fK %.0f", qPrintable(im->camera), im->width, im->height, im->color.temp, im->color.tint); return 0;
    }
    for (auto *f : {"Regular", "Medium", "SemiBold"}) QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/Geist-%1.ttf").arg(QLatin1String(f)));
    QFont font("Geist"); font.setPixelSize(14); app.setFont(font); QQuickStyle::setStyle("Basic");
    QQmlApplicationEngine en; QObject::connect(&en, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    en.addImageProvider("thumb", new ThumbProvider);
    en.loadFromModule("Lico", "Main"); if (en.rootObjects().isEmpty()) return 1;
    auto *w = qobject_cast<QQuickWindow *>(en.rootObjects().first()); auto *doc = w->findChild<Document *>();
    auto *lib = w->findChild<PhotoModel *>(); if (file.isEmpty()) lib->restore(); else QMetaObject::invokeMethod(w, "openAny", Q_ARG(QVariant, QUrl::fromLocalFile(QFileInfo(file).absoluteFilePath())));
    const bool photo = QFileInfo(file).isFile();
    if (cl.isSet(sh)) { auto *t = new QTimer(&app); QObject::connect(t, &QTimer::timeout, &app, [&, t] { if (photo && (!doc->fullLoaded() || doc->busy())) return; t->stop(); if (photo) QMetaObject::invokeMethod(w, "go", Q_ARG(QVariant, cl.value(tb))); for (auto &s : cl.values(st)) doc->setParam(s.section('=', 0, 0), s.section('=', 1).toDouble()); QTimer::singleShot(photo ? 700 : 2500, &app, [&] { app.exit(w->grabWindow().save(cl.value(sh)) ? 0 : 1); }); }); t->start(100); }
    return app.exec();
}
