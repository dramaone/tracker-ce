# DRAMA1 VST3 porting map

Baseline: `drama1-oct-v21` (commit `c8bcf5f8e3c2ca8a34dbcc220359bf188cfde23d`).

Target: Windows x64 VST3 for Ableton Live. Retain the DRAMA1 pattern editor, sample instruments, sample editor, playback modes and tracker effects. Do not port the song/block arrangement workflow; Ableton provides the song arrangement.

## Existing firmware components to preserve

- Pattern data and playback: `core/source/mtSequencer.h`, `core/source/mtSequencer.cpp`, `core/source/mtSequencer_patternEdit.cpp`.
- Pattern editor behaviour: `core/interface/patternEditor/`.
- Sample instrument model: `strInstrument` in `core/source/mtStructs.h`.
- Sample editor and waveform UI logic: `core/interface/sampleEditor/`.
- Destructive sample processing: `core/effector/mtSampleEditorEngine.*` and the `core/effector/mtEffect*.cpp` implementations.
- Sample playback: `core/libs/Audio/play_memory.*` (`AudioPlayMemory`), including pitch, loop points, reverse, slices, granular playback and envelopes.
- Voice routing and tracker effects: `core/AudioEngine/AudioVoice.*`, `core/AudioEngine/mtAudioSequencer.cpp`, `core/AudioEngine/MixerAndFxs.*`.

## Hardware boundary identified

The firmware entry point is `TrackerImpl` in `core/source/Tracker.cpp`. It is initialised with a `Platform` implementation and expects hardware services for display, controls, timer, filesystem, MIDI and audio codec. `TrackerImpl::init()` currently initialises all of these together: `engine.init()` dereferences the codec and timer, the file/stream managers require a filesystem, and `mtInterface.begin()` initialises the device UI. A desktop host therefore cannot safely call the existing full `init()` until device UI startup is separated and desktop implementations are supplied for the services the audio/sample core actually needs.

The firmware audio graph is its own block scheduler:
- `AudioStream` owns the audio block pool, graph connections and `update_all()`.
- `audioEngine::updateAudioBuffers()` supplies output buffers and calls `AudioStream::update_all()`.
- `AudioPlayMemory` is a firmware-specific `AudioStream` node and contains the sample playback behaviour we want to retain.
- The current audio graph uses 128-sample blocks at approximately 44.1176 kHz on the original Tracker target.
- `TrackerImpl::updateAudioBuffers()` is the correct top-level render entry point: it advances `sequencer.tick()`, updates MIDI timing, calls `engine.update()`, then renders the graph. The desktop adapter must call this rather than calling the audio engine alone.

## Port strategy

1. Keep the existing pattern model, sequencer tick logic, instrument structures, sample DSP and effect implementations wherever they can compile unchanged.
2. Add a Windows host boundary for timer, filesystem/sample storage, MIDI input and audio buffers.
3. Drive the existing tracker render entry point from the VST3 process callback, adapting host block sizes to the firmware's 128-sample graph blocks. Do not call host APIs or perform file I/O on the real-time audio thread.
4. Replace the device display/control rendering with a resizable desktop UI. Reuse firmware pattern/sample semantics and actions; do not attempt to emulate the physical display driver.
5. Disable or omit song/block arrangement UI and routing while retaining the main pattern editor and pattern playback.
6. Split `TrackerImpl::init()` into shared tracker/audio initialisation and device-only UI/power initialisation. Keep the firmware path unchanged; the desktop path must skip the physical display and hardware-control startup.
7. Supply desktop implementations for the codec-facing controls, timer, filesystem/sample streaming, CRC and MIDI interfaces used by the shared core. The current `Platform` interface is intentionally hardware-wide, so these implementations must be explicit rather than returning unsafe null pointers.
8. Verify sample playback, note-offs, pitch, start/end/loop points, slices, reverse, granular mode, envelopes and tracker effects against the firmware before adding convenience features.

## Build status

The fixed-block host bridge exists, and `audio/TrackerAudioCallback.h` now routes each 128-sample engine block into the original `Tracker::updateAudioBuffers()` interface. The bridge avoids requesting an extra engine block when the source position lands exactly on an integer sample frame. Standalone tests cover sub-block host callbacks, 44.1/48 kHz conversion continuity, silence on a missing callback, and the firmware callback adapter. A local isolated CMake/GCC harness exercising the bridge algorithm passed (1/1 CTest tests). The repository's full desktop target and callback-adapter test have not yet been built in CI; this local check does not compile the full firmware core, prove Windows compatibility, or constitute a VST3 build. The repository's existing top-level `Makefile` selects the ARM embedded toolchain. The desktop project still needs the portable platform/audio layer, core source integration and JUCE/VST3 wrapper.
