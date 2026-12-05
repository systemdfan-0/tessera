#include "updates.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QTimer>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    // pacman / checkupdates
    CHECK(Updates::parsePacman(QString()).isEmpty());
    CHECK(Updates::parsePacman("\n").isEmpty());
    const auto pac = Updates::parsePacman(
        "linux-cachyos 6.18.65-1 -> 6.18.66-1\n"
        "qt6-base 6.12.0-1 -> 6.12.1-1\n"
        "\n");
    CHECK((pac == QStringList{ "linux-cachyos", "qt6-base" }));

    // dnf check-update -q
    CHECK(Updates::parseDnf(QString()).isEmpty());
    const auto dnf = Updates::parseDnf(
        "\n"
        "kernel.x86_64                    6.8.9-300.fc40            updates\n"
        "NetworkManager-libnm.x86_64      1:1.46.0-2.fc40           updates\n"
        "python3-libs.i686                3.12.3-2.fc40             updates\n"
        "\n"
        "Obsoleting Packages\n"
        "foo.x86_64                       2.0-1.fc40                updates\n"
        "    bar.x86_64                   1.0-1.fc40                @fedora\n");
    CHECK((dnf == QStringList{ "kernel", "NetworkManager-libnm", "python3-libs" }));
    CHECK(Updates::parseDnf("Obsoleting Packages\nfoo.x86_64 1 updates\n").isEmpty());

    // apt list --upgradable
    CHECK(Updates::parseApt(QString()).isEmpty());
    CHECK(Updates::parseApt("Listing... Done\n").isEmpty());
    const auto apt = Updates::parseApt(
        "\n"
        "WARNING: apt does not have a stable CLI interface. Use with caution in scripts.\n"
        "\n"
        "Listing... Done\n"
        "libc6/jammy-updates,jammy-security 2.35-0ubuntu3.8 amd64 [upgradable from: 2.35-0ubuntu3.7]\n"
        "openssl/jammy-updates 3.0.2-0ubuntu1.17 amd64 [upgradable from: 3.0.2-0ubuntu1.15]\n"
        "N: There is 1 additional version. Please use the '-a' switch to see it\n");
    CHECK((apt == QStringList{ "libc6", "openssl" }));

    // Дымовой прогон на живой системе: UPDATES_SMOKE=1
    if (qEnvironmentVariableIsSet("UPDATES_SMOKE")) {
        Updates *u = Updates::instance();
        QEventLoop loop;
        QObject::connect(u, &Updates::changed, &loop, [&] { if (!u->checking()) loop.quit(); });
        QTimer::singleShot(130000, &loop, &QEventLoop::quit);
        u->refresh();
        if (u->checking()) loop.exec();
        std::printf("backend=%s available=%d count=%d error=%s packages=%s\n",
                    qPrintable(u->backend()), u->available(), u->count(), qPrintable(u->error()),
                    qPrintable(u->packages().join(", ")));
    }
    return 0;
}
