#include "MainWindow.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QTimer>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Lab4RasterAlgorithms"));
    QApplication::setOrganizationName(QStringLiteral("PKG"));
    QApplication::setApplicationVersion(QStringLiteral("1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Базовые растровые алгоритмы: пошаговый, ЦДА, Брезенхем, окружность, Ву, Кастл-Питвей"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption exportOption(
        QStringLiteral("export-demos"),
        QStringLiteral("Сохранить демонстрационные картинки и галереи алгоритмов в <каталог> и выйти."),
        QStringLiteral("directory"));
    QCommandLineOption smokeOption(
        QStringLiteral("smoke"),
        QStringLiteral("Подготовить состояние: scene=house;algo=wu;x0=...;file=shot.png."),
        QStringLiteral("spec"));
    QCommandLineOption windowShotOption(
        QStringLiteral("window-shot"),
        QStringLiteral("Сохранить снимок главного окна в <файл> и выйти."),
        QStringLiteral("file"));
    QCommandLineOption benchShotOption(
        QStringLiteral("bench-shot"),
        QStringLiteral("Выполнить построение графиков, сохранить снимок вкладки и выйти."),
        QStringLiteral("file"));
    QCommandLineOption infoShotOption(
        QStringLiteral("info-shot"),
        QStringLiteral("Открыть руководство, сохранить его снимок и выйти."),
        QStringLiteral("file"));
    QCommandLineOption exportTraceOption(
        QStringLiteral("export-trace"),
        QStringLiteral("Сохранить пошаговые расчёты всех алгоритмов в <файл> и выйти."),
        QStringLiteral("file"));

    parser.addOption(exportOption);
    parser.addOption(smokeOption);
    parser.addOption(windowShotOption);
    parser.addOption(benchShotOption);
    parser.addOption(infoShotOption);
    parser.addOption(exportTraceOption);
    parser.process(app);

    MainWindow window;
    window.show();

    if (parser.isSet(smokeOption)) {
        window.runSmoke(parser.value(smokeOption));
    }

    if (parser.isSet(exportOption)) {
        window.exportDemoImages(parser.value(exportOption));
        return 0;
    }

    if (parser.isSet(exportTraceOption)) {
        window.exportTrace(parser.value(exportTraceOption));
        return 0;
    }

    if (parser.isSet(benchShotOption)) {
        window.startBenchmarkForShot(parser.value(benchShotOption));
        return QApplication::exec();
    }

    if (parser.isSet(infoShotOption)) {
        window.showInfoForShot(parser.value(infoShotOption));
        return QApplication::exec();
    }

    if (parser.isSet(windowShotOption)) {
        const QString path = parser.value(windowShotOption);
        QTimer::singleShot(900, &window, [&window, path]() {
            window.grab().save(path);
            QApplication::quit();
        });
    }

    return QApplication::exec();
}
