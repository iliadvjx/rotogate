#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "core/ParamDefs.h"
#include "core/Presets.h"
#include <algorithm>
#include <cmath>

RotoGateAudioProcessor::RotoGateAudioProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)
          .withInput("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts(*this, nullptr, "PARAMETERS", rotogate::createParameterLayout())
{
    cachedParams.bind(apvts);
    bypassParamPtr = apvts.getParameter("bypass");

    // Listen only to latency-affecting parameters
    for (const auto& def : rotogate::getParamDefs())
    {
        if (def.isLatencyAffecting)
            apvts.addParameterListener(def.id, this);
    }
}

RotoGateAudioProcessor::~RotoGateAudioProcessor()
{
    cancelPendingUpdate();
    for (const auto& def : rotogate::getParamDefs())
    {
        if (def.isLatencyAffecting)
            apvts.removeParameterListener(def.id, this);
    }
}

const juce::String RotoGateAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool RotoGateAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto mainIn = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != juce::AudioChannelSet::stereo() || mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.inputBuses.getReference(1);
        if (!sc.isDisabled() && sc != juce::AudioChannelSet::stereo())
            return false;
    }

    return true;
}

void RotoGateAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const int safeBlock = std::max(64, samplesPerBlock);
    engine.prepare(sampleRate, safeBlock);
    cachedParams.readInto(workingParams);

    const int latency = engine.getLatencySamples(workingParams);
    lastReportedLatency.store(latency, std::memory_order_relaxed);
    setLatencySamples(latency);
}

void RotoGateAudioProcessor::releaseResources()
{
    engine.reset();
}

void RotoGateAudioProcessor::parameterChanged(const juce::String& /*parameterID*/, float /*newValue*/)
{
    // Never call setLatencySamples on the audio thread — defer to message thread.
    triggerAsyncUpdate();
}

void RotoGateAudioProcessor::handleAsyncUpdate()
{
    updateLatencyOnMessageThread();
}

void RotoGateAudioProcessor::updateLatencyOnMessageThread()
{
    const auto* osPtr = apvts.getRawParameterValue("oversampling");
    const auto* laPtr = apvts.getRawParameterValue("thr_lookahead_ms");
    const int osMode = osPtr ? static_cast<int>(std::lround(osPtr->load(std::memory_order_relaxed))) : 1;
    const int laChoice = laPtr ? static_cast<int>(std::lround(laPtr->load(std::memory_order_relaxed))) : 2;

    const int newLatency = engine.getLatencySamples(osMode, laChoice);
    if (newLatency != lastReportedLatency.load(std::memory_order_relaxed))
    {
        lastReportedLatency.store(newLatency, std::memory_order_relaxed);
        setLatencySamples(newLatency);
    }
}

void RotoGateAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& /*midiMessages*/)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    auto mainBus = getBusBuffer(buffer, true, 0);
    if (mainBus.getNumChannels() < 2)
        return;

    // Optional external sidechain bus (silently fallback to internal if disabled/disconnected)
    const float* scL = nullptr;
    const float* scR = nullptr;
    if (getBusCount(true) > 1)
    {
        if (const auto* scBus = getBus(true, 1); scBus != nullptr && scBus->isEnabled())
        {
            auto scBuf = getBusBuffer(buffer, true, 1);
            if (scBuf.getNumChannels() >= 2 && scBuf.getNumSamples() >= numSamples)
            {
                scL = scBuf.getReadPointer(0);
                scR = scBuf.getReadPointer(1);
            }
        }
    }

    // Read all parameters lock-free from cached atomic pointers
    cachedParams.readInto(workingParams);

    // Read host transport once per block
    rotogate::TransportInfo transport;
    if (auto* playHead = getPlayHead())
    {
        if (auto pos = playHead->getPosition())
        {
            transport.isPlaying = pos->getIsPlaying();
            if (auto bpm = pos->getBpm())
            {
                transport.bpm = *bpm;
                transport.bpmValid = (*bpm >= 20.0 && *bpm <= 300.0);
            }
            if (auto ppq = pos->getPpqPosition())
            {
                transport.ppq = *ppq;
                transport.ppqValid = true;
            }
        }
    }

    float* outL = mainBus.getWritePointer(0);
    float* outR = mainBus.getWritePointer(1);

    engine.processBlock(outL, outR, scL, scR, numSamples, workingParams, transport);

    // Update live readouts atomically
    meterHornHz.store(static_cast<float>(engine.getHornHz()), std::memory_order_relaxed);
    meterDrumHz.store(static_cast<float>(engine.getDrumHz()), std::memory_order_relaxed);
    meterGateGain.store(engine.getLastGateGain(), std::memory_order_relaxed);
    meterCurrentStep.store(engine.getCurrentStep(), std::memory_order_relaxed);
    meterBpm.store(static_cast<float>(engine.getEffectiveBpm()), std::memory_order_relaxed);
    meterIsPlaying.store(transport.isPlaying, std::memory_order_relaxed);
}

juce::AudioProcessorParameter* RotoGateAudioProcessor::getBypassParameter() const
{
    return bypassParamPtr;
}

int RotoGateAudioProcessor::getNumPrograms()
{
    return rotogate::getNumFactoryPresets();
}

int RotoGateAudioProcessor::getCurrentProgram()
{
    return currentProgramIndex;
}

void RotoGateAudioProcessor::setCurrentProgram(int index)
{
    applyPreset(index);
}

const juce::String RotoGateAudioProcessor::getProgramName(int index)
{
    const auto& presets = rotogate::getFactoryPresets();
    if (index >= 0 && index < static_cast<int>(presets.size()))
        return presets[static_cast<size_t>(index)].name;
    return {};
}

void RotoGateAudioProcessor::changeProgramName(int /*index*/, const juce::String& /*newName*/)
{
}

void RotoGateAudioProcessor::resetToInit()
{
    applyPreset(0);
}

void RotoGateAudioProcessor::applyPreset(int presetIndex)
{
    const auto& presets = rotogate::getFactoryPresets();
    if (presets.empty())
        return;

    const int idx = std::clamp(presetIndex, 0, static_cast<int>(presets.size()) - 1);
    currentProgramIndex = idx;

    const rotogate::EngineParams presetParams = rotogate::buildPresetParams(idx);
    for (const auto& def : rotogate::getParamDefs())
    {
        if (auto* param = apvts.getParameter(def.id))
        {
            const float plainVal = def.getter(presetParams);
            const float normVal = param->convertTo0to1(plainVal);
            param->setValueNotifyingHost(normVal);
        }
    }
    triggerAsyncUpdate();
}

void RotoGateAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("currentProgram", currentProgramIndex, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void RotoGateAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        if (xml->hasTagName(apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml(*xml);
            currentProgramIndex = tree.getProperty("currentProgram", 0);
            apvts.replaceState(tree);
            triggerAsyncUpdate();
        }
    }
}

juce::AudioProcessorEditor* RotoGateAudioProcessor::createEditor()
{
    return new RotoGateAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RotoGateAudioProcessor();
}
