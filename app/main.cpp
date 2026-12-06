#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QFont>
#include <QGuiApplication>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <iostream>

#include "bridge/app_controller.hpp"
#include "bridge/cover_image_provider.hpp"

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("Amakurai"));
    app.setApplicationName(QStringLiteral("Format2Others"));
    app.setApplicationVersion(QStringLiteral("1.0.0"));

    // Use Basic style so custom QML dark/light studio tokens render consistently across platforms
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QFont defaultFont = app.font();
    defaultFont.setFamily(QStringLiteral("WenQuanYi Zen Hei"));
    defaultFont.setPointSize(10);
    app.setFont(defaultFont);

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Format2Others — C++20 FFmpeg C API + Qt 6 (QML) Media Converter"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption smokeOpt(QStringLiteral("smoke-test"),
                                QStringLiteral("Load QML UI, optionally capture screenshot, and exit"));
    QCommandLineOption shotOpt(QStringLiteral("screenshot"),
                               QStringLiteral("Save rendered window PNG to path"), QStringLiteral("path"));
    QCommandLineOption widthOpt(QStringLiteral("width"), QStringLiteral("Initial window width"),
                                QStringLiteral("px"), QStringLiteral("1280"));
    QCommandLineOption heightOpt(QStringLiteral("height"), QStringLiteral("Initial window height"),
                                 QStringLiteral("px"), QStringLiteral("800"));
    QCommandLineOption loadOpt(QStringLiteral("load"),
                               QStringLiteral("Preload media file path (repeatable)"),
                               QStringLiteral("file"));
    QCommandLineOption tabOpt(QStringLiteral("mobile-tab"),
                              QStringLiteral("Initial mobile navigation tab (0/1/2)"),
                              QStringLiteral("idx"), QStringLiteral("0"));
    parser.addOptions({smokeOpt, shotOpt, widthOpt, heightOpt, loadOpt, tabOpt});
    parser.process(app);

    f2o::ui::AppController controller;

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("cover"), new f2o::ui::CoverImageProvider());
    engine.rootContext()->setContextProperty(QStringLiteral("f2oApp"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("initialWidth"),
                                             parser.value(widthOpt).toInt());
    engine.rootContext()->setContextProperty(QStringLiteral("initialHeight"),
                                             parser.value(heightOpt).toInt());
    engine.rootContext()->setContextProperty(QStringLiteral("initialMobileTab"),
                                             parser.value(tabOpt).toInt());

    bool qmlFailed = false;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [&]() {
            qmlFailed = true;
            std::cerr << "Fatal: QML root object creation failed.\n";
            QCoreApplication::exit(1);
        },
        Qt::QueuedConnection);

    engine.load(QUrl(QStringLiteral("qrc:/Format2OthersUI/qml/Main.qml")));
    if (engine.rootObjects().isEmpty() || qmlFailed) {
        std::cerr << "Fatal: Failed to load Main.qml\n";
        return 1;
    }

    const QStringList preloadFiles = parser.values(loadOpt);
    if (!preloadFiles.isEmpty()) {
        controller.addLocalPaths(preloadFiles);
    }

    if (parser.isSet(smokeOpt)) {
        auto* win = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
        const QString shotPath = parser.value(shotOpt);
        QTimer::singleShot(900, &app, [win, shotPath]() {
            if (win != nullptr && !shotPath.isEmpty()) {
                QImage img = win->grabWindow();
                if (!img.isNull()) {
                    img.save(shotPath);
                    std::cout << "Saved screenshot: " << shotPath.toStdString() << " ("
                              << img.width() << "x" << img.height() << ")\n";
                }
            }
            std::cout << "Format2Others Qt 6 QML smoke test PASSED.\n";
            QCoreApplication::exit(0);
        });
    }

    return app.exec();
}
