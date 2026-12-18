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

The fixed-block host bridge exists, and `audio/TrackerAudioCallback.h` now routes each 128-sample engine block into the original `Tracker::updateAudioBuffers()` interface. The bridge avoids requesting an extra engine block when the source position lands exactly on an integer sample frame. Standalone tests cover sub-block host callbacks, 44.1/48 kHz conversion continuity, silence on a missing callback, and the firmware callback adapter. A local isolated CMake/GCC harness exercising the bridge algorithm passed (1/1 CTest tests). The repository's desktop bridge and callback-adapter target has now passed GitHub Actions on both `windows-latest` and `ubuntu-latest` (run `50130271671`, commit `0e2124e95fe5b6389e6b912ee778a3500864a0f4`). This verifies the bridge and adapter test target only; it does not compile the full firmware core or constitute a VST3 build. The repository's existing `core/makefile` builds every `.cpp` under `source/`, `libs/`, `interface/`, `effector/`, `FileManager/`, `Exporter/`, `AudioEngine/` and `synth/`, with ARM-only compiler flags and device defines. A desktop CMake target must select and adapt that source closure rather than simply adding a few tracker files. The desktop project still needs the portable platform/audio layer, full core source integration and JUCE/VST3 wrapper.


## Desktop initialisation audit (17 December 2026)

The current firmware startup sequence has been inspected directly in `core/source/Tracker.cpp` and `core/AudioEngine/mtAudioEngine.cpp`.

- `TrackerImpl::init()` is not a safe desktop entry point as-is. It initialises elapsed-time services, MIDI, power and filesystem callbacks, audio engine, LEDs, exporter, configuration, the physical `mtInterface` UI, and the file manager in one routine.
- `audioEngine::init()` immediately stores platform codec/radio/USB pointers, initialises each of the eight `playerEngine` voices with the platform timer, calls codec volume and hardware-processor methods, configures input, then initialises `SdStream` and `VoiceStreamManager` against the filesystem. Passing null codec or timer objects is not safe.
- `TrackerImpl::updateAudioBuffers()` uses `platform->getTimer()->micros()` when a platform exists, then runs MIDI update, `sequencer.tick()`, `engine.update()` and the firmware audio graph. A desktop implementation must provide a valid monotonic timer and MIDI services or deliberately separate those dependencies while retaining the tick/render sequence.
- `audioEngine::update()` calls recorder and player updates and reads sequencer tempo; `updateSdStream()` services both SD streaming and streamed-voice management. Sample playback from RAM and sample streaming from disk therefore need a real desktop filesystem/streaming implementation, not a dummy null filesystem.
- The existing `Platform` contract in `core/include/Platform.h` covers many device-only services (battery, buttons, pads, LEDs, encoder, display, radio, USB, codec, MIDI, timer, filesystem and CRC). The desktop host should implement explicit services for the shared core and isolate device-only UI/power calls behind a separate initialisation path. Avoid a blanket null-object implementation until every dereference is audited.

### Build-source implications

The existing `core/makefile` gathers the complete firmware source tree by directory and applies Cortex-M compiler flags, `-ffreestanding`, `-fno-rtti` and `-fno-exceptions`. The desktop build must use a curated source list and desktop-safe compile options, while keeping the original firmware source files as the source of truth. Hardware-only modules and platform implementations need to be excluded or adapted based on dependency analysis, not by replacing tracker/sample functionality.


## First desktop startup seam implemented

`TrackerImpl::initDesktop(Platform*)` now shares the firmware initialisation path but skips embedded-only power-button registration, LED backlight startup, firmware exporter startup, the physical `mtInterface` editor, and the device display/control update loop. Its background `update()` path continues to service the original engine's sample streams, slice detector, file manager and sequencer. The normal embedded `init()` path remains the default and selects the original device behaviour.

`midiInit()` now tolerates absent UART/USB MIDI ports, which allows the desktop host to supply MIDI separately without inventing fake hardware MIDI devices.

### Desktop service requirements remain

`initDesktop()` is an initialisation seam, not yet a complete standalone desktop runtime. The supplied `Platform` must still provide valid timer, filesystem, CRC, configuration manager, and codec services: the existing audio engine dereferences the codec during startup and initialises sample streaming against the filesystem. Null codec/timer/filesystem pointers are not supported. The firmware audio graph and full source set have not yet been compiled in the desktop target.


### Platform adapter dependency audit (17 December 2026)

The platform interface has now been checked against the engine's direct service calls. The minimum desktop service set is more specific than a general list of hardware interfaces:

- **Timer:** required by elapsed-time helpers, all eight instrument players, MIDI block timing and the audio callback. Implement monotonic millisecond/microsecond readings; do not use a timer that calls back synchronously for scheduled MIDI clock events.
- **Codec:** `audioEngine::init()` calls `setMasterVolume()` and `enableHardwareProcessor()`; `setInputConfigOutsideRecorderInterfaceModule()` also calls `setInputType()` and `setLineInLevel()`. Runtime volume changes call `setMasterVolume()`. A desktop codec adapter can safely make these hardware-only controls no-ops, but the actual tracker DSP must remain in the firmware audio graph. `mtMasterEnhancer` forwards the codec pointer into its hardware bass/surround/EQ controls, so this path also needs a valid adapter or a carefully separated desktop bypass.
- **Radio:** on builds without `TRACKER_MINI`, engine input setup calls `radio->enableLineInput(false)`. Supply a valid no-op radio object or make this device-only call conditional for desktop.
- **USB:** `audioEngine::update()` checks `usb->isAttached()` when USB audio routing is selected. Supply a valid USB service object even if the desktop implementation always reports detached.
- **Configuration:** the interface is small (`readData(address, data, size)` and `writeData(address, data, size)`). A desktop implementation should persist the same firmware config bytes in the plugin's state/config storage, rather than returning arbitrary uninitialised data.
- **CRC:** provide the firmware-compatible 32-bit CRC implementation; the sequencer and file manager use it for validation.
- **Filesystem and sample streaming:** the firmware `FileSystem` interface is much larger than basic file open/read/write. The existing `VoiceStreamManager` has a synchronous fallback when `enableFastSeek()` returns false. The desktop adapter deliberately selects that fallback, implements host file open/seek/read/write and the firmware-facing directory/instrument list operations, and reports sector-based asynchronous reads as unsupported. This preserves the original voice ring-buffer and sample-streaming logic for initial correctness testing; synchronous disk reads are not yet real-time safe.

The desktop service layer and initial host-file adapter have now been added. The next implementation slice is to compile the actual firmware source closure and resolve the remaining embedded dependencies before attempting the first full-core build. This is still porting the existing firmware engine; it is not a replacement sampler or a newly written tracker.


### Streamed-sample desktop fallback verified (17 December 2026)

A useful firmware fallback is already present in `VoiceStreamManager`, so the first desktop filesystem does **not** need to emulate SD-card DMA/ADMA2 or sector mapping:

- During stream registration, `VoiceStreamManager` calls `enableFastSeek()` and stores its boolean result in `sampleMemory[instrIdx].hasValidClmt`.
- The voice scheduler checks that flag. If it is false, it calls the existing `fillJobSynchronously()` path instead of attempting the asynchronous sector-read path.
- `fillJobSynchronously()` uses `readInstrumentFramesBlocking()` to populate the existing voice ring/loop-wrap buffers. That ultimately uses the ordinary `FileSystem` open/seek/read calls.
- Therefore the desktop filesystem can deliberately return `false` from `enableFastSeek()` and implement the regular file operations correctly. It must also ensure `readFile()` returns the actual byte count (including short reads) and that seeking works for the WAV/sample offsets the firmware supplies.
- This preserves the firmware's streamed playback and ring-buffer logic, although synchronous disk reads can cause audio-thread stalls. It is a correctness-first bring-up path, not the final real-time-safe streaming implementation. Once sample playback is verified, asynchronous background prefetch can be added without changing the tracker/sample model.

This materially narrows the first `DesktopFileSystem` implementation: ordinary host file handles and directory enumeration are required; raw sector translation, cluster mapping and DMA staging are not required for the initial fallback. The existing asynchronous methods can report unsupported/no transfer while `enableFastSeek()` consistently returns false. Never report fast-seek success unless the corresponding LBA translation and sector-read implementation is genuinely valid.


### Desktop service and filesystem adapters added (17 December 2026)

The branch now contains:

- `DesktopFileSystem`: host filesystem implementation of the firmware `FileSystem` interface, including reusable file-handle semantics, byte-accurate reads/writes/seeks, WAV and instrument listing, folder listing, and the deliberate `enableFastSeek() == false` fallback.
- `DesktopTimer`: monotonic host clock for the firmware timer contract.
- `DesktopCodec` and `DesktopRadio`: valid no-op hardware adapters for device-only codec/radio controls.
- `DesktopUsb`: valid detached USB service.
- `DesktopConfigManager`: bounded in-memory configuration bytes for bring-up; this is not yet persistent plugin state.
- `DesktopCrcCalculator`: the same CRC-32/ADCCP (PKZIP/Ethernet) polynomial, seed and final XOR used by the firmware FastCRC32 implementation.
- `DesktopPlatform`: supplies the non-null services required by `TrackerImpl::initDesktop()`; physical controls, display, hardware MIDI and USB audio remain host/editor responsibilities.

Desktop CI now builds the filesystem/platform adapters and a growing set of original firmware translation units on Windows and Linux. The object target includes `Tracker.cpp`, the original sequencer and pattern-edit code, MIDI/configuration, audio engine/voice/mixer/master-enhancer sources, and the instrument-file compatibility/recovery code. The bridge and adapter tests still run alongside this compile target.

The desktop `.pti` path now uses an explicit 372-byte, 32-bit wire structure rather than serializing the 64-bit runtime `strInstrument`. The sample-memory address is represented by the original 32-bit firmware address token on disk and is reallocated by the sample loader on load. Compile-time checks cover the wire size, key field offsets, and the complete 392-byte metadata/CRC record. Runtime load/save round-trip tests are still to be added.

Important limitations: the current firmware source target is an **object compile check**, not a linked engine or VST3. It does not yet prove that `TrackerImpl::initDesktop()` can instantiate and run end-to-end, and there is no JUCE wrapper or plugin binary yet. `DesktopConfigManager` is temporary in-memory storage; production plugin state persistence remains to be connected. The synchronous sample-file fallback can also block the audio thread and will need background prefetch for final real-time reliability.
