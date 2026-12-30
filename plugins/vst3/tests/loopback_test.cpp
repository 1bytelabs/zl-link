// Uma instância envia um tom e outra recebe, usando o runtime NDI real.
#include "processor.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <thread>

int main() {
    juce::ScopedJuceInitialiser_GUI gui;
    constexpr int rate = 48000, block = 480;
    auto sender = std::make_unique<LinkProcessor>();
    auto receiver = std::make_unique<LinkProcessor>();
    sender->audio.slot = 16;
    receiver->setReceive(true);
    sender->prepareToPlay(rate, block);
    receiver->prepareToPlay(rate, block);

    juce::AudioBuffer<float> out(2, block), in(2, block);
    juce::MidiBuffer midi;
    double phase = 0.0;
    float peak = 0.0f;
    auto next = std::chrono::steady_clock::now();
    bool selected = false;
    for (int i = 0; i < 2000 && peak < 0.3f; ++i) { // até 20 s
        for (int s = 0; s < block; ++s, phase += 6.283185307 * 440.0 / rate) {
            const auto value = 0.5f * static_cast<float>(std::sin(phase));
            out.setSample(0, s, value);
            out.setSample(1, s, value);
        }
        sender->processBlock(out, midi);
        in.clear();
        receiver->processBlock(in, midi);
        if (selected) peak = std::max(peak, in.getMagnitude(0, block));
        if (!selected)
            for (const auto& name : receiver->audio.sources())
                if (name.find("ZL Link 16") != std::string::npos) {
                    receiver->audio.selectSource(name);
                    selected = true;
                    break;
                }
        next += std::chrono::milliseconds(10);
        std::this_thread::sleep_until(next);
    }

    // O envio para e volta (dispositivo fechado, projeto reaberto): o receptor tem de voltar sozinho.
    sender->releaseResources();
    std::this_thread::sleep_for(std::chrono::seconds(3));
    sender->prepareToPlay(rate, block);
    float after = 0.0f;
    next = std::chrono::steady_clock::now();
    for (int i = 0; i < 1500; ++i) { // até 15 s; o primeiro segundo descarta o que sobrou na fila
        for (int s = 0; s < block; ++s, phase += 6.283185307 * 440.0 / rate) {
            const auto value = 0.5f * static_cast<float>(std::sin(phase));
            out.setSample(0, s, value);
            out.setSample(1, s, value);
        }
        sender->processBlock(out, midi);
        in.clear();
        receiver->processBlock(in, midi);
        if (i > 100) after = std::max(after, in.getMagnitude(0, block));
        if (after >= 0.3f) break;
        next += std::chrono::milliseconds(10);
        std::this_thread::sleep_until(next);
    }
    std::printf("pico depois de reiniciar o envio: %.3f\n", after);

    juce::MemoryBlock state;
    receiver->getStateInformation(state);
    LinkProcessor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    const bool saved = restored.audio.receiveMode && restored.audio.enabled
        && restored.audio.selectedSource() == receiver->audio.selectedSource();

    std::printf("fonte encontrada: %d, pico recebido: %.3f, estado restaurado: %d\n", selected, peak, saved);
    receiver->releaseResources();
    sender->releaseResources();
    return selected && peak >= 0.3f && after >= 0.3f && saved ? 0 : 1;
}
