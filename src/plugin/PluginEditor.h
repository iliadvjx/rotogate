#pragma once

#include "PluginProcessor.h"
#include "StepGrid.h"
#include "core/ParamDefs.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <vector>

class RotoGateAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit RotoGateAudioProcessorEditor(RotoGateAudioProcessor&);
    ~RotoGateAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct ControlRow
    {
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::Component> widget;
    };

    class ParamPanel : public juce::Component
    {
    public:
        void addSectionHeader(const juce::String& title);
        void addRow(std::unique_ptr<juce::Label> lbl, std::unique_ptr<juce::Component> ctrl);
        void addFullWidth(std::unique_ptr<juce::Component> comp, int height);
        int computeLayout(int width);

        struct Item
        {
            enum Kind { Header, Row, Full } kind;
            juce::Component* first = nullptr;
            juce::Component* second = nullptr;
            int customHeight = 0;
        };

        std::vector<std::unique_ptr<juce::Component>> owned;
        std::vector<Item> items;
    };

    void populateTab(ParamPanel& panel,
                     const std::vector<std::pair<juce::String, rotogate::ParamGroup>>& sections,
                     bool includeStepGrid);
    void timerCallback() override;

    RotoGateAudioProcessor& processor;
    juce::TooltipWindow tooltipWindow{ this, 450 };

    // Top bar: preset selector, reset button, live readouts
    juce::Label presetLabel;
    juce::ComboBox presetBox;
    juce::TextButton resetButton{ "Reset to Init" };
    juce::Label readoutLabel;

    // Gate bar visual indicator
    float displayGateGain = 1.0f;

    juce::TabbedComponent tabs{ juce::TabbedButtonBar::TabsAtTop };
    ParamPanel globalPanel;
    ParamPanel lesliePanel;
    ParamPanel gatePanel;
    juce::Viewport globalViewport;
    juce::Viewport leslieViewport;
    juce::Viewport gateViewport;

    // Attachments must outlive their widgets (declared after panels or cleared before)
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAttachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RotoGateAudioProcessorEditor)
};
