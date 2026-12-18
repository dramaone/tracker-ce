#include "Platform.h"
#include "Profiler.h"
#include "TrackerImpl.h"
#include "mtWavetableEnvelopes.h"
#ifndef PLATFORM_DESKTOP
#include "core/interface.h"
#endif
#include "elapsedMillis.h"
#include "fileManager.h"
#include "mtAudioEngine.h"
#ifndef PLATFORM_DESKTOP
#include "mtAudioExport.h"
#endif
#include "mtConfig.h"
#include "mtHardware.h"
#include "mtMidi.h"
#ifndef PLATFORM_DESKTOP
#include "mtPadsBacklight.h"
#endif
#include "mtSequencer.h"
#ifndef PLATFORM_DESKTOP
#include "mtSleep.h"
#endif
#include "mtSliceDetector.h"

#ifndef PLATFORM_DESKTOP
#include <cr_section_macros.h>
#endif

//-----------------------------------  EXTERNAL RAM CONFIGURATION --------------------------------
// clang-format off
#ifdef PLATFORM_DESKTOP
int16_t externalRamSampleMemory[SAMPLE_MEMORY_SIZE / 2];
int16_t externalRamDelayBuff[DELAY_MEMORY_SIZE / 2];
uint16_t externalRamReverbBuff[REVERB_MEMORY_SIZE / 2];
uint8_t externalRamScratchBuff[SHARED_SCRATCH_MEMORY_SIZE];
#else
__attribute__((section(".sample_memory"), used)) int16_t externalRamSampleMemory[SAMPLE_MEMORY_SIZE / 2];
__attribute__((section(".delay_memory"), used)) int16_t externalRamDelayBuff[DELAY_MEMORY_SIZE / 2];
__attribute__((section(".reverb_memory"), used)) uint16_t externalRamReverbBuff[REVERB_MEMORY_SIZE / 2];
__attribute__((section(".scratch_memory"), aligned(32), used)) uint8_t externalRamScratchBuff[SHARED_SCRATCH_MEMORY_SIZE];
#endif

// clang-format on
int16_t* externalRamEffectsBuff = externalRamSampleMemory + (EDIT_BUFF_OFFSET / 2);
int16_t* externalRamSampleMemoryBegin = externalRamSampleMemory;

//--------------------------------------------------------------------------------------------------------------
static TrackerImpl instance;

#ifndef PLATFORM_DESKTOP
extern void onPowerButtonChange(int value);
#endif
#ifdef PLATFORM_DESKTOP
void onSDCardSlotChange(bool) {}
#else
extern void onSDCardSlotChange(bool state);
#endif

#ifndef PLATFORM_DESKTOP
void startDisplay(Platform* platform)
{
    [[maybe_unused]] bool powerButtonState = platform->getPowerButtonState();

    display.begin(platform->getDisplayDriver(), platform->getTimer());
#ifdef PLATFORM_IMX
    // delay to hide white screen before driver initialize the screen
    platform->getTimer()->delay(200);
#endif

#ifdef TRACKER_MINI
    // only in release build mode (always start device immediately in debug mode)
#if !defined(DEBUG) && !defined(FORCED_AUTOSTART)
    if (platform->readForceStartUp() == false &&
        (!powerButtonState || platform->getBattery()->isEmpty()))
    {
        Battery* battery = platform->getBattery();
        display.showBatteryScreen(
          battery->isEmpty(), battery->getCharging(), battery->getLevel(), battery->getVoltage());
        platform->getTimer()->delay(100);
        display.turnOn();
        display.showBatteryScreen(
          battery->isEmpty(), battery->getCharging(), battery->getLevel(), battery->getVoltage());
        platform->getTimer()->delay(2000);
        platform->setPowerMode(false);
    }
#endif
#endif

    display.turnOn();
}

#else
void startDisplay(Platform*) {}
#endif

Tracker* Tracker::getInstance()
{
    return &instance;
}

TrackerImpl* TrackerImpl::getInstance()
{
    return &instance;
}

Platform* TrackerImpl::getPlatform()
{
    return platform;
}

#ifdef FEATURE_SYNTH
Synth& TrackerImpl::getSynth()
{
    return synth;
}
#endif

const char* Tracker::getVersion()
{
    return "1.0";
}

void TrackerImpl::init(Platform* platform)
{
    initInternal(platform, false);
}

void TrackerImpl::initDesktop(Platform* platform)
{
    initInternal(platform, true);
}

void TrackerImpl::initInternal(Platform* platform, bool desktopMode)
{
    this->platform = platform;
    this->desktopMode = desktopMode;

    initWavetableEnvelopes();

    Timer* timer = getPlatform()->getTimer();
    elapsedMicros::init(timer);
    elapsedMillis::init(timer);
    elapsedMicrosAudio::init(timer);
    elapsedMillisAudio::init(timer);
#ifdef PLATFORM_IMX
    AudioStream::setUsbAudio(platform->getUsbAudio());
#endif

    midiInit(platform->getUartMidi(), platform->getUsbMidi());

#ifndef PLATFORM_DESKTOP
    if (!desktopMode)
    {
        platform->setPowerButtonCallback(onPowerButtonChange);
    }
#endif
    platform->getFileSystem()->setMountEventCallback(onSDCardSlotChange);

#ifdef FEATURE_SYNTH
    synth.init(platform, [this]() { return sequencer.getCurrentTempo(); });

    engine.init(platform, &synth);
#else
    engine.init(platform, nullptr);
#endif
    sequencer.init();
    sequencer.setCrcCalculator(platform->getCrcCalculator());
#ifndef PLATFORM_DESKTOP
    if (!desktopMode)
    {
        padsBacklight.init(500, platform->getLeds());
        exporter.init(platform->getFileSystem());
    }
#endif
    Profiler::getInstance()->init();
    newFileManager.setCrcCalculator(platform->getCrcCalculator());

    initConfig(platform);
    // The firmware display/control interface is device-only. The VST3 supplies
    // its own editor and must not initialise the physical Polyend UI.
#ifndef PLATFORM_DESKTOP
    if (!desktopMode)
    {
#ifdef FEATURE_SYNTH
        mtInterface.begin(platform, &synth);
#else
        mtInterface.begin(platform, nullptr);
#endif
    }
#endif

    bool stereoSampleMode = false;
#ifdef PLATFORM_IMX
    stereoSampleMode = true;
#endif

#ifdef FEATURE_SYNTH
    newFileManager.init(platform->getFileSystem(), &synth, stereoSampleMode);
#else
    newFileManager.init(platform->getFileSystem(), nullptr, stereoSampleMode);
#endif

#ifndef PLATFORM_DESKTOP
    if (!desktopMode)
    {
        interfaceGlobals.devMode = platform->getFileSystem()->exists("/.develop");
    }
#endif

#if defined(PLATFORM_IMX) && defined(ENABLE_DEV_CONSOLE)
    if (interfaceGlobals.devMode)
    {
        // The serial port carries the log and the development console.
        Usb* usb = platform->getUsb();
        usb->setClassState(Usb::ClassType::kSerial, true);
        usb->reset();
    }
#endif
}

void TrackerImpl::update()
{
#ifdef PLATFORM_DESKTOP
    // The VST3 editor replaces the physical display/control loop. Keep the
    // original sample-stream, file-manager and sequencer services alive.
    engine.updateSdStream();
    sliceDetector.update();
    newFileManager.update();
    // Sequencer timing and playback are advanced by the audio callback;
    // the embedded sequencer update also drives the physical UI.
#else
    if (desktopMode)
    {
        engine.updateSdStream();
        sliceDetector.update();
        newFileManager.update();
        sequencer.update();
        return;
    }

    if (lowPower.getLowPowerState() == shutdownStateSleep)
    {
        return;
    }

    engine.updateSdStream();
    display.update();
    engine.updateSdStream();
    padsBacklight.update();
    exporter.update();
    sliceDetector.update();
    newFileManager.update();
    mtInterface.update();
    engine.updateSdStream();
    sequencer.update();
#endif
}

void TrackerImpl::updateAudioBuffers(void* left, void* right, int length)
{
    if (AudioStream::renderMode)
    {
        return;
    }
    if (platform != nullptr)
    {
        midiSetAudioBlockStartUs(platform->getTimer()->micros());
    }
    Profiler::getInstance()->startMeasuringAudio();
    midiUpdate();

    // Exact hardware I2S sample rate:
    // - IMX (Tracker+ and Tracker Mini): PLL4 = 24 MHz * (37 + 15168/24000) / 2 / 4 / 10 / 256 = 44100.0 Hz
    // - MK66 (Original Tracker): F_CPU = 180 MHz * 16 / 255 / 256 = 44117.6470588 Hz
#ifdef PLATFORM_IMX
    static constexpr float kAudioSampleRate = 44100.0f;
#else
    static constexpr float kAudioSampleRate = 44117.6470588f;
#endif

    float updateIntervalSeconds = length / kAudioSampleRate;
    sequencer.tick(updateIntervalSeconds);

    engine.update();

    engine.updateAudioBuffers(left, right, length);
    Profiler::getInstance()->stopMeasuringAudio();
}

void TrackerImpl::updateInputAudioBuffers(void* dataI2s, void* dataUsb, int length)
{
    engine.updateInputAudioBuffers(dataI2s, dataUsb, length);
}

void (*TrackerImpl::getStartDisplayFunc())(Platform*)
{
#ifdef PLATFORM_DESKTOP
    return nullptr;
#else
    return startDisplay;
#endif
}
