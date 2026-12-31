#include "processor.h"

LinkProcessor::LinkProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {
    audio.enabled = true; // funciona assim que é adicionado; para parar, use o bypass do programa
}

void LinkProcessor::setReceive(bool receive) {
    if (audio.receiveMode.exchange(receive) != receive) ++audio.receiveEpoch;
}

void LinkProcessor::prepareToPlay(double sampleRate, int) {
    rate_ = juce::roundToInt(sampleRate);
    audio.prepare(rate_);
    primed_ = false;
    audio.start();
}

void LinkProcessor::releaseResources() {
    audio.processing = false;
    audio.stop();
}

bool LinkProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

// Thread de áudio: sem travas, alocação ou chamadas NDI.
void LinkProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    const int samples = buffer.getNumSamples();
    if (samples <= 0 || buffer.getNumChannels() < 2) return;
    audio.hostCallbacks.fetch_add(1, std::memory_order_relaxed);
    audio.hostSamples.fetch_add(static_cast<std::uint64_t>(samples), std::memory_order_relaxed);
    audio.hostBlock.store(samples, std::memory_order_relaxed);

    const bool live = !isNonRealtime(); // renderização offline não usa a rede
    audio.processing = live;
    const auto epoch = audio.receiveEpoch.load();

    if (audio.receiveMode.load(std::memory_order_relaxed)) {
        if (!live) return;
        audio.receiveBlock = juce::jmin(samples, rate_ / 2);
        const bool on = audio.enabled.load();
        if (epoch_ != epoch || !on) {
            audio.receiveQueue.discard();
            primed_ = false;
            epoch_ = epoch;
        }
        const auto target = zosma::receiveTarget(audio.receiveBlock.load(), rate_);
        if (audio.receiveQueue.available() > target + static_cast<std::size_t>(rate_ / 4)) {
            audio.receiveQueue.discard(); // acumulou atraso demais (programa parado): recomeça
            primed_ = false;
        }
        if (!primed_ && audio.receiveQueue.available() >= target)
            primed_ = true;
        const bool copied = on && primed_ && audio.receiveQueue.pop(
            buffer.getWritePointer(0), buffer.getWritePointer(1), static_cast<std::size_t>(samples), epoch);
        if (copied) {
            audio.receivePlayed.fetch_add(static_cast<std::uint64_t>(samples), std::memory_order_relaxed);
        } else {
            if (on && primed_) audio.underruns.fetch_add(1, std::memory_order_relaxed);
            primed_ = false;
            buffer.clear();
        }
        return;
    }

    // Enviar: o áudio local passa sem alteração; o ganho vale só para a rede.
    primed_ = false;
    audio.receiveQueue.discard();
    if (live && audio.enabled.load(std::memory_order_relaxed)
        && !audio.queue.push(buffer.getReadPointer(0), buffer.getReadPointer(1), static_cast<std::size_t>(samples)))
        audio.dropped.fetch_add(static_cast<std::uint64_t>(samples), std::memory_order_relaxed);
}

void LinkProcessor::processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) {
    audio.processing = false;
    primed_ = false;
    audio.receiveQueue.discard();
}

void LinkProcessor::getStateInformation(juce::MemoryBlock& data) {
    juce::XmlElement xml("ZLLink");
    xml.setAttribute("receive", audio.receiveMode.load());
    xml.setAttribute("channel", audio.slot.load());
    xml.setAttribute("gainDb", static_cast<double>(audio.sendDb.load()));
    xml.setAttribute("source", juce::String::fromUTF8(audio.selectedSource().c_str()));
    copyXmlToBinary(xml, data);
}

void LinkProcessor::setStateInformation(const void* data, int size) {
    const auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName("ZLLink")) return;
    audio.selectSource(xml->getStringAttribute("source").toStdString());
    audio.slot = juce::jlimit(1, 16, xml->getIntAttribute("channel", 1));
    audio.sendDb = static_cast<float>(juce::jlimit(-60.0, 6.0, xml->getDoubleAttribute("gainDb", 0.0)));
    setReceive(xml->getBoolAttribute("receive", false));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LinkProcessor(); }
