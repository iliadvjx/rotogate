#pragma once

#include "ParameterLayout.h"
#include "core/Params.h"
#include "core/RotoGateEngine.h"
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>

class RotoGateAudioProcessor : public juce::AudioProcessor,
                               private juce::AudioProcessorValueTreeState::Listener,
                               private juce::AsyncUpdater
{
public:
    RotoGateAudioProcessor();
    ~RotoGateAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override;

    void resetToInit();
    void applyPreset(int presetIndex);

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }

    // Live atomic readouts for Editor / StepGrid
    std::atomic<float> meterHornHz{ 0.0f };
    std::atomic<float> meterDrumHz{ 0.0f };
    std::atomic<float> meterGateGain{ 1.0f };
    std::atomic<int> meterCurrentStep{ 0 };
    std::atomic<float> meterBpm{ 120.0f };
    std::atomic<bool> meterIsPlaying{ false };

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void handleAsyncUpdate() override;
    void updateLatencyOnMessageThread();

    juce::AudioProcessorValueTreeState apvts;
    rotogate::CachedParamPtrs cachedParams;
    rotogate::RotoGateEngine engine;
    rotogate::EngineParams workingParams;

    int currentProgramIndex = 0;
    std::atomic<int> lastReportedLatency{ -1 };
    juce::AudioProcessorParameter* bypassParamPtr = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RotoGateAudioProcessor)
};
