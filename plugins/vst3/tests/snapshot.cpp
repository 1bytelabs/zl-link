// Salva as telas do plugin em PNG: zllink-snapshot <pasta>
#include "processor.h"
#include "public_network.h"
#include "update_check.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) return 1;
    const juce::File folder(juce::String::fromUTF8(argv[1]));
    zosma::runningOverride = "0.1.0";
    LinkProcessor processor;
    zosma::publicNetworkCheck = [] { return true; };
    zosma::publicHintDelayMs = 0;
    processor.audio.status = 1;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    auto save = [&](const juce::String& name) {
        const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        juce::FileOutputStream stream(folder.getChildFile(name));
        stream.setPosition(0);
        stream.truncate();
        juce::PNGImageFormat().writeImageToStream(image, stream);
    };
    save("principal.png");
    for (auto* child : editor->getChildren())
        if (auto* button = dynamic_cast<juce::TextButton*>(child); button != nullptr && button->getButtonText() == "Sobre") {
            button->onClick();
            break;
        }
    Sleep(8000);
    for (int i = 0; i < 2; ++i)
        for (auto* child : editor->getChildren())
            if (auto* button = dynamic_cast<juce::TextButton*>(child); button != nullptr
                && (button->getButtonText() == "Voltar" || button->getButtonText() == "Sobre"
                    || button->getButtonText() == juce::String::fromUTF8("Nova versão"))) {
                button->onClick();
                break;
            }
    save("sobre.png");
    return 0;
}
