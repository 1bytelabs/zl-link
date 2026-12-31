#pragma once
#include <functional>

class QDialog;
class QWidget;

// O que a janela de envio precisa do plugin, sem depender do libobs.
struct SendState {
    bool enabled = false, video = true;
    int channel = 1;
    double gainDb = 0.0;
};
struct WindowHost {
    std::function<SendState()> read;
    std::function<void(const SendState&)> write;
    // Devolve o estado do NDI (0 desligado, 1 aguardando, 2 conectado, 3 erro) e consome os picos.
    std::function<int(float& left, float& right)> meter;
};
QDialog* createZlWindow(QWidget* parent, WindowHost host);
