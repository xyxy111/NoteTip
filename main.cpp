#include "MainWindow.h"
#include "BoardDocument.h"
#include "CanvasView.h"
#include "UiTheme.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QFontInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <QTimer>

int main(int argc, char *argv[])
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif
    QApplication application(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("MindCanvas"));
    QCoreApplication::setApplicationName(QStringLiteral("MindCanvas"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0.0"));
    UiTheme::apply(application);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("MindCanvas · 本地灵感白板"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("board"), QStringLiteral("要打开的 .mindcanvas 白板文件"));
    QCommandLineOption smokeOption(QStringLiteral("smoke-test"), QStringLiteral("在独立模式中生成启动截图和示例文件后退出"), QStringLiteral("directory"));
    QCommandLineOption noSessionOption(QStringLiteral("no-session"), QStringLiteral("不读取或写入个人设置和恢复副本"));
    QCommandLineOption themeOption(QStringLiteral("theme"), QStringLiteral("指定界面主题：midnight、daylight、forest 或 sunset"), QStringLiteral("id"));
    parser.addOption(smokeOption);
    parser.addOption(noSessionOption);
    parser.addOption(themeOption);
    parser.process(application);
    if (parser.isSet(themeOption)) UiTheme::apply(application, parser.value(themeOption));
    const bool smoke = parser.isSet(smokeOption);
    MainWindow window(nullptr, !smoke && !parser.isSet(noSessionOption));
    window.show();
    if (!parser.positionalArguments().isEmpty()) window.loadInitialFile(parser.positionalArguments().first());

    if (smoke) {
        const QString directory = parser.value(smokeOption);
        QTimer::singleShot(650, &window, [&application, &window, directory] {
            QJsonObject result;
            QString error;
            bool ok = QDir().mkpath(directory);
            window.canvas()->fitContent();
            QApplication::processEvents();
            const bool screenshot = window.grab().save(directory + QStringLiteral("/mindcanvas-window.png"));
            const QImage exportImage = window.canvas()->renderBoard(&error);
            const bool exported = !exportImage.isNull() && exportImage.save(directory + QStringLiteral("/mindcanvas-board.png"));
            const bool saved = window.document()->save(directory + QStringLiteral("/example.mindcanvas"), &error);
            BoardDocument roundtrip;
            const bool reopened = roundtrip.load(directory + QStringLiteral("/example.mindcanvas"), &error);
            const bool contentsMatch = reopened && roundtrip.state().nodes.size() == window.document()->state().nodes.size()
                    && roundtrip.state().connections.size() == window.document()->state().connections.size();
            result.insert(QStringLiteral("windowVisible"), window.isVisible());
            result.insert(QStringLiteral("fontFamily"), QFontInfo(application.font()).family());
            result.insert(QStringLiteral("fontCount"), QFontDatabase().families().size());
            result.insert(QStringLiteral("fontPixelSize"), QFontInfo(application.font()).pixelSize());
            result.insert(QStringLiteral("screenshot"), screenshot);
            result.insert(QStringLiteral("exportPng"), exported);
            result.insert(QStringLiteral("saveAndReopen"), saved && contentsMatch);
            result.insert(QStringLiteral("cards"), roundtrip.state().nodes.size());
            result.insert(QStringLiteral("connections"), roundtrip.state().connections.size());
            result.insert(QStringLiteral("error"), error);
            ok = ok && screenshot && exported && saved && contentsMatch;
            QFile report(directory + QStringLiteral("/smoke-result.json"));
            const QByteArray bytes = QJsonDocument(result).toJson(QJsonDocument::Indented);
            const bool written = report.open(QIODevice::WriteOnly) && report.write(bytes) == bytes.size();
            QTextStream(stdout) << bytes << '\n';
            application.exit(ok && written ? 0 : 1);
        });
    }
    return application.exec();
}
