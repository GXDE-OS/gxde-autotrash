// SPDX-FileCopyrightText: 2026 shenmo <shenmo@spark-app.store>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "autotrashcore.h"
#include "autotrashwindow.h"

#include <DApplication>
#include <DWidgetUtil>

#include <QCoreApplication>
#include <QIcon>
#include <QLocale>
#include <QStandardPaths>
#include <QTextStream>
#include <QTranslator>

DWIDGET_USE_NAMESPACE

namespace {

bool hasOption(int argc, char *argv[], const char *option)
{
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], option) == 0)
            return true;
    }
    return false;
}

void printUsage()
{
    QTextStream out(stdout);
    out << "Usage: gxde-autotrash [OPTION]\n"
           "\n"
           "Graphical tool to configure automatic cleanup of the trash.\n"
           "\n"
           "Options:\n"
           "  --cleanup      Clean the trash using the configured retention period\n"
           "  -h, --help     Show this help message\n"
           "  -v, --version  Show the version\n";
}

// Load the translation catalog for the current locale. The catalog is installed
// below /usr/share/gxde-autotrash/translations; the other locations make
// uninstalled builds work as well.
void installTranslations(QApplication &app)
{
    const QLocale systemLocale = QLocale::system();

    QStringList languages;
    languages << systemLocale.name();
    for (const QString &language : systemLocale.uiLanguages()) {
        if (!languages.contains(language))
            languages << language;
    }
    if (systemLocale.language() == QLocale::Chinese
        && !languages.contains(QStringLiteral("zh_CN"))) {
        languages << QStringLiteral("zh_CN");
    }

    QStringList searchDirectories = {
        QStringLiteral(":/translations"),
        QCoreApplication::applicationDirPath(),
        QCoreApplication::applicationDirPath() + QStringLiteral("/translations"),
        QCoreApplication::applicationDirPath()
            + QStringLiteral("/../share/gxde-autotrash/translations"),
    };
    for (const QString &dataDirectory :
         QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation)) {
        searchDirectories << dataDirectory
                                 + QStringLiteral("/gxde-autotrash/translations");
    }

    for (const QString &language : languages) {
        const QLocale locale(language);
        if (locale.language() == QLocale::C)
            continue;

        auto *translator = new QTranslator(&app);
        bool loaded = false;
        for (const QString &directory : searchDirectories) {
            if (translator->load(locale, QStringLiteral("gxde-autotrash"),
                                 QStringLiteral("_"), directory)) {
                loaded = true;
                break;
            }
        }

        if (loaded) {
            app.installTranslator(translator);
            break;
        }
        delete translator;
    }
}

} // namespace

int main(int argc, char *argv[])
{
    if (hasOption(argc, argv, "-h") || hasOption(argc, argv, "--help")) {
        printUsage();
        return 0;
    }

    if (hasOption(argc, argv, "-v") || hasOption(argc, argv, "--version")) {
        QTextStream out(stdout);
        out << "gxde-autotrash " << GXDE_AUTOTRASH_VERSION << '\n';
        return 0;
    }

    // The k9 timer and the login autostart entry run the cleanup without a UI.
    if (hasOption(argc, argv, "--cleanup")) {
        QCoreApplication app(argc, argv);
        app.setOrganizationName(QStringLiteral("GXDE"));
        app.setApplicationName(QStringLiteral("gxde-autotrash"));

        AutoTrashCore core;
        core.refreshServiceFiles();

        QString output;
        const int exitCode = AutoTrashCore::runCleanup(core.cleanupDays(), &output);

        QTextStream stream(exitCode == 0 ? stdout : stderr);
        if (!output.isEmpty()) {
            stream << output << '\n';
        } else if (exitCode != 0) {
            stream << "autotrash exited with code " << exitCode << '\n';
        }
        return exitCode;
    }

    DApplication::loadDXcbPlugin();
    DApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("GXDE"));
    app.setApplicationName(QStringLiteral("gxde-autotrash"));
    app.setApplicationDisplayName(QStringLiteral("Autotrash"));
    app.setApplicationVersion(QStringLiteral(GXDE_AUTOTRASH_VERSION));
    app.setDesktopFileName(QStringLiteral("gxde-autotrash"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("gxde-autotrash"),
                                      QIcon(QStringLiteral(":/icons/gxde-autotrash.png"))));

    installTranslations(app);

    AutoTrashWindow window;
    window.show();
    Dtk::Widget::moveToCenter(&window);

    return app.exec();
}
