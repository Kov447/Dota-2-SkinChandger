#include <QCoreApplication>
#include <QtTest>

#include "core/AppPaths.h"

// Each test object is declared in its own translation unit.
QObject* makeCoreTests();
QObject* makeVpkTests();
QObject* makeLibraryTests();
QObject* makeCompatTests();
QObject* makeProfileBackupTests();
QObject* makePerfTests();
QObject* makeUpdateTests();

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir data;
    d2cm::AppPaths::setRootOverride(data.path());
    d2cm::AppPaths::ensureAll();
    int failed = 0;
    for (QObject* t : {makeCoreTests(), makeVpkTests(), makeLibraryTests(), makeCompatTests(), makeProfileBackupTests(),
                       makePerfTests(), makeUpdateTests()}) {
        failed += QTest::qExec(t, argc, argv);
        delete t;
    }
    if (failed) qWarning("%d test function(s) failed", failed);
    return failed == 0 ? 0 : 1;
}
