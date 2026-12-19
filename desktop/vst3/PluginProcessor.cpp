#include "PluginProcessor.h"

#include "DesktopPlatform.h"
#include "TrackerImpl.h"
#include "TrackerAudioCallback.h"

#include <filesystem>

namespace
{
struct TrackerRuntime
{
    TrackerRuntime()
    {
        auto sampleFolder = juce::File::getSpecialLocation(
            juce::File::userApplicationDataDirectory).getChildFile("DRAMA1/Samples");
        sampleFolder.createDirectory();
        platform = std::make_unique<DesktopPlatform>(
            std::filesystem::path(sampleFolder.getFullPathName().toStdString()));
        tracker = TrackerImpl::getInstance();
        tracker->initDesktop(platform.get());
        tracker->update();
    }

    std::unique_ptr<DesktopPlatform> platform;
    TrackerImpl* tracker = nullptr;
};

TrackerRuntime& getRuntime()
{
    static TrackerRuntime runtime;
    return runtime;
}
}

DRAMA1AudioProcessor::DRAMA1AudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
}

void DRAMA1AudioProcessor::prepareToPlay(double sampleRate, int)
{
    auto& runtime = getRuntime();
    runtimeReady_ = runtime.tracker != nullptr;
    bridge_.prepare(drama1::desktop::FixedBlockAudioBridge::kDefaultEngineSampleRate,
                    sampleRate);
}

void DRAMA1AudioProcessor::releaseResources()
{
    bridge_.reset();
}

void DRAMA1AudioProcessor::renderFirmwareBlock(void* context,
                                               std::int16_t* left,
                                               std::int16_t* right,
                                               int count)
{
    drama1::renderTrackerFirmwareBlock(context, left, right, count);
}

void DRAMA1AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                        juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    auto* left = buffer.getWritePointer(0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : left;

    if (!runtimeReady_)
    {
        buffer.clear();
        return;
    }

    auto& runtime = getRuntime();
    bridge_.process(left, right, static_cast<std::size_t>(buffer.getNumSamples()),
                    &DRAMA1AudioProcessor::renderFirmwareBlock, runtime.tracker);

    for (int channel = 2; channel < buffer.getNumChannels(); ++channel)
        buffer.clear(channel, 0, buffer.getNumSamples());
}

juce::AudioProcessorEditor* DRAMA1AudioProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DRAMA1AudioProcessor();
}
