#include "PluginProcessor.h"

#include "DesktopPlatform.h"
#include "TrackerImpl.h"
#include "TrackerAudioCallback.h"
#include "mtSequencer.h"
#include "display.h"
#include "trackerControl.h"
#include "DesktopDisplayRenderer.h"

extern Sequencer sequencer;

#include <filesystem>
#include <array>
#include <cstring>
#include <cstdio>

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
        // Initialise the original firmware display stack against the desktop
        // FT81x backend. This loads the bundled fonts/bitmaps and emits the
        // firmware's own startup display list.
        display.begin(platform->getDisplayDriver(), platform->getTimer());
        initialiseOriginalPatternControl();
    }

    void initialiseOriginalPatternControl()
    {
        patternModel.init();
        auto* source = sequencer.getPatternToUI();
        patternModel.patternLength = source != nullptr
            ? static_cast<int16_t>(source->track[0].length + 1u) : 64;
        patternModel.actualStep = 0;
        patternModel.actualTrack = 0;
        patternModel.middleVisibleStep = 0;
        patternModel.firstVisibleTrack = 0;
        patternModel.stepDevider = 4;
        patternModel.showPlayhead = false;
        patternModel.selectState = 1;
        patternModel.showTrackNames = false;

        if (source != nullptr)
        {
            static constexpr const char* noteNames[12] = {
                "C-", "C#", "D-", "D#", "E-", "F-",
                "F#", "G-", "G#", "A-", "A#", "B-"
            };
            const int length = juce::jmax(1, static_cast<int>(patternModel.patternLength));
            for (int track = 0; track < 16; ++track)
            {
                for (int row = 0; row < 15; ++row)
                {
                    int step = (patternModel.actualStep - 6 + row) % length;
                    if (step < 0) step += length;
                    const auto& src = source->track[track].step[step];
                    auto& dst = patternModel.track[track].row[row];
                    if (src.note >= 0 && src.note < 128)
                        std::snprintf(dst.note, sizeof(dst.note), "%s%d",
                                      noteNames[src.note % 12], static_cast<int>(src.note / 12));
                    else
                        std::snprintf(dst.note, sizeof(dst.note), "---");
                    if (src.instrument != 0)
                        std::snprintf(dst.instr, sizeof(dst.instr), "%02X", static_cast<unsigned>(src.instrument));
                    else
                        std::snprintf(dst.instr, sizeof(dst.instr), "---");
                    for (int fx = 0; fx < 2; ++fx)
                    {
                        if (src.fx[fx].type != 0)
                            std::snprintf(dst.fx[fx], sizeof(dst.fx[fx]), "%02X%02X",
                                          static_cast<unsigned>(src.fx[fx].type),
                                          static_cast<unsigned>(src.fx[fx].value));
                        else
                            std::snprintf(dst.fx[fx], sizeof(dst.fx[fx]), "----");
                    }
                }
            }
        }

        strControlProperties properties{};
        properties.x = 0;
        properties.y = 0;
        properties.w = 800;
        properties.h = 423;
        properties.style = 0;
        properties.value = 15; // notes, instrument and both effect columns
        properties.colors = display.getTheme().patternTrackerColors;
        properties.data = &patternModel;
        patternControl = display.createControl<cTracker>(&properties);
        display.setControlShow(patternControl);
        display.refreshControl(patternControl);
        display.synchronizeRefresh();
        display.processDisplayUpdateImmediate();
    }

    void paintFirmwareDisplay(juce::Graphics& g, juce::Rectangle<float> bounds)
    {
        if (!platform)
            return;
        const auto list = platform->displayDriver().copyDisplayList();
        const auto ramG = platform->displayDriver().copyRamG(0u,
            static_cast<uint32_t>(DesktopDisplayDriver::kRamGSize));
        const auto& pixels = displayRenderer.render(list, ramG);
        juce::Image frame(juce::Image::ARGB, DesktopDisplayRenderer::kWidth,
                          DesktopDisplayRenderer::kHeight, true);
        juce::Image::BitmapData bitmap(frame, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < static_cast<int>(DesktopDisplayRenderer::kHeight); ++y)
            std::memcpy(bitmap.data + y * bitmap.lineStride,
                        pixels.data() + static_cast<size_t>(y) * DesktopDisplayRenderer::kWidth,
                        DesktopDisplayRenderer::kWidth * sizeof(uint32_t));
        g.fillAll(juce::Colours::black);
        g.drawImage(frame, bounds);
    }

    std::unique_ptr<DesktopPlatform> platform;
    TrackerImpl* tracker = nullptr;
    DesktopDisplayRenderer displayRenderer;
    strTrackerPattern patternModel{};
    hControl patternControl = -1;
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

bool DRAMA1AudioProcessor::enqueueNoteEdit(uint8_t track, uint8_t step, int8_t note) noexcept
{
    if (track >= Sequencer::TRACKS || step > Sequencer::MAXSTEP || note < 0 || note > 127)
        return false;
    const auto write = editWrite_.load(std::memory_order_relaxed);
    const auto next = (write + 1u) % kEditQueueSize;
    if (next == editRead_.load(std::memory_order_acquire))
        return false;
    editQueue_[write] = { track, step, note };
    editWrite_.store(next, std::memory_order_release);
    return true;
}

void DRAMA1AudioProcessor::applyPendingPatternEdits() noexcept
{
    auto read = editRead_.load(std::memory_order_relaxed);
    const auto write = editWrite_.load(std::memory_order_acquire);
    if (sequencer.getActualPattern() == nullptr)
        return;
    while (read != write)
    {
        const auto command = editQueue_[read];
        sequencer.setSelection(command.step, command.track, command.step, command.track);
        sequencer.setSelectionNote(command.note);
        read = (read + 1u) % kEditQueueSize;
    }
    editRead_.store(read, std::memory_order_release);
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

    applyPendingPatternEdits();
    auto& runtime = getRuntime();
    bridge_.process(left, right, static_cast<std::size_t>(buffer.getNumSamples()),
                    &DRAMA1AudioProcessor::renderFirmwareBlock, runtime.tracker);

    for (int channel = 2; channel < buffer.getNumChannels(); ++channel)
        buffer.clear(channel, 0, buffer.getNumSamples());
}

namespace
{
class DRAMA1Editor final : public juce::AudioProcessorEditor, private juce::KeyListener
{
public:
    explicit DRAMA1Editor(DRAMA1AudioProcessor& processor)
        : juce::AudioProcessorEditor(processor), processor_(processor)
    {
        setSize(800, 480);
        setResizable(true, true);
        setResizeLimits(640, 384, 1600, 960);
    }

    void paint(juce::Graphics& g) override
    {
        getRuntime().paintFirmwareDisplay(g, getLocalBounds().toFloat());
        return;
        const auto bounds = getLocalBounds().toFloat();
        g.fillAll(juce::Colour(0xff20292d));
        g.setColour(juce::Colour(0xff29363b));
        g.fillRect(0, 0, getWidth(), 54);
        g.setColour(juce::Colour(0xffd8e0df));
        g.setFont(juce::Font(22.0f, juce::Font::bold));
        g.drawText("DRAMA1", 22, 9, 130, 30, juce::Justification::left);
        g.setFont(juce::Font(12.0f));
        g.setColour(juce::Colour(0xff8fa3a6));
        g.drawText("TRACKER  /  PATTERN WORKSTATION", 24, 34, 280, 15,
                   juce::Justification::left);

        drawTab(g, 330, "PATTERN", true);
        drawTab(g, 430, "INSTRUMENT", false);
        drawTab(g, 550, "SAMPLE", false);
        drawTab(g, 640, "EFFECTS", false);

        g.setColour(juce::Colour(0xff354449));
        g.fillRoundedRectangle(18.0f, 68.0f, getWidth() - 36.0f, 38.0f, 5.0f);
        g.setColour(juce::Colour(0xffe1e8e6));
        g.setFont(juce::Font(14.0f, juce::Font::bold));
        g.drawText("PATTERN 01", 32, 77, 120, 20, juce::Justification::left);
        g.setColour(juce::Colour(0xff91a5a8));
        g.setFont(juce::Font(12.0f));
        g.drawText("BPM  120       SPEED  06       LENGTH  64", 170, 78,
                   360, 18, juce::Justification::left);
        g.drawText("HOST SYNC", getWidth() - 130, 78, 95, 18,
                   juce::Justification::right);

        drawPatternGrid(g);
        drawBottomPanel(g);
    }

    void resized() override {}

    void mouseDown(const juce::MouseEvent& event) override
    {
        const int left = 18, top = 122, labelWidth = 68, rowHeight = 43;
        const int stepWidth = (getWidth() - left * 2 - labelWidth) / 16;
        const int x = event.x - left - labelWidth;
        const int y = event.y - top - rowHeight;
        if (x < 0 || y < 0 || x >= stepWidth * 16 || y >= rowHeight * 8)
            return;
        selectedStep_ = juce::jlimit(0, 15, x / stepWidth);
        selectedTrack_ = juce::jlimit(0, 7, y / rowHeight);
        grabKeyboardFocus();
        repaint();
    }

    bool keyPressed(const juce::KeyPress& key, juce::Component*) override
    {
        const auto character = juce::CharacterFunctions::toLowerCase(key.getTextCharacter());
        const juce::String layout("q2w3er5t6y7u");
        const int semitone = layout.indexOfChar(character);
        if (semitone < 0)
            return false;
        return processor_.enqueueNoteEdit(static_cast<uint8_t>(selectedTrack_),
                                          static_cast<uint8_t>(selectedStep_),
                                          static_cast<int8_t>(60 + semitone));
    }

private:
    DRAMA1AudioProcessor& processor_;
    int selectedTrack_ = 0;
    int selectedStep_ = 0;

    static void drawTab(juce::Graphics& g, int x, const juce::String& name, bool selected)
    {
        const auto colour = selected ? juce::Colour(0xffd5a43b) : juce::Colour(0xff8fa3a6);
        g.setColour(colour);
        g.setFont(juce::Font(12.0f, juce::Font::bold));
        g.drawText(name, x, 18, 110, 22, juce::Justification::centred);
        if (selected)
            g.fillRoundedRectangle((float)x + 12.0f, 43.0f, 86.0f, 3.0f, 1.5f);
    }

    void drawPatternGrid(juce::Graphics& g)
    {
        const int left = 18, top = 122, labelWidth = 68, rowHeight = 43;
        const int gridWidth = getWidth() - left * 2;
        const int stepWidth = (gridWidth - labelWidth) / 16;
        const int rows = 8;
        g.setColour(juce::Colour(0xff182125));
        g.fillRoundedRectangle((float)left, (float)top, (float)gridWidth,
                               (float)(rowHeight * (rows + 1)), 5.0f);

        g.setFont(juce::Font(10.0f, juce::Font::bold));
        for (int step = 0; step < 16; ++step)
        {
            const int x = left + labelWidth + step * stepWidth;
            g.setColour(step % 4 == 0 ? juce::Colour(0xff52666a) : juce::Colour(0xff344449));
            g.drawVerticalLine(x, (float)top, (float)(top + rowHeight * (rows + 1)));
            g.setColour(juce::Colour(0xff9aabad));
            g.drawText(juce::String(step + 1).paddedLeft('0', 2), x, top + 7,
                       stepWidth, 18, juce::Justification::centred);
        }

        const int selectedX = left + labelWidth + selectedStep_ * stepWidth;
        const int selectedY = top + rowHeight * (selectedTrack_ + 1);
        g.setColour(juce::Colour(0xfff2d27a));
        g.drawRoundedRectangle((float)selectedX + 1.0f, (float)selectedY + 2.0f,
                                (float)stepWidth - 2.0f, (float)rowHeight - 4.0f, 3.0f, 2.0f);

        const std::array<juce::String, 8> tracks =
            { "KICK", "SNARE", "HAT", "PERC", "BASS", "CHORD", "LEAD", "FX" };
        const std::array<juce::String, 8> notes =
            { "C-3", "---", "F#2", "---", "C-2", "G-3", "---", "A-4" };
        for (int row = 0; row < rows; ++row)
        {
            const int y = top + rowHeight * (row + 1);
            g.setColour(row % 2 == 0 ? juce::Colour(0xff263338) : juce::Colour(0xff222e32));
            g.fillRect(left + 1, y, gridWidth - 2, rowHeight);
            g.setColour(juce::Colour(0xffd2dcda));
            g.setFont(juce::Font(11.0f, juce::Font::bold));
            g.drawText(tracks[(size_t)row], left + 10, y + 12, labelWidth - 14,
                       18, juce::Justification::left);
            g.setColour(juce::Colour(0xff52666a));
            g.drawHorizontalLine(y, (float)left, (float)(left + gridWidth));
            auto* pattern = sequencer.getActualPattern();
            if (pattern != nullptr)
            {
                auto& track = pattern->track[row];
                for (int step = 0; step < 16; ++step)
                {
                    auto& event = track.step[step];
                    if (event.note < 0 && !event.hasAnyFx())
                        continue;

                    const int noteX = left + labelWidth + step * stepWidth;
                    g.setColour(juce::Colour(0xffd5a43b));
                    g.fillRoundedRectangle((float)noteX + 2.0f, (float)y + 5.0f,
                                           (float)stepWidth - 4.0f, 32.0f, 3.0f);
                    g.setColour(juce::Colour(0xff20292d));
                    g.setFont(juce::Font(10.0f, juce::Font::bold));
                    juce::String cell = event.note >= 0
                        ? juce::String(event.note)
                        : juce::String("FX");
                    g.drawText(cell, noteX, y + 12, stepWidth,
                               16, juce::Justification::centred);
                }
            }
        }
    }

    void drawBottomPanel(juce::Graphics& g)
    {
        const int y = getHeight() - 105;
        g.setColour(juce::Colour(0xff29363b));
        g.fillRoundedRectangle(18.0f, (float)y, (float)getWidth() - 36.0f, 86.0f, 5.0f);
        g.setColour(juce::Colour(0xffd5a43b));
        g.setFont(juce::Font(12.0f, juce::Font::bold));
        g.drawText("SELECTED TRACK  01  /  KICK", 32, y + 12, 250, 18,
                   juce::Justification::left);
        g.setColour(juce::Colour(0xffb2c0bf));
        g.setFont(juce::Font(11.0f));
        g.drawText("INSTRUMENT:  --     VOLUME:  100     PAN:  C     SAMPLE:  --",
                   32, y + 42, getWidth() - 64, 18, juce::Justification::left);
    }
};
}

juce::AudioProcessorEditor* DRAMA1AudioProcessor::createEditor()
{
    return new DRAMA1Editor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DRAMA1AudioProcessor();
}
