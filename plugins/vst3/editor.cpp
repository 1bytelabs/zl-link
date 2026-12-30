#include "processor.h"
#include "public_network.h"
#include "update_check.h"
#include <BinaryData.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace {
const juce::Colour page { 0xff0c1520 }, card { 0xff131e2d }, line { 0xff263449 }, ink { 0xffe8eef7 },
    muted { 0xff9fb0c6 }, accent { 0xff38c3e0 }, deep { 0xff0e86a8 },
    good { 0xff34d399 }, warn { 0xfffbbf24 }, bad { 0xfff87171 };
juce::String tx(const char* value) { return juce::String::fromUTF8(value); }
juce::Font font(float size, bool bold = false) { return juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain); }

std::unique_ptr<juce::Drawable> svg(const char* data, int size) {
    return juce::Drawable::createFromImageData(data, static_cast<size_t>(size));
}

void panel(juce::Graphics& g, juce::Rectangle<int> area, juce::Colour fill, juce::Colour border, float radius = 10.0f) {
    g.setColour(fill);
    g.fillRoundedRectangle(area.toFloat(), radius);
    g.setColour(border);
    g.drawRoundedRectangle(area.toFloat().reduced(0.5f), radius, 1.0f);
}

// Volume em trilho grosso, da esquerda para a direita, com marca no 0 dB.
struct LinkTheme final : juce::LookAndFeel_V4 {
    juce::Component* menuParent { nullptr };

    // A lista abre dentro da janela do plugin: como janela separada, o programa pode engolir o clique.
    juce::Component* getParentComponentForMenuOptions(const juce::PopupMenu::Options&) override { return menuParent; }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float position,
                          float, float, juce::Slider::SliderStyle, juce::Slider& slider) override {
        const auto track = juce::Rectangle<float>((float) x, (float) y + (float) height * 0.5f - 4.0f, (float) width, 8.0f);
        g.setColour(page);
        g.fillRoundedRectangle(track, 4.0f);
        g.setColour(deep);
        g.fillRoundedRectangle(track.withRight(position), 4.0f);
        g.setColour(muted);
        g.fillRect(slider.getPositionOfValue(0.0) - 1.0f, track.getCentreY() - 13.0f, 2.0f, 26.0f);
        const auto knob = juce::Rectangle<float>(18.0f, 18.0f).withCentre({ position, track.getCentreY() });
        g.setColour(juce::Colours::white);
        g.fillEllipse(knob);
        g.setColour(accent);
        g.drawEllipse(knob.reduced(1.5f), 3.0f);
    }
};

// Chave de ligar e desligar.
struct Switch final : juce::Button {
    Switch() : juce::Button("Procurar ao abrir") { setClickingTogglesState(true); setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    void paintButton(juce::Graphics& g, bool, bool) override {
        g.setColour(getToggleState() ? deep : line);
        g.fillRoundedRectangle(0.0f, 0.0f, 40.0f, 22.0f, 11.0f);
        g.setColour(juce::Colours::white);
        g.fillEllipse(getToggleState() ? 21.0f : 3.0f, 3.0f, 16.0f, 16.0f);
    }
};

// Os três cartões da aba Sobre.
class Tile final : public juce::Button {
public:
    Tile(const juce::String& title, const juce::String& subtitle, juce::Colour border, std::unique_ptr<juce::Drawable> image, const juce::String& symbol)
        : juce::Button(title), sub(subtitle), outline(border), icon(std::move(image)), glyph(symbol) {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    void paintButton(juce::Graphics& g, bool over, bool) override {
        auto area = getLocalBounds();
        panel(g, area, over ? card.brighter(0.08f) : card, outline);
        area.removeFromTop(10);
        const auto top = area.removeFromTop(28);
        if (icon != nullptr) icon->drawWithin(g, top.toFloat(), juce::RectanglePlacement::centred, 1.0f);
        else { g.setColour(accent); g.setFont(font(22.0f)); g.drawText(glyph, top, juce::Justification::centred); }
        area.removeFromTop(8);
        g.setColour(ink);
        g.setFont(font(13.0f, true));
        g.drawText(getName(), area.removeFromTop(18), juce::Justification::centred);
        g.setColour(muted);
        g.setFont(font(11.0f));
        g.drawText(sub, area.removeFromTop(16), juce::Justification::centred);
    }
private:
    juce::String sub;
    juce::Colour outline;
    std::unique_ptr<juce::Drawable> icon;
    juce::String glyph;
};

class LinkEditor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit LinkEditor(LinkProcessor& p) : AudioProcessorEditor(p), processor(p),
        logo(svg(BinaryData::ZLLinkZL_svg, BinaryData::ZLLinkZL_svgSize)),
        oneByte(svg(BinaryData::_1ByteLabssimbolo_svg, BinaryData::_1ByteLabssimbolo_svgSize)),
        site("Site", "1bytelabs.com.br", line, svg(BinaryData::_1ByteLabssimbolo_svg, BinaryData::_1ByteLabssimbolo_svgSize), {}),
        support("Apoiar o projeto", "Pelo LivePix", accent, {}, tx("♡")),
        licenses(tx("Licenças"), "Componentes", line, {}, tx("≡")) {
        theme.menuParent = this;
        theme.setColour(juce::TextButton::buttonColourId, page);
        theme.setColour(juce::TextButton::buttonOnColourId, deep);
        theme.setColour(juce::ComboBox::backgroundColourId, page);
        theme.setColour(juce::ComboBox::outlineColourId, line);
        theme.setColour(juce::PopupMenu::backgroundColourId, card);
        theme.setColour(juce::PopupMenu::highlightedBackgroundColourId, deep);
        theme.setColour(juce::Slider::textBoxOutlineColourId, line);
        setLookAndFeel(&theme);

        for (auto* c : std::initializer_list<juce::Component*> { &about, &donate, &send, &receive, &channel, &sources, &gain,
                 &check, &automatic, &site, &support, &licenses })
            addAndMakeVisible(c);

        donate.setColour(juce::TextButton::buttonColourId, card);
        donate.setColour(juce::ComboBox::outlineColourId, accent);
        donate.onClick = [] { juce::URL("https://livepix.gg/1bytelabs").launchInDefaultBrowser(); };
        send.onClick = [this] { processor.setReceive(false); refresh(); repaint(); };
        receive.onClick = [this] { processor.setReceive(true); refresh(); repaint(); };
        about.onClick = [this] { showingAbout = !showingAbout; refresh(); repaint(); };

        addChildComponent(hint);
        hint.setButtonText(tx("O outro computador não está recebendo o áudio? Ver como resolver"));
        hint.setFont(font(12.0f), false, juce::Justification::centredLeft);
        hint.setColour(juce::HyperlinkButton::textColourId, warn);
        hint.setTooltip({});
        hint.onClick = [this] {
            juce::AlertWindow::showAsync(juce::MessageBoxOptions().withTitle(tx("Rede pública"))
                .withMessage(tx(zosma::publicNetworkExplanation))
                .withButton(tx("Abrir configurações de rede")).withButton("Fechar")
                .withAssociatedComponent(this),
                [](int choice) { if (choice == 1) juce::Process::openDocument("ms-settings:network", {}); });
        };

        for (int i = 1; i <= 16; ++i) channel.addItem("ZL Link " + juce::String(i).paddedLeft('0', 2), i);
        channel.onChange = [this] { processor.audio.slot = juce::jmax(1, channel.getSelectedId()); };
        sources.setTextWhenNothingSelected("Escolha a fonte");
        sources.setTextWhenNoChoicesAvailable("Nenhuma fonte encontrada");
        sources.onChange = [this] {
            if (sources.getSelectedId() > 0) processor.audio.selectSource(sources.getText().toStdString());
        };

        gain.setRange(-60.0, 6.0, 0.1);
        gain.setSkewFactorFromMidPoint(-12.0);
        gain.textFromValueFunction = [](double v) { return juce::String(v, 1) + " dB"; };
        gain.setDoubleClickReturnValue(true, 0.0);
        gain.onValueChange = [this] { processor.audio.sendDb = static_cast<float>(gain.getValue()); };
        gain.updateText();

        check.onClick = [this] {
            if (update.state() == zosma::UpdateCheck::available) juce::URL(zosma::releasesPage).launchInDefaultBrowser();
            else update.start(ZL_VERSION);
            refresh(); repaint();
        };
        automatic.setToggleState(zosma::autoCheckEnabled(), juce::dontSendNotification);
        automatic.onClick = [this] { zosma::setAutoCheck(automatic.getToggleState()); };
        if (automatic.getToggleState()) update.start(ZL_VERSION);
        site.onClick = [] { juce::URL("https://1bytelabs.com.br").launchInDefaultBrowser(); };
        support.onClick = [] { juce::URL("https://livepix.gg/1bytelabs").launchInDefaultBrowser(); };
        licenses.onClick = [this] {
            juce::AlertWindow::showAsync(juce::MessageBoxOptions().withTitle(tx("Licenças")).withButton("OK")
                .withMessage(tx("JUCE (AGPLv3 ou licença JUCE)\nVST3 SDK (MIT)\nNDI SDK: https://ndi.link/ndisdk_license\nhttps://ndi.video"))
                .withAssociatedComponent(this), nullptr);
        };

        setSize(480, 500);
        refresh();
        startTimerHz(30);
    }
    ~LinkEditor() override { setLookAndFeel(nullptr); }

    void resized() override {
        about.setBounds(370, 20, 90, 34);
        donate.setBounds(214, 20, 146, 34);
        hint.setBounds(52, 105, 400, 16);
        send.setBounds(32, 122, 208, 36);
        receive.setBounds(240, 122, 208, 36);
        channel.setBounds(32, 196, 416, 34);
        sources.setBounds(32, 196, 416, 34);
        gain.setBounds(24, 372, 432, 30);
        gain.setTextBoxStyle(juce::Slider::TextBoxRight, false, 80, 28);
        check.setBounds(300, 206, 148, 34);
        automatic.setBounds(408, 282, 40, 22);
        site.setBounds(16, 338, 144, 92);
        support.setBounds(168, 338, 144, 92);
        licenses.setBounds(320, 338, 144, 92);
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(page);
        if (logo != nullptr) logo->drawWithin(g, { 20.0f, 18.0f, 38.0f, 38.0f }, juce::RectanglePlacement::centred, 1.0f);
        paintName(g, 70, 22, 23.0f);
        if (showingAbout) paintAbout(g);
        else paintMain(g);
    }

private:
    void paintName(juce::Graphics& g, int x, int y, float size) {
        juce::AttributedString name;
        name.append("ZL ", font(size, true), ink);
        name.append("Link", font(size, true), accent);
        name.draw(g, juce::Rectangle<float>((float) x, (float) y, 150.0f, size + 8.0f));
    }

    void label(juce::Graphics& g, const juce::String& value, int x, int y, int w, float size = 13.0f,
               juce::Colour colour = ink, juce::Justification where = juce::Justification::centredLeft, bool bold = false) {
        g.setColour(colour);
        g.setFont(font(size, bold));
        g.drawText(value, x, y, w, 18, where);
    }

    void paintMain(juce::Graphics& g) {
        auto& a = processor.audio;
        const bool receiving = a.receiveMode.load();
        panel(g, { 16, 72, 448, 412 }, card, card);

        const int state = a.status.load();
        g.setColour(state == 3 ? bad : state == 2 ? good : warn);
        g.fillEllipse(36.0f, 92.0f, 12.0f, 12.0f);
        label(g, statusText, 56, 89, 396);

        label(g, receiving ? "Receber de" : "Enviar como", 32, 173, 300);
        label(g, receiving ? "Sinal recebido" : "Sinal de entrada", 32, 248, 300);
        for (int ch = 0; ch < 2; ++ch) paintMeter(g, ch, 274 + ch * 18);
        for (int db : { -48, -36, -24, -12, -6, 0 }) {
            const int x = 50 + juce::roundToInt(398.0f * (float) (db + 60) / 60.0f);
            label(g, juce::String(db), db == 0 ? x - 30 : x - 20, 309, db == 0 ? 30 : 40, 10.0f, muted,
                  db == 0 ? juce::Justification::centredRight : juce::Justification::centred);
        }
        label(g, receiving ? "Volume recebido" : "Volume enviado", 32, 347, 300);
        const float zero = (float) gain.getX() + gain.getPositionOfValue(0.0);
        label(g, "0 dB", juce::roundToInt(zero) - 20, 404, 40, 10.0f, muted, juce::Justification::centred);
    }

    static float meterPosition(float amplitude) {
        return juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(amplitude, -60.0f) + 60.0f) / 60.0f);
    }

    // Verde até -18 dB, amarelo até -3 dB, vermelho acima; o traço é o pico recente.
    void paintMeter(juce::Graphics& g, int ch, int y) {
        label(g, ch == 0 ? "E" : "D", 32, y - 4, 16, 11.0f, muted);
        const juce::Rectangle<float> bar(50.0f, (float) y, 398.0f, 11.0f);
        g.setColour(page);
        g.fillRoundedRectangle(bar, 3.0f);
        const float fill = meterPosition(level[ch]);
        const float stops[] { 0.0f, 0.70f, 0.95f, 1.0f };
        const juce::Colour colours[] { good, warn, bad };
        for (int i = 0; i < 3; ++i) {
            const float to = juce::jmin(fill, stops[i + 1]);
            if (to <= stops[i]) break;
            g.setColour(colours[i]);
            g.fillRect(bar.getX() + bar.getWidth() * stops[i], bar.getY(), bar.getWidth() * (to - stops[i]), bar.getHeight());
        }
        const float peak = meterPosition(held[ch]);
        if (peak > 0.0f) {
            g.setColour(peak > 0.95f ? bad : peak > 0.70f ? warn : good);
            g.fillRect(bar.getX() + bar.getWidth() * peak - 3.0f, bar.getY(), 3.0f, bar.getHeight());
        }
    }

    void paintAbout(juce::Graphics& g) {
        panel(g, { 16, 72, 448, 104 }, card, line, 12.0f);
        if (logo != nullptr) logo->drawWithin(g, { 32.0f, 88.0f, 72.0f, 72.0f }, juce::RectanglePlacement::centred, 1.0f);
        paintName(g, 120, 94, 22.0f);
        panel(g, { 222, 98, 88, 21 }, page, line);
        label(g, tx("Versão " ZL_VERSION), 222, 99, 88, 10.0f, muted, juce::Justification::centred);
        label(g, tx("Áudio entre computadores pela rede local."), 120, 134, 330, 13.0f, muted);

        panel(g, { 16, 188, 448, 138 }, card, line, 12.0f);
        const auto state = update.state();
        const bool newer = state == zosma::UpdateCheck::available, broken = state == zosma::UpdateCheck::failed;
        label(g, newer ? tx("Versão nova disponível: ") + juce::String(update.version())
                  : state == zosma::UpdateCheck::checking ? tx("Procurando…")
                  : state == zosma::UpdateCheck::current ? tx("Você está na versão mais recente")
                  : broken ? tx("Não foi possível procurar agora") : tx("Atualizações"),
              34, 205, 262, 13.0f, newer ? accent : broken ? warn : ink, juce::Justification::centredLeft, true);
        label(g, broken ? tx("Verifique a internet e tente de novo.") : tx("Você está usando a versão " ZL_VERSION "."),
              34, 224, 262, 12.0f, muted);
        g.setColour(line);
        g.fillRect(32, 258, 416, 1);
            label(g, tx("Procurar ao abrir o plugin"), 34, 274, 300, 13.0f, muted);
            label(g, tx("Só avisa; nada é instalado sem você mandar."), 34, 293, 340, 12.0f, muted);

        if (oneByte != nullptr) oneByte->drawWithin(g, { 164.0f, 448.0f, 16.0f, 16.0f }, juce::RectanglePlacement::centred, 1.0f);
        label(g, "Um produto 1Byte Labs", 186, 447, 200, 12.0f, muted);
        label(g, tx("NDI® é marca da Vizrt NDI AB, sem afiliação com este programa."), 16, 470, 448, 10.0f, muted, juce::Justification::centred);
    }

    void timerCallback() override {
        // O motor guarda o maior pico desde a última leitura; aqui ele é consumido e cai aos poucos.
        for (int ch = 0; ch < 2; ++ch) {
            const float peak = processor.audio.peaks[ch].exchange(0.0f);
            level[ch] = juce::jmax(peak, level[ch] * 0.85f);
            if (peak >= held[ch]) { held[ch] = peak; holdTicks[ch] = 45; }
            else if (holdTicks[ch] > 0) --holdTicks[ch];
            else held[ch] *= 0.9f;
        }
        refresh();
        repaint();
    }

    void refresh() {
        auto& a = processor.audio;
        const bool receiving = a.receiveMode.load();
        for (auto* c : std::initializer_list<juce::Component*> { &send, &receive, &gain })
            c->setVisible(!showingAbout);
        for (auto* c : std::initializer_list<juce::Component*> { &check, &automatic, &site, &support, &licenses })
            c->setVisible(showingAbout);
        donate.setVisible(!showingAbout); // na aba Sobre o apoio já é um dos cartões
        channel.setVisible(!showingAbout && !receiving);
        sources.setVisible(!showingAbout && receiving);
        const bool newer = update.state() == zosma::UpdateCheck::available;
        about.setButtonText(showingAbout ? "Voltar" : newer ? tx("Nova versão") : juce::String("Sobre"));
        about.setColour(juce::ComboBox::outlineColourId, newer && !showingAbout ? accent : line);
        check.setButtonText(newer ? juce::String("Baixar") : tx("Procurar atualização"));
        check.setEnabled(update.state() != zosma::UpdateCheck::checking);
        send.setToggleState(!receiving, juce::dontSendNotification);
        receive.setToggleState(receiving, juce::dontSendNotification);
        if (!channel.isPopupActive()) channel.setSelectedId(a.slot.load(), juce::dontSendNotification);
        if (!gain.isMouseButtonDown()) gain.setValue(a.sendDb.load(), juce::dontSendNotification);

        if (receiving && !sources.isPopupActive()) {
            juce::StringArray names;
            for (const auto& n : a.sources()) names.add(juce::String::fromUTF8(n.c_str()));
            const auto selected = juce::String::fromUTF8(a.selectedSource().c_str());
            if (selected.isNotEmpty()) names.addIfNotAlreadyThere(selected);
            if (names != shown) {
                shown = names;
                sources.clear(juce::dontSendNotification);
                sources.addItemList(names, 1);
            }
            sources.setSelectedId(names.indexOf(selected) + 1, juce::dontSendNotification);
        }

        const int state = a.status.load();
        statusText = state == 3 ? (receiving ? "Erro no NDI" : tx("Erro: este canal já pode estar em uso. Escolha outro."))
            : state == 2 ? "Conectado" : !a.processing.load() ? tx("Sem áudio do programa")
            : receiving ? "Aguardando a fonte" : "Aguardando um receptor";
        const bool blocked = publicHint.update(!receiving && state == 1);
        hint.setVisible(blocked && !showingAbout);
    }

    LinkProcessor& processor;
    LinkTheme theme;
    std::unique_ptr<juce::Drawable> logo, oneByte;
    juce::HyperlinkButton hint;
    zosma::PublicNetworkHint publicHint;
    zosma::UpdateCheck update;
    Switch automatic;
    juce::TextButton donate { tx("♡ Apoiar o projeto") };
    juce::TextButton about { "Sobre" }, send { "Enviar" }, receive { "Receber" }, check { tx("Procurar atualização") };
    Tile site, support, licenses;
    juce::ComboBox channel, sources;
    juce::Slider gain { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::StringArray shown;
    juce::String statusText;
    bool showingAbout { false };
    float level[2] {}, held[2] {};
    int holdTicks[2] {};
};
}

juce::AudioProcessorEditor* LinkProcessor::createEditor() { return new LinkEditor(*this); }
