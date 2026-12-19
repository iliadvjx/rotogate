#include "StepGrid.h"
#include "core/ParamDefs.h"
#include <algorithm>
#include <cmath>

namespace rotogate
{

StepGrid::StepGrid(juce::AudioProcessorValueTreeState& state,
                   std::atomic<int>& activeStepAtomic)
    : apvts(state), currentStep(activeStepAtomic)
{
    setTooltip("Click or drag bars to edit sequencer step levels (0..1). Bars beyond Seq Steps are inactive.");
}

StepGrid::~StepGrid()
{
    endActiveGesture();
}

int StepGrid::stepIndexAt(float x) const noexcept
{
    const float w = static_cast<float>(getWidth());
    if (w <= 0.0f)
        return 0;
    return std::clamp(static_cast<int>((x / w) * 32.0f), 0, 31);
}

float StepGrid::valueAt(float y) const noexcept
{
    const float h = static_cast<float>(getHeight()) - 18.0f;
    if (h <= 1.0f)
        return 1.0f;
    return std::clamp(1.0f - (y - 4.0f) / h, 0.0f, 1.0f);
}

void StepGrid::endActiveGesture()
{
    if (draggingStep >= 0)
    {
        if (auto* param = apvts.getParameter(seqStepParamId(draggingStep)))
            param->endChangeGesture();
        draggingStep = -1;
    }
}

void StepGrid::applyEdit(const juce::MouseEvent& e)
{
    const int idx = stepIndexAt(e.position.x);
    const float val = valueAt(e.position.y);

    if (idx != draggingStep)
    {
        endActiveGesture();
        draggingStep = idx;
        if (auto* param = apvts.getParameter(seqStepParamId(draggingStep)))
            param->beginChangeGesture();
    }

    if (auto* param = apvts.getParameter(seqStepParamId(idx)))
        param->setValueNotifyingHost(val);

    repaint();
}

void StepGrid::mouseDown(const juce::MouseEvent& e)
{
    applyEdit(e);
}

void StepGrid::mouseDrag(const juce::MouseEvent& e)
{
    applyEdit(e);
}

void StepGrid::mouseUp(const juce::MouseEvent& /*e*/)
{
    endActiveGesture();
}

void StepGrid::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.fillAll(juce::Colour(0xff1e2228));
    g.setColour(juce::Colour(0xff3a404a));
    g.drawRect(bounds, 1.0f);

    const auto* stepsPtr = apvts.getRawParameterValue("seq_steps");
    const int activeSteps = stepsPtr ? std::clamp(static_cast<int>(std::lround(stepsPtr->load())), 1, 32) : 16;
    const int playingStep = currentStep.load(std::memory_order_relaxed);

    const float cellW = bounds.getWidth() / 32.0f;
    const float barAreaH = bounds.getHeight() - 18.0f;
    const float topY = 4.0f;

    g.setFont(10.0f);

    for (int i = 0; i < 32; ++i)
    {
        const float x = static_cast<float>(i) * cellW + 1.5f;
        const float w = std::max(2.0f, cellW - 3.0f);
        const bool enabled = (i < activeSteps);
        const bool isCurrent = enabled && (i == playingStep);

        const auto* valPtr = apvts.getRawParameterValue(seqStepParamId(i));
        const float level = valPtr ? std::clamp(valPtr->load(), 0.0f, 1.0f) : 1.0f;

        // Background slot
        g.setColour(enabled ? (isCurrent ? juce::Colour(0xff354656) : juce::Colour(0xff272c34))
                            : juce::Colour(0xff1b1d21));
        g.fillRect(x, topY, w, barAreaH);

        // Beat divider lines every 4 steps
        if (i > 0 && (i % 4) == 0)
        {
            g.setColour(juce::Colour(0xff525a66));
            g.drawVerticalLine(static_cast<int>(static_cast<float>(i) * cellW), topY, topY + barAreaH);
        }

        // Level bar
        const float barH = level * (barAreaH - 2.0f);
        const float barY = topY + barAreaH - barH - 1.0f;
        if (enabled)
            g.setColour(isCurrent ? juce::Colour(0xffffb347) : juce::Colour(0xff4da3ff));
        else
            g.setColour(juce::Colour(0xff4a4f57));

        if (barH > 0.5f)
            g.fillRect(x + 1.0f, barY, std::max(1.0f, w - 2.0f), barH);

        // Playhead outline
        if (isCurrent)
        {
            g.setColour(juce::Colour(0xffffd166));
            g.drawRect(x, topY, w, barAreaH, 1.5f);
        }

        // Step number label (1..32)
        g.setColour(enabled ? juce::Colour(0xffc5cdd8) : juce::Colour(0xff606670));
        g.drawText(juce::String(i + 1),
                   static_cast<int>(x), static_cast<int>(topY + barAreaH + 1.0f),
                   static_cast<int>(w), 13,
                   juce::Justification::centred, false);
    }
}

} // namespace rotogate
