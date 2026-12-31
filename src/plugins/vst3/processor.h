#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "ndi_audio.h"

class LinkProcessor final : public juce::AudioProcessor {
public:
    LinkProcessor();
    ~LinkProcessor() override { audio.processing = false; audio.stop(); }

    zosma::NdiAudio audio;
    void setReceive(bool receive);

    void prepareToPlay(double sampleRate, int blockSize) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "ZL Link"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

private:
    int rate_ { 48000 };
    bool primed_ { false };
    std::uint64_t epoch_ { 0 };
};
