// Envia um tom contínuo por N segundos e conta as falhas no lado que recebe.
// Uso: zllink-stability [segundos] [bloco que envia] [bloco que recebe] [desvio de relógio em ppm]
#include "processor.h"
#include <windows.h>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <thread>

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    timeBeginPeriod(1); // como um programa de áudio faz
    constexpr int rate = 48000;
    const int seconds = argc > 1 ? std::atoi(argv[1]) : 30;
    const int sendBlock = argc > 2 ? std::atoi(argv[2]) : 512;
    const int receiveBlock = argc > 3 ? std::atoi(argv[3]) : 512;

    const double drift = argc > 4 ? std::atof(argv[4]) * 1.0e-6 : 0.0;
    auto sender = std::make_unique<LinkProcessor>();
    auto receiver = std::make_unique<LinkProcessor>();
    sender->audio.slot = 16;
    receiver->setReceive(true);
    sender->prepareToPlay(rate, sendBlock);
    receiver->prepareToPlay(rate, receiveBlock);

    using clock = std::chrono::steady_clock;
    std::atomic_bool stop { false };
    std::thread send([&] {
        juce::AudioBuffer<float> out(2, sendBlock);
        juce::MidiBuffer midi;
        double phase = 0.0;
        const auto start = clock::now();
        for (long long i = 1; !stop; ++i) {
            for (int s = 0; s < sendBlock; ++s, phase += 6.283185307 * 440.0 / rate) {
                const auto v = 0.5f * static_cast<float>(std::sin(phase));
                out.setSample(0, s, v);
                out.setSample(1, s, v);
            }
            sender->processBlock(out, midi);
            std::this_thread::sleep_until(start + std::chrono::microseconds(static_cast<long long>(i * sendBlock * 1000000.0 / rate / (1.0 + drift))));
        }
    });

    bool selected = false;
    for (int i = 0; i < 1000 && !selected; ++i) {
        juce::AudioBuffer<float> probe(2, receiveBlock);
        juce::MidiBuffer midi;
        receiver->processBlock(probe, midi);
        for (const auto& name : receiver->audio.sources())
            if (name.find("ZL Link 16") != std::string::npos) {
                receiver->audio.selectSource(name);
                selected = true;
            }
        juce::Thread::sleep(10);
    }

    juce::AudioBuffer<float> in(2, receiveBlock);
    juce::MidiBuffer midi;
    float previous = 0.0f;
    int quiet = 0, silences = 0, jumps = 0;
    std::uint64_t underrunsBefore = 0;
    const auto start = clock::now();
    const long long warmup = 8LL * rate / receiveBlock; // ignora a conexão
    const long long blocks = warmup + static_cast<long long>(seconds) * rate / receiveBlock;
    for (long long i = 1; selected && i <= blocks; ++i) {
        in.clear();
        receiver->processBlock(in, midi);
        if (i == warmup) underrunsBefore = receiver->audio.underruns.load();
        for (int s = 0; s < receiveBlock; ++s) {
            const float v = in.getSample(0, s);
            if (i > warmup) {
                if (std::abs(v) < 1.0e-6f) { if (++quiet == 64) { ++silences; std::printf("silencio em %.2fs\n", (i - warmup) * receiveBlock / double(rate)); } }
                else {
                    if (quiet < 64 && std::abs(v - previous) > 0.08f) ++jumps;
                    quiet = 0;
                }
            }
            previous = v;
        }
        std::this_thread::sleep_until(start + std::chrono::microseconds(i * receiveBlock * 1000000LL / rate));
    }
    stop = true;
    send.join();

    const auto underruns = receiver->audio.underruns.load() - underrunsBefore;
    std::printf("%ds envia=%d recebe=%d fonte=%d silencios=%d saltos=%d faltas=%llu perdidos=%llu\n",
        seconds, sendBlock, receiveBlock, selected, silences, jumps,
        static_cast<unsigned long long>(underruns), static_cast<unsigned long long>(sender->audio.dropped.load()));
    receiver->releaseResources();
    sender->releaseResources();
    timeEndPeriod(1);
    return selected && silences == 0 && jumps == 0 ? 0 : 1;
}
