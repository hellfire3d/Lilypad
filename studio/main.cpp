#include "studio.h"
#include "WhidbeyStyle.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QScreen>
#include <QSurfaceFormat>
#include <QTimer>
#include <QFileInfo>
#include <QDir>
#include <QSettings>

int main(int argc,char** argv) {
    QSurfaceFormat fmt;
    fmt.setVersion(2,1);
    fmt.setDepthBufferSize(24);
    fmt.setSwapInterval(0);
    QSurfaceFormat::setDefaultFormat(fmt);
    QApplication app(argc,argv);
    app.setOrganizationName("Lilypad");
    app.setApplicationName("Lilypad Studio");
    QApplication::setStyle(new WhidbeyStyle);
    QApplication::setPalette(WhidbeyStyle::systemPalette());
    QCommandLineParser args;
    args.addOption({"snapshot","Save an editor preview and exit.","png"});
    args.addOption({"play","Play the opened scene."});
    args.addOption({"demo","Run the opened scene's demo script."});
    args.addPositionalArgument("scene","Lilypad .ffs scene","[scene]");
    args.process(app);
    auto path=args.positionalArguments().value(0);
    if (path.isEmpty()) {
        auto last=QSettings().value("installedStartup").toString();
        if (QFileInfo(last).fileName()=="Lily Islands.ffs" && !QFileInfo::exists(last))
            last=QFileInfo(last).absoluteDir().filePath("maps/SUB1.ffs");
        if (QFileInfo::exists(last)) path=last;
    }
    Studio studio(path);
    bool capture=args.isSet("snapshot");
    if (capture) {
        studio.setAttribute(Qt::WA_DontShowOnScreen);
        studio.resize(1200,760);
        studio.show();
    } else studio.showMaximized();
    if (args.isSet("demo") || args.isSet("play")) studio.play(args.isSet("demo"));
    if (capture) QTimer::singleShot(950,&studio,[&] {
        auto image=studio.grab();
        bool saved=image.save(args.value("snapshot"));
        if (!studio.lastError.isEmpty()) qWarning("%s",qPrintable(studio.lastError));
        app.exit(saved && studio.lastError.isEmpty()?0:1);
    });
    return app.exec();
}
