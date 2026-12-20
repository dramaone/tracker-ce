#pragma once

#include "FixedBlockAudioBridge.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>
#include <array>
#include <atomic>

class DRAMA1AudioProcessor final : public juce::AudioProcessor
{
public:
    DRAMA1AudioProcessor();
    ~DRAMA1AudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "DRAMA1 Tracker"; }
    bool acceptsMidi() const override { return false; }
    bool enqueueNoteEdit(uint8_t track, uint8_t step, int8_t note) noexcept;
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}

private:
    static void renderFirmwareBlock(void*, std::int16_t*, std::int16_t*, int);
    drama1::desktop::FixedBlockAudioBridge bridge_;
    bool runtimeReady_ = false;
    struct PatternEditCommand { uint8_t track; uint8_t step; int8_t note; };
    static constexpr uint32_t kEditQueueSize = 64;
    std::array<PatternEditCommand, kEditQueueSize> editQueue_{};
    std::atomic<uint32_t> editWrite_{0}, editRead_{0};
    void applyPendingPatternEdits() noexcept;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DRAMA1AudioProcessor)
};
