// Desenha a janela de envio em PNG, sem o OBS. Uso: zllink-obs-window <pasta>
#include "window.h"
#include "public_network.h"
#include "update_check.h"
#include "i18n.h"
#include <QApplication>
#include <QDialog>
#include <QPushButton>
#include <QTimer>
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    if (argc < 2) return 2;
    zosma::publicNetworkCheck = [] { return true; };
    zosma::publicHintDelayMs = 0;
    zosma::runningOverride = "0.1.0";
    if (argc > 2) zosma::language = QString(argv[2]).toInt();
    SendState saved { true, true, 1, 0.0 };
    auto* window = createZlWindow(nullptr, { [&] { return saved; }, [&](const SendState& s) { saved = s; },
        [](float& l, float& r) { l = 0.3f; r = 0.2f; return 1; } });
    window->show();
    const QString folder = QString::fromLocal8Bit(argv[1]);
    bool ok = false;
    QTimer::singleShot(8000, [&] {
        ok = window->grab().save(folder + "/obs-principal.png");
        for (auto* button : window->findChildren<QPushButton*>())
            if (button->text() == QString::fromUtf8(zosma::tr("Sobre", "About", "Acerca de")) || button->text() == QString::fromUtf8(zosma::tr("Nova versão", "New version", "Nueva versión"))) { button->click(); break; }
        QTimer::singleShot(400, [&] {
            ok = window->grab().save(folder + "/obs-sobre.png") && ok;
            app.quit();
        });
    });
    app.exec();
    delete window;
    return ok ? 0 : 1;
}
