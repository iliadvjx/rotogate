#include "PluginEditor.h"
#include "core/Presets.h"
#include <algorithm>
#include <cstring>

void RotoGateAudioProcessorEditor::ParamPanel::addSectionHeader(const juce::String& title)
{
    auto hdr = std::make_unique<juce::Label>();
    hdr->setText(title, juce::dontSendNotification);
    hdr->setFont(juce::FontOptions(14.0f).withStyle("Bold"));
    hdr->setColour(juce::Label::textColourId, juce::Colour(0xff9bc4ff));
    hdr->setColour(juce::Label::backgroundColourId, juce::Colour(0xff252a33));
    addAndMakeVisible(*hdr);
    items.push_back({ Item::Header, hdr.get(), nullptr, 24 });
    owned.push_back(std::move(hdr));
}

void RotoGateAudioProcessorEditor::ParamPanel::addRow(std::unique_ptr<juce::Label> lbl,
                                                      std::unique_ptr<juce::Component> ctrl)
{
    addAndMakeVisible(*lbl);
    addAndMakeVisible(*ctrl);
    items.push_back({ Item::Row, lbl.get(), ctrl.get(), 24 });
    owned.push_back(std::move(lbl));
    owned.push_back(std::move(ctrl));
}

void RotoGateAudioProcessorEditor::ParamPanel::addFullWidth(std::unique_ptr<juce::Component> comp, int height)
{
    addAndMakeVisible(*comp);
    items.push_back({ Item::Full, comp.get(), nullptr, height });
    owned.push_back(std::move(comp));
}

int RotoGateAudioProcessorEditor::ParamPanel::computeLayout(int width)
{
    const int margin = 10;
    const int gap = 6;
    const int usableW = std::max(300, width - margin * 2);
    const bool twoCol = usableW >= 620;
    const int colW = twoCol ? (usableW - 18) / 2 : usableW;
    const int labelW = 148;

    int y = margin;
    int col = 0;
    int rowHeight = 26;

    auto flushCol = [&]() {
        if (col != 0)
        {
            col = 0;
            y += rowHeight + gap;
        }
    };

    for (const auto& item : items)
    {
        if (item.kind == Item::Header)
        {
            flushCol();
            item.first->setBounds(margin, y, usableW, item.customHeight);
            y += item.customHeight + gap;
        }
        else if (item.kind == Item::Full)
        {
            flushCol();
            item.first->setBounds(margin, y, usableW, item.customHeight);
            y += item.customHeight + gap + 2;
        }
        else // Row
        {
            const int x = margin + (twoCol ? col * (colW + 18) : 0);
            item.first->setBounds(x, y, labelW, item.customHeight);
            item.second->setBounds(x + labelW + 4, y, std::max(100, colW - labelW - 4), item.customHeight);

            if (twoCol)
            {
                if (col == 0)
                {
                    col = 1;
                }
                else
                {
                    col = 0;
                    y += item.customHeight + gap;
                }
            }
            else
            {
                y += item.customHeight + gap;
            }
        }
    }

    flushCol();
    return y + margin;
}

RotoGateAudioProcessorEditor::RotoGateAudioProcessorEditor(RotoGateAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    setResizable(true, true);
    setResizeLimits(720, 520, 1600, 1100);
    setSize(880, 620);

    // Top bar
    presetLabel.setText("Preset:", juce::dontSendNotification);
    presetLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(presetLabel);

    for (int i = 0; i < rotogate::getNumFactoryPresets(); ++i)
        presetBox.addItem(rotogate::getFactoryPresets()[static_cast<size_t>(i)].name, i + 1);
    presetBox.setSelectedId(processor.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.setTooltip("Select a factory preset");
    presetBox.onChange = [this]() {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0)
            processor.applyPreset(idx);
    };
    addAndMakeVisible(presetBox);

    resetButton.setTooltip("Reset all parameters to Init defaults");
    resetButton.onClick = [this]() {
        processor.resetToInit();
        presetBox.setSelectedId(1, juce::dontSendNotification);
    };
    addAndMakeVisible(resetButton);

    readoutLabel.setJustificationType(juce::Justification::centredRight);
    readoutLabel.setFont(juce::FontOptions(12.5f));
    readoutLabel.setColour(juce::Label::textColourId, juce::Colour(0xffe0e6ef));
    addAndMakeVisible(readoutLabel);

    // Build tabs directly from ParamDefs single-source-of-truth table
    populateTab(globalPanel, { { "Global", rotogate::ParamGroup::Global } }, false);
    populateTab(lesliePanel,
                { { "Leslie / Rotary Speaker", rotogate::ParamGroup::Leslie },
                  { "Farfisa Electronic Engine", rotogate::ParamGroup::Farfisa } },
                false);
    populateTab(gatePanel,
                { { "Gate Common", rotogate::ParamGroup::GateCommon },
                  { "Sequencer Gate", rotogate::ParamGroup::Sequencer },
                  { "LFO Gate", rotogate::ParamGroup::LFO },
                  { "Threshold Gate", rotogate::ParamGroup::Threshold } },
                true);

    globalViewport.setViewedComponent(&globalPanel, false);
    leslieViewport.setViewedComponent(&lesliePanel, false);
    gateViewport.setViewedComponent(&gatePanel, false);
    globalViewport.setScrollBarsShown(true, false);
    leslieViewport.setScrollBarsShown(true, false);
    gateViewport.setScrollBarsShown(true, false);

    tabs.addTab("Global", juce::Colour(0xff2c313a), &globalViewport, false);
    tabs.addTab("Leslie", juce::Colour(0xff2c313a), &leslieViewport, false);
    tabs.addTab("Gate", juce::Colour(0xff2c313a), &gateViewport, false);
    addAndMakeVisible(tabs);

    startTimerHz(20);
}

RotoGateAudioProcessorEditor::~RotoGateAudioProcessorEditor()
{
    stopTimer();
    // Detach widgets before destroying attachments
    sliderAttachments.clear();
    comboAttachments.clear();
    buttonAttachments.clear();
}

void RotoGateAudioProcessorEditor::populateTab(
    ParamPanel& panel,
    const std::vector<std::pair<juce::String, rotogate::ParamGroup>>& sections,
    bool includeStepGrid)
{
    auto& apvts = processor.getAPVTS();
    const auto& defs = rotogate::getParamDefs();

    for (const auto& [title, group] : sections)
    {
        panel.addSectionHeader(title);

        if (includeStepGrid && group == rotogate::ParamGroup::Sequencer)
        {
            auto grid = std::make_unique<rotogate::StepGrid>(apvts, processor.meterCurrentStep);
            panel.addFullWidth(std::move(grid), 120);
        }

        for (const auto& def : defs)
        {
            if (def.group != group)
                continue;
            // Skip seq_step_01..32 (edited in StepGrid)
            if (std::strncmp(def.id, "seq_step_", 9) == 0)
                continue;

            auto lbl = std::make_unique<juce::Label>();
            juce::String lblText = def.name;
            if (def.unit != nullptr && def.unit[0] != '\0')
                lblText += " (" + juce::String(def.unit) + ")";
            lbl->setText(lblText, juce::dontSendNotification);
            lbl->setJustificationType(juce::Justification::centredRight);
            lbl->setFont(juce::FontOptions(12.0f));
            lbl->setTooltip(def.tooltip);

            switch (def.type)
            {
                case rotogate::ParamType::Float:
                case rotogate::ParamType::Int:
                {
                    auto slider = std::make_unique<juce::Slider>(
                        juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
                    slider->setTextBoxStyle(juce::Slider::TextBoxRight, false, 64, 20);
                    slider->setDoubleClickReturnValue(true, static_cast<double>(def.defaultVal));
                    slider->setTooltip(def.tooltip);
                    if (def.unit != nullptr && def.unit[0] != '\0')
                        slider->setTextValueSuffix(" " + juce::String(def.unit));

                    sliderAttachments.push_back(
                        std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                            apvts, def.id, *slider));
                    panel.addRow(std::move(lbl), std::move(slider));
                    break;
                }
                case rotogate::ParamType::Choice:
                {
                    auto combo = std::make_unique<juce::ComboBox>();
                    for (int i = 0; i < def.numChoices; ++i)
                        combo->addItem(def.choices[i], i + 1);
                    combo->setTooltip(def.tooltip);

                    comboAttachments.push_back(
                        std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                            apvts, def.id, *combo));
                    panel.addRow(std::move(lbl), std::move(combo));
                    break;
                }
                case rotogate::ParamType::Bool:
                {
                    auto toggle = std::make_unique<juce::ToggleButton>();
                    toggle->setButtonText("On");
                    toggle->setTooltip(def.tooltip);

                    buttonAttachments.push_back(
                        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                            apvts, def.id, *toggle));
                    panel.addRow(std::move(lbl), std::move(toggle));
                    break;
                }
            }
        }
    }
}

void RotoGateAudioProcessorEditor::timerCallback()
{
    const float hHz = processor.meterHornHz.load(std::memory_order_relaxed);
    const float dHz = processor.meterDrumHz.load(std::memory_order_relaxed);
    displayGateGain = processor.meterGateGain.load(std::memory_order_relaxed);
    const float bpm = processor.meterBpm.load(std::memory_order_relaxed);
    const bool playing = processor.meterIsPlaying.load(std::memory_order_relaxed);

    readoutLabel.setText(
        "Horn: " + juce::String(hHz, 2) + " Hz  |  Drum: " + juce::String(dHz, 2)
        + " Hz  |  BPM: " + juce::String(bpm, 1)
        + (playing ? "  [PLAY]" : "  [STOP]"),
        juce::dontSendNotification);

    // Repaint gate gain bar + StepGrid playhead
    repaint(getWidth() - 120, 8, 110, 26);
    if (tabs.getCurrentTabIndex() == 2)
        gatePanel.repaint();
}

void RotoGateAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff181b20));

    // Gate gain bar at top-right
    const int barX = getWidth() - 116;
    const int barY = 12;
    const int barW = 104;
    const int barH = 16;

    g.setColour(juce::Colour(0xff252a33));
    g.fillRect(barX, barY, barW, barH);
    g.setColour(juce::Colour(0xff4ade80));
    const int fillW = static_cast<int>(std::clamp(displayGateGain, 0.0f, 1.0f) * static_cast<float>(barW - 2));
    g.fillRect(barX + 1, barY + 1, fillW, barH - 2);
    g.setColour(juce::Colour(0xff4a5260));
    g.drawRect(barX, barY, barW, barH, 1);

    g.setColour(juce::Colours::white);
    g.setFont(10.0f);
    g.drawText("GATE", barX, barY, barW, barH, juce::Justification::centred);
}

void RotoGateAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();
    auto topBar = area.removeFromTop(40).reduced(8, 6);

    topBar.removeFromRight(114); // space for gate gain bar
    presetLabel.setBounds(topBar.removeFromLeft(52));
    presetBox.setBounds(topBar.removeFromLeft(220));
    topBar.removeFromLeft(8);
    resetButton.setBounds(topBar.removeFromLeft(96));
    readoutLabel.setBounds(topBar);

    tabs.setBounds(area);

    const int vpW = std::max(320, area.getWidth() - 18);
    auto layoutPanel = [vpW](ParamPanel& panel) {
        const int h = panel.computeLayout(vpW);
        panel.setSize(vpW, h);
    };

    layoutPanel(globalPanel);
    layoutPanel(lesliePanel);
    layoutPanel(gatePanel);
}
