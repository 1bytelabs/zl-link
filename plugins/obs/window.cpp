// SPDX-License-Identifier: GPL-2.0-or-later
// Janela de Ferramentas > ZL Link, no mesmo desenho do plugin VST3.
#include "window.h"
#include "logos.h"
#include "public_network.h"
#include "update_check.h"
#include "i18n.h"
#include <QAbstractButton>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QListView>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QTimer>
#include <QUrl>
#include <algorithm>
#include <cmath>

namespace {
const QColor page(0x0c1520), card(0x131e2d), line(0x263449), ink(0xe8eef7), muted(0x9fb0c6),
    accent(0x38c3e0), deep(0x0e86a8), good(0x34d399), warn(0xfbbf24), bad(0xf87171);

QFont uiFont(int pixels, bool bold = false) {
    QFont f("Segoe UI");
    f.setPixelSize(pixels);
    f.setBold(bold);
    return f;
}
void panel(QPainter& g, const QRectF& area, const QColor& fill, const QColor& border, double radius = 10) {
    g.setPen(QPen(border, 1));
    g.setBrush(fill);
    g.drawRoundedRect(area.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
}
void label(QPainter& g, const QString& value, const QRectF& area, int size = 13, const QColor& colour = ink,
          int align = Qt::AlignLeft | Qt::AlignVCenter, bool bold = false) {
    g.setPen(colour);
    g.setFont(uiFont(size, bold));
    g.drawText(area, align, value);
}
QPixmap svg(const unsigned char* data, unsigned size) {
    QPixmap image;
    image.loadFromData(data, size, "SVG");
    return image;
}

// Chave de ligar e desligar.
class Toggle final : public QAbstractButton {
public:
    explicit Toggle(QWidget* parent) : QAbstractButton(parent) {
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        g.setPen(Qt::NoPen);
        g.setBrush(isChecked() ? deep : line);
        g.drawRoundedRect(QRectF(0, 0, 40, 22), 11, 11);
        g.setBrush(isEnabled() ? QColor(Qt::white) : muted);
        g.drawEllipse(QRectF(isChecked() ? 21 : 3, 3, 16, 16));
    }
};

// Volume da esquerda para a direita, com marca no 0 dB; duplo clique volta ao 0.
class Volume final : public QWidget {
public:
    using QWidget::QWidget;
    double value = 0.0;
    std::function<void(double)> changed;
    static constexpr double low = -60.0, high = 6.0;
    // Metade do trilho corresponde a -12 dB, como no plugin VST3.
    static double skew() { return std::log(0.5) / std::log((-12.0 - low) / (high - low)); }
    double position(double db) const { return 10 + (width() - 20) * std::pow((db - low) / (high - low), skew()); }
    void paintEvent(QPaintEvent*) override {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        const double middle = height() / 2.0, x = position(value);
        g.setPen(Qt::NoPen);
        g.setBrush(page);
        g.drawRoundedRect(QRectF(0, middle - 4, width(), 8), 4, 4);
        g.setBrush(deep);
        g.drawRoundedRect(QRectF(0, middle - 4, x, 8), 4, 4);
        g.fillRect(QRectF(position(0) - 1, middle - 13, 2, 26), muted);
        g.setBrush(Qt::white);
        g.setPen(QPen(accent, 3));
        g.drawEllipse(QPointF(x, middle), 8, 8);
    }
    void mousePressEvent(QMouseEvent* e) override { drag(e->position().x()); }
    void mouseMoveEvent(QMouseEvent* e) override { drag(e->position().x()); }
    void mouseDoubleClickEvent(QMouseEvent*) override { set(0.0); }
    void drag(double x) {
        const double p = std::clamp((x - 10) / (width() - 20), 0.0, 1.0);
        set(std::round((low + (high - low) * std::pow(p, 1.0 / skew())) * 10) / 10);
    }
    void set(double db) {
        value = db;
        update();
        if (changed) changed(db);
    }
};

// Os três cartões da aba Sobre.
class Tile final : public QAbstractButton {
public:
    Tile(QWidget* parent, const QString& title, const QString& subtitle, const QColor& border,
         const QPixmap& image, const QString& symbol)
        : QAbstractButton(parent), sub(subtitle), outline(border), icon(image), glyph(symbol) {
        setText(title);
        setCursor(Qt::PointingHandCursor);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter g(this);
        g.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        panel(g, rect(), underMouse() ? card.lighter(120) : card, outline);
        if (!icon.isNull()) g.drawPixmap(QRect((width() - 28) / 2, 10, 28, 28), icon);
        else label(g, glyph, QRectF(0, 10, width(), 28), 22, accent, Qt::AlignCenter);
        label(g, this->QAbstractButton::text(), QRectF(0, 46, width(), 18), 13, ink, Qt::AlignCenter, true);
        label(g, sub, QRectF(0, 64, width(), 16), 11, muted, Qt::AlignCenter);
    }
private:
    QString sub;
    QColor outline;
    QPixmap icon;
    QString glyph;
};

class Window final : public QDialog {
public:
    Window(QWidget* parent, WindowHost value) : QDialog(parent), host(std::move(value)),
        logo(svg(zlLogoSvg, sizeof(zlLogoSvg))), oneByte(svg(oneByteSvg, sizeof(oneByteSvg))) {
        setWindowTitle(zosma::tr("ZL Link - envio", "ZL Link - sending", "ZL Link - envío"));
        setWindowFlag(Qt::WindowContextHelpButtonHint, false);
        setFixedSize(520, 566);
        setStyleSheet(
            "QPushButton{background:#131e2d;color:#e8eef7;border:1px solid #263449;border-radius:8px;font:13px 'Segoe UI';padding:0;}"
            "QPushButton:hover{background:#1b2a3f;}"
            "QPushButton#support{border-color:#38c3e0;}"
            "QPushButton#hint{background:transparent;border:none;color:#fbbf24;font:12px 'Segoe UI';text-align:left;}"
            "QPushButton#hint:hover{background:transparent;text-decoration:underline;}"
            "QPushButton#close{background:#0e86a8;border:none;font-weight:bold;}"
            "QPushButton#close:hover{background:#1197bd;}"
            "QComboBox{background:#0c1520;color:#e8eef7;border:1px solid #263449;border-radius:8px;font:13px 'Segoe UI';padding-left:11px;}"
            "QComboBox QAbstractItemView{background:#131e2d;color:#e8eef7;border:1px solid #263449;selection-background-color:#0e86a8;}");

        support = new QPushButton(zosma::tr("♡ Apoiar o projeto", "♡ Support the project", "♡ Apoyar el proyecto"), this);
        support->setObjectName("support");
        support->setGeometry(254, 20, 146, 34);
        about = new QPushButton(zosma::tr("Sobre", "About", "Acerca de"), this);
        about->setGeometry(410, 20, 90, 34);
        hint = new QPushButton(zosma::tr("O outro computador não está recebendo o áudio ou a imagem? Ver como resolver", "Other computer not getting audio or video? See how to fix", "¿El otro equipo no recibe audio o imagen? Ver solución"), this);
        hint->setObjectName("hint");
        hint->setGeometry(56, 108, 440, 18);
        hint->hide();
        send = new Toggle(this);
        send->setGeometry(448, 134, 40, 22);
        video = new Toggle(this);
        video->setGeometry(448, 182, 40, 22);
        channel = new QComboBox(this);
        channel->setView(new QListView(channel));
        channel->setGeometry(32, 246, 456, 34);
        for (int i = 1; i <= 16; ++i) channel->addItem(QString("ZL Link %1").arg(i, 2, 10, QChar('0')), i);
        volume = new Volume(this);
        volume->setGeometry(32, 422, 356, 30);
        close = new QPushButton(zosma::tr("Fechar", "Close", "Cerrar"), this);
        close->setObjectName("close");
        close->setGeometry(32, 494, 456, 40);

        check = new QPushButton(zosma::tr("Procurar atualização", "Check for updates", "Buscar actualización"), this);
        check->setGeometry(320, 212, 148, 34);
        automatic = new Toggle(this);
        automatic->setGeometry(428, 288, 40, 22);
        automatic->setChecked(zosma::autoCheckEnabled());
        site = new Tile(this, zosma::tr("Site", "Website", "Sitio web"), "1bytelabs.com.br", line, oneByte, {});
        site->setGeometry(36, 344, 144, 92);
        donate = new Tile(this, zosma::tr("Apoiar o projeto", "Support", "Apoyar"), zosma::tr("Pelo LivePix", "Via LivePix", "Por LivePix"), accent, {}, "♡");
        donate->setGeometry(188, 344, 144, 92);
        licenses = new Tile(this, zosma::tr("Licenças", "Licenses", "Licencias"), zosma::tr("Componentes", "Components", "Componentes"), line, {}, "≡");
        licenses->setGeometry(340, 344, 144, 92);

        for (auto* button : findChildren<QPushButton*>()) {
            button->setAutoDefault(false);
            button->setCursor(Qt::PointingHandCursor);
        }

        const auto state = host.read();
        send->setChecked(state.enabled);
        video->setChecked(state.video);
        channel->setCurrentIndex(std::clamp(state.channel, 1, 16) - 1);
        volume->value = state.gainDb;

        auto save = [this] {
            host.write({ send->isChecked(), video->isChecked(), channel->currentData().toInt(), volume->value });
            update();
        };
        connect(send, &QAbstractButton::clicked, this, save);
        connect(video, &QAbstractButton::clicked, this, save);
        connect(channel, &QComboBox::activated, this, save);
        volume->changed = [save](double) { save(); };
        const auto donateLink = [] { QDesktopServices::openUrl(QUrl("https://livepix.gg/1bytelabs")); };
        connect(support, &QPushButton::clicked, this, donateLink);
        connect(donate, &QAbstractButton::clicked, this, donateLink);
        connect(site, &QAbstractButton::clicked, this, [] { QDesktopServices::openUrl(QUrl("https://1bytelabs.com.br")); });
        connect(licenses, &QAbstractButton::clicked, this, [this] {
            QMessageBox::information(this, zosma::tr("Licenças", "Licenses", "Licencias"),
                QString::fromUtf8(zosma::tr("OBS Studio / libobs (GPLv2 ou mais nova)", "OBS Studio / libobs (GPLv2 or later)", "OBS Studio / libobs (GPLv2 o posterior)")) + "\nQt (LGPLv3)\nNDI SDK: https://ndi.link/ndisdk_license\nhttps://ndi.video");
        });
        connect(check, &QPushButton::clicked, this, [this] {
            if (updates.state() == zosma::UpdateCheck::available) QDesktopServices::openUrl(QUrl(zosma::releasesPage));
            else updates.start(ZL_VERSION);
            update();
        });
        connect(automatic, &QAbstractButton::clicked, this, [this] { zosma::setAutoCheck(automatic->isChecked()); });
        if (automatic->isChecked()) updates.start(ZL_VERSION);
        connect(about, &QPushButton::clicked, this, [this] { showAbout(!showingAbout); });
        connect(close, &QPushButton::clicked, this, &QDialog::accept);
        connect(hint, &QPushButton::clicked, this, [this] {
            QMessageBox box(QMessageBox::Information, zosma::tr("Rede pública", "Public network", "Red pública"),
                            QString::fromUtf8(zosma::publicNetworkExplanation()), QMessageBox::NoButton, this);
            auto* open = box.addButton(zosma::tr("Abrir configurações de rede", "Open network settings", "Abrir configuración de red"), QMessageBox::AcceptRole);
            box.addButton(zosma::tr("Fechar", "Close", "Cerrar"), QMessageBox::RejectRole);
            box.exec();
            if (box.clickedButton() == open) QDesktopServices::openUrl(QUrl("ms-settings:network"));
        });

        showAbout(false);
        auto* timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, [this] { tick(); });
        timer->start(33);
    }

    void showAbout(bool value) {
        showingAbout = value;
        if (value) hint->hide();
        about->setText(value ? zosma::tr("Voltar", "Back", "Volver") : zosma::tr("Sobre", "About", "Acerca de"));
        shownUpdate = -1;
        for (QWidget* w : { static_cast<QWidget*>(support), static_cast<QWidget*>(send), static_cast<QWidget*>(video),
                            static_cast<QWidget*>(channel), static_cast<QWidget*>(volume), static_cast<QWidget*>(close) })
            w->setVisible(!value);
        for (QWidget* w : { static_cast<QWidget*>(check), static_cast<QWidget*>(automatic), static_cast<QWidget*>(site),
                            static_cast<QWidget*>(donate), static_cast<QWidget*>(licenses) })
            w->setVisible(value);
        update();
    }

private:
    void tick() {
        if (!isVisible()) return;
        float peaks[2] {};
        status = host.meter(peaks[0], peaks[1]);
        for (int ch = 0; ch < 2; ++ch) {
            level[ch] = std::max(peaks[ch], level[ch] * 0.85f);
            if (peaks[ch] >= held[ch]) { held[ch] = peaks[ch]; hold[ch] = 45; }
            else if (hold[ch] > 0) --hold[ch];
            else held[ch] *= 0.9f;
        }
        const bool blocked = publicHint.update(send->isChecked() && status == 1);
        hint->setVisible(blocked && !showingAbout);
        if (shownUpdate != updates.state()) {
            shownUpdate = updates.state();
            const bool newer = shownUpdate == zosma::UpdateCheck::available;
            about->setText(showingAbout ? zosma::tr("Voltar", "Back", "Volver") : newer ? zosma::tr("Nova versão", "New version", "Nueva versión") : zosma::tr("Sobre", "About", "Acerca de"));
            about->setStyleSheet(newer && !showingAbout ? "border-color:#38c3e0;" : "");
            check->setText(newer ? zosma::tr("Baixar", "Download", "Descargar") : zosma::tr("Procurar atualização", "Check for updates", "Buscar actualización"));
            check->setEnabled(shownUpdate != zosma::UpdateCheck::checking);
        }
        update();
    }
    void paintName(QPainter& g, int x, int y, int size) {
        g.setFont(uiFont(size, true));
        g.setPen(ink);
        g.drawText(QPoint(x, y), "ZL ");
        const int offset = g.fontMetrics().horizontalAdvance("ZL ");
        g.setPen(accent);
        g.drawText(QPoint(x + offset, y), "Link");
    }
    void paintEvent(QPaintEvent*) override {
        QPainter g(this);
        g.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        g.fillRect(rect(), page);
        g.drawPixmap(QRect(20, 18, 38, 38), logo);
        paintName(g, 70, 46, 23);
        if (showingAbout) paintAbout(g);
        else paintMain(g);
    }
    void paintMain(QPainter& g) {
        panel(g, QRectF(16, 72, 488, 478), card, card);
        g.setPen(Qt::NoPen);
        g.setBrush(!send->isChecked() ? muted : status == 3 ? bad : status == 2 ? good : warn);
        g.drawEllipse(QRectF(36, 92, 12, 12));
        label(g, !send->isChecked() ? zosma::tr("Envio desligado", "Sending is off", "Envío desactivado") : status == 3 ? zosma::tr("Erro: este canal já pode estar em uso. Escolha outro.", "Error: channel may be in use. Pick another.", "Error: el canal puede estar en uso. Elija otro.")
                : status == 2 ? zosma::tr("Enviando · conectado", "Sending · connected", "Enviando · conectado") : zosma::tr("Aguardando quem receba", "Waiting for a receiver", "Esperando un receptor"), QRectF(56, 88, 440, 20));
        label(g, zosma::tr("Enviar a saída principal", "Send the program output", "Enviar la salida principal"), QRectF(32, 128, 380, 18), 13, ink, Qt::AlignLeft | Qt::AlignVCenter, true);
        label(g, zosma::tr("A tela ao vivo e o áudio mixado", "The live screen and the mixed audio", "La pantalla en vivo y el audio mezclado"), QRectF(32, 147, 380, 16), 11, muted);
        label(g, zosma::tr("Enviar também a imagem", "Send video too", "Enviar también la imagen"), QRectF(32, 176, 380, 18), 13, ink, Qt::AlignLeft | Qt::AlignVCenter, true);
        label(g, zosma::tr("Desligado, envia só o áudio", "When off, sends audio only", "Desactivado, envía solo el audio"), QRectF(32, 195, 380, 16), 11, muted);
        label(g, zosma::tr("Enviar como", "Send as", "Enviar como"), QRectF(32, 224, 300, 18));
        label(g, zosma::tr("Sinal de saída", "Output signal", "Señal de salida"), QRectF(32, 300, 300, 18));
        for (int ch = 0; ch < 2; ++ch) paintMeter(g, ch, 326 + ch * 18);
        for (int db : { -48, -36, -24, -12, -6, 0 }) {
            const double x = 52 + 436.0 * (db + 60) / 60.0;
            label(g, QString::number(db), QRectF(db == 0 ? x - 30 : x - 20, 362, db == 0 ? 30 : 40, 14), 10, muted,
                 db == 0 ? Qt::AlignRight : Qt::AlignHCenter);
        }
        label(g, zosma::tr("Volume enviado", "Send volume", "Volumen enviado"), QRectF(32, 400, 300, 18));
        panel(g, QRectF(408, 423, 80, 28), page, line, 5);
        label(g, QString::number(volume->value, 'f', 1) + " dB", QRectF(408, 423, 80, 28), 13, ink, Qt::AlignCenter);
        label(g, "0 dB", QRectF(32 + volume->position(0) - 20, 454, 40, 14), 10, muted, Qt::AlignHCenter);
    }
    static double meterPosition(float amplitude) {
        const double db = amplitude > 0 ? 20 * std::log10(amplitude) : -60;
        return std::clamp((db + 60) / 60, 0.0, 1.0);
    }
    // Verde até -18 dB, amarelo até -3 dB, vermelho acima; o traço é o pico recente.
    void paintMeter(QPainter& g, int ch, int y) {
        label(g, ch == 0 ? zosma::tr("E", "L", "I") : zosma::tr("D", "R", "D"), QRectF(32, y - 3, 16, 17), 11, muted);
        const QRectF bar(52, y, 436, 11);
        g.setPen(Qt::NoPen);
        g.setBrush(page);
        g.drawRoundedRect(bar, 3, 3);
        const double fill = meterPosition(level[ch]);
        const double stops[] { 0.0, 0.70, 0.95, 1.0 };
        const QColor colours[] { good, warn, bad };
        for (int i = 0; i < 3; ++i) {
            const double to = std::min(fill, stops[i + 1]);
            if (to <= stops[i]) break;
            g.fillRect(QRectF(bar.x() + bar.width() * stops[i], y, bar.width() * (to - stops[i]), 11), colours[i]);
        }
        const double peak = meterPosition(held[ch]);
        if (peak > 0) g.fillRect(QRectF(bar.x() + bar.width() * peak - 3, y, 3, 11), peak > 0.95 ? bad : peak > 0.70 ? warn : good);
    }
    void paintAbout(QPainter& g) {
        panel(g, QRectF(16, 78, 488, 104), card, line, 12);
        g.drawPixmap(QRect(36, 94, 72, 72), logo);
        paintName(g, 124, 119, 22);
        panel(g, QRectF(232, 102, 88, 21), page, line);
        label(g, zosma::tr("Versão " ZL_VERSION, "Version " ZL_VERSION, "Versión " ZL_VERSION), QRectF(232, 102, 88, 21), 10, muted, Qt::AlignCenter);
        label(g, zosma::tr("Imagem e áudio pela sua rede local.", "Video and audio over your local network.", "Imagen y audio por su red local."), QRectF(124, 136, 370, 18), 13, muted);

        panel(g, QRectF(16, 194, 488, 138), card, line, 12);
        const auto state = updates.state();
        const bool newer = state == zosma::UpdateCheck::available, broken = state == zosma::UpdateCheck::failed;
        label(g, newer ? QString::fromUtf8(zosma::tr("Versão nova disponível: ", "New version available: ", "Nueva versión disponible: ")) + QString::fromStdString(updates.version())
                  : state == zosma::UpdateCheck::checking ? QString(zosma::tr("Procurando…", "Checking…", "Buscando…"))
                  : state == zosma::UpdateCheck::current ? QString(zosma::tr("Você está na versão mais recente", "You are on the latest version", "Tiene la versión más reciente"))
                  : broken ? QString(zosma::tr("Não foi possível procurar agora", "Could not check right now", "No se pudo buscar ahora")) : QString(zosma::tr("Atualizações", "Updates", "Actualizaciones")),
              QRectF(36, 211, 280, 18), 13, newer ? accent : broken ? warn : ink, Qt::AlignLeft | Qt::AlignVCenter, true);
        label(g, broken ? zosma::tr("Verifique a internet e tente de novo.", "Check your internet and try again.", "Revise internet e inténtelo de nuevo.") : zosma::tr("Você está usando a versão " ZL_VERSION ".", "You are using version " ZL_VERSION ".", "Está usando la versión " ZL_VERSION "."),
              QRectF(36, 230, 280, 18), 12, muted);
        g.fillRect(QRectF(34, 264, 452, 1), line);
        label(g, zosma::tr("Procurar ao abrir o OBS", "Check when OBS opens", "Buscar al abrir OBS"), QRectF(36, 280, 300, 18), 13, muted);
        label(g, zosma::tr("Só avisa; nada é instalado sem você mandar.", "Only notifies; nothing installs by itself.", "Solo avisa; no se instala nada sin permiso."), QRectF(36, 299, 340, 18), 12, muted);
        g.drawPixmap(QRect(188, 454, 16, 16), oneByte);
        label(g, zosma::tr("Um produto 1Byte Labs", "A 1Byte Labs product", "Un producto de 1Byte Labs"), QRectF(210, 453, 200, 18), 12, muted);
        label(g, zosma::tr("NDI® é marca da Vizrt NDI AB, sem afiliação com este programa.", "NDI® is a trademark of Vizrt NDI AB, not affiliated with this program.", "NDI® es marca de Vizrt NDI AB, sin afiliación con este programa."), QRectF(16, 478, 488, 16), 10, muted, Qt::AlignCenter);
    }

    WindowHost host;
    QPixmap logo, oneByte;
    QPushButton *support, *about, *close, *check, *hint;
    zosma::PublicNetworkHint publicHint;
    zosma::UpdateCheck updates;
    int shownUpdate = -1;
    Toggle *send, *video, *automatic;
    QComboBox* channel;
    Volume* volume;
    Tile *site, *donate, *licenses;
    bool showingAbout = false;
    int status = 0, hold[2] {};
    float level[2] {}, held[2] {};
};
}

QDialog* createZlWindow(QWidget* parent, WindowHost host) { return new Window(parent, std::move(host)); }
