#pragma once

#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace rotogate
{

// 32-bar interactive step sequencer grid.
// - Bars beyond seq_steps are greyed out.
// - Click/drag edits seq_step_01..32 with begin/endChangeGesture.
// - Current playing step highlighted via atomic updated by the audio thread.
class StepGrid : public juce::Component,
                 public juce::SettableTooltipClient
{
public:
    StepGrid(juce::AudioProcessorValueTreeState& state,
             std::atomic<int>& activeStepAtomic);
    ~StepGrid() override;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    int stepIndexAt(float x) const noexcept;
    float valueAt(float y) const noexcept;
    void applyEdit(const juce::MouseEvent& e);
    void endActiveGesture();

    juce::AudioProcessorValueTreeState& apvts;
    std::atomic<int>& currentStep;
    int draggingStep = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StepGrid)
};

} // namespace rotogate
