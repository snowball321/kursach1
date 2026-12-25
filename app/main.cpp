#include "application.hpp"

#include <QApplication>
#ifdef Q_OS_UNIX
#include <sys/stat.h>
#endif

int main(int argc, char* argv[]) {
#ifdef Q_OS_UNIX
    umask(0077);
#endif
#ifdef Q_OS_LINUX
    qputenv("QT_QPA_PLATFORMTHEME", "generic");
#endif
    QApplication app(argc, argv);
    return runApplication(app);
}
