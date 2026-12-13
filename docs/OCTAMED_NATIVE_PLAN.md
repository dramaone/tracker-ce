# OctaMED-Native Tracker: Engineering Plan

## Objective

Develop a native OctaMED-inspired music workflow for the **original Polyend Tracker (MK66)** as a dedicated fork of Tracker CE. The target is a practical, playable tracker experience on the existing hardware—not an Amiga emulator and not a port of the original OctaMED executable.

This document is an engineering plan, not a claim that any feature has already been implemented or tested on hardware.

## Verified platform facts

The current Tracker CE source establishes the following:

- The original Tracker target is the NXP Kinetis MK66, Cortex-M4 at 180 MHz.
- The sequencer defines eight sample tracks and eight MIDI tracks; its playback engine currently declares eight audio voices.
- The original platform is mono at the sample-channel abstraction level (`SAMPLE_CHANNELS = 1`).
- The original platform reserves 11.25 MB of external sample memory.
- The sequencer already supports note values, note-off variants, velocity, pattern lengths up to 128 steps, tempo, and two step-effect slots.
- Existing step effects include operations such as volume, glide, gate length, arpeggio, sample slice, reverse playback, filters, panning, delay/reverb sends, bit depth, tuning and granular length.
- The pattern editor is an established module with its own display controls and input handling.
- Tracker CE explicitly treats RAM, flash and control combinations as constrained shared resources, and recommends dedicated forks for radical workflow changes.

These facts make a native implementation plausible, but they do not prove the available headroom for a particular feature. Memory and timing budgets must be measured in actual builds.

## Core architectural decision

**Reuse the existing sample playback engine and sequencer wherever possible.** Do not introduce a second audio engine for the first milestone.

The new workflow should initially be a separate interface/module that translates its song and pattern data into existing Tracker playback operations. This keeps the first playable version small and gives us a route to compare behavior against the stock firmware.

Do not change the existing project-file structures or their version numbers in the first milestone. Keep experimental song data in a separate, explicitly versioned file format until save/load behavior and memory costs are proven.

## First playable milestone

Build a minimal four-channel OctaMED sample tracker with:

1. A dedicated song/pattern screen.
2. Four visible OctaMED audio channels.
3. A compact note-entry grid with note, sample/instrument and volume.
4. Pattern length and tempo controls.
5. Per-channel mute.
6. Pattern chaining into a basic song sequence.
7. Playback driven by the existing Tracker sequencer/audio engine.
8. Save/load of the new song format without modifying existing Tracker project files.

The first milestone deliberately excludes stereo mixing, a full Amiga compatibility layer, arbitrary external effects, and a wholesale replacement of the existing Tracker interface.

## Implementation phases

### Phase 0 — Baseline and constraints
- Record the exact base commit and target configuration.
- Identify the existing pattern/step data structures and playback entry points.
- Build the untouched original target and preserve its map/build output.
- Measure static RAM, external RAM use, flash use and audio timing headroom.
- Document the controls available on the original hardware.

**Exit condition:** a reproducible baseline build and a verified map of the existing note-to-audio path.

### Phase 1 — Data model and playback proof
- Define a compact, fixed-capacity song model for four OctaMED audio channels.
- Use fixed-size storage and bounded operations; avoid heap allocation in the audio callback.
- Define explicit limits for patterns, rows, sample references and song order.
- Implement a conversion/dispatch layer that schedules notes through the existing sequencer and sample playback facilities.
- Test note-on, note-off, sample selection, volume, pattern end and mute.

**Exit condition:** a minimal test song plays reliably without disturbing ordinary Tracker playback.

### Phase 2 — User interface
- Add a separate module and screen.
- Implement row/channel navigation and note entry using the original Tracker's controls.
- Add pattern selection, song order, tempo and mute.
- Keep drawing bounded and avoid expensive redraws during playback.

**Exit condition:** a user can create and play a short four-channel OctaMED song on hardware.

### Phase 3 — Musical workflow
- Add copy/paste, pattern duplication, song order editing and useful keyboard/pad shortcuts.
- Add supported per-step effects incrementally, mapping to native effects when behavior is sufficiently close.
- Add sample start/length and loop controls only after confirming the underlying player supports the required semantics.

**Exit condition:** the basic workflow is practical for making complete short arrangements.

### Phase 4 — Import/export and compatibility
- Define a documented interchange format.
- Investigate 8SVX and MED import using lawful, independently implemented parsers and test fixtures.
- Do not distribute the original OctaMED executable, proprietary ROMs, or copyrighted sample collections.
- Treat exact MED compatibility as a separate, evidence-based project; do not claim compatibility until tested against real files.

**Exit condition:** validated import/export for a clearly stated subset of formats.

## Engineering rules

- Original Tracker (MK66) is the primary target. Plus/Mini compatibility is secondary and must not be assumed.
- No dynamic allocation in time-critical audio paths.
- No unbounded loops in audio callbacks or interrupt-context code.
- Keep experimental data separate from existing project serialization until migration is designed and tested.
- Preserve existing firmware behavior outside the new module.
- Add one coherent feature per commit.
- Run the original-target build after every meaningful code change.
- Report build success, hardware test status and remaining risks separately. Never describe an unbuilt change as tested.

## Risks to resolve early

1. **Audio scheduling:** determine the safest existing API for scheduling note events without fighting the stock sequencer.
2. **Voice allocation:** the engine has eight audio voices, so the four OctaMED audio channels must be mapped carefully; overlapping notes and release tails need explicit policy.
3. **Memory:** measure the actual MK66 build map and external-memory allocator before choosing song/pattern capacities.
4. **UI controls:** the original hardware's limited controls make a dedicated workflow possible, but navigation must be designed around real button/encoder behavior.
5. **Persistence:** existing project formats are versioned and widely used. Experimental song data must not corrupt or silently rewrite ordinary projects.
6. **Format rights and compatibility:** implement formats independently and document exactly which features are supported.


## Verified source trace (Phase 0 investigation)

The source inspection has now identified the existing note-dispatch route:

- A stored pattern step is `Sequencer::strPattern::strTrack::strStep`. Its fields are `note`, `instrument`, two FX slots, `volume` and `micromove`.
- The sequencer copies step data into its runtime send-step representation before dispatch.
- `Sequencer::sendNoteOn(uint8_t track, strPlayer::strPlayerTrack::strSendStep* step)` is the existing dispatch point.
- For a sample instrument on a sample track, it calls `instrumentPlayer[track].noteOn(instrument, note, volume, fx1 type/value, fx2 type/value)`.
- The corresponding sample-track note-off path calls `instrumentPlayer[track].noteOff(...)`.
- `playerEngine::noteOn` is implemented in `core/AudioEngine/mtAudioNoteOnHandle.cpp`; it initializes the existing instrument playback/envelope path. This is the playback route to reuse, not duplicate.
- The UI framework registers modules in `Interface::modules`. A module is activated through `Interface::activateModule`, which initializes its display controls and calls `start(options)`; deactivation calls `stop()`. The existing pattern editor derives from `ModuleBase` and implements `update`, `start`, and `stop`.

### Consequence for the prototype

The safest first prototype is not to call a low-level voice object directly. It should feed a bounded event into the existing sequencer/sample-player path, preserving instrument setup and note-off behavior. The remaining design question is how to schedule those events without competing with the stock sequencer's ownership of `instrumentPlayer[0..7]` and its per-track runtime state.

The one-to-one count of eight sample tracks and eight audio voices is encouraging, but it does **not** prove that eight independent OctaMED channels can overlap arbitrarily: voice stealing, note release, sample streaming and the existing sequencer's track state still need to be tested.

## Phase 0 status

- [x] Confirm the pattern step representation.
- [x] Identify the existing sample note-on and note-off dispatch functions.
- [x] Confirm the UI module lifecycle entry points.
- [ ] Record a reproducible untouched original-target build and map file.
- [ ] Measure RAM/flash use and audio timing headroom.
- [ ] Decide and prototype event scheduling without taking unsafe ownership of the stock sequencer's runtime state.

## Immediate next engineering task

Trace the current pattern step representation and the exact function chain from a sequencer step to sample voice triggering. Then build a tiny proof-of-concept dispatch path for one note before adding the eight-channel data model or UI.

## Sequencer ownership and scheduling trace (continued)

The follow-up source trace establishes these additional constraints:

- The audio callback in `TrackerImpl::updateAudioBuffers` calls `sequencer.tick(updateIntervalSeconds)` before `engine.update()` and `engine.updateAudioBuffers()`. This confirms that the stock sequencer clock is already driven from the audio-buffer callback.
- `Sequencer::play(uint8_t fromPos)` resets open notes and FX, resets positions/chance state, sets the shared player state to playing, and initializes all sixteen track runtime positions. It is not a neutral “start custom pattern” call.
- `Sequencer::stop(StopContext)` stops all open notes and FX, resets shared player/track state and sends MIDI stop. In some paths it schedules a workspace-pattern reload after the audio callback.
- `Sequencer::update()` calls both `reloadPatternAfterStop()` and `updatePatternManagment()`. The reload path loads the currently selected workspace pattern and swaps RAM pattern buffers.
- `playSongFromPosition()` saves the current workspace pattern and may load another pattern before playback. `cFileManager::saveWorkspacePatternNow()` obtains its data through `getPatternToSaveToFile()`, which returns `currentPattern`.
- The audio callback's `play_microStep()` reads from `currentPattern` directly. The public `currentPattern` pointer is therefore shared by audio playback, UI editing, and file-save code.

### Architecture decision: do not swap the public pattern pointer

A temporary assignment of `sequencer.currentPattern` to an OctaMED-owned pattern is rejected as the first implementation strategy. Although the audio callback would read the translated steps, existing save, pattern-management, stop/reload and UI paths also use that same pointer. A pointer swap would create a realistic risk of saving experimental data as an ordinary Tracker pattern or reloading stock workspace data into the wrong active context.

A third static `strPattern` buffer alone does not solve this ownership problem. Nor is calling `playPattern()` safe as a generic start operation, because it changes shared player state and assumes the stock pattern-management lifecycle.

### Preferred next design to prototype

Keep OctaMED song data in its own fixed-capacity model and introduce a narrow, explicit playback-source integration at the sequencer's step-read boundary. The integration must:

1. Be selected only while the dedicated mode owns playback.
2. Supply translated step data to the existing step-dispatch logic without changing the stock `currentPattern` pointer.
3. Keep the stock pattern editor, workspace save/load and song-mode operations from editing or serializing OctaMED data.
4. Define a controlled start/stop/reset lifecycle and guarantee all open sample notes are released when leaving the mode.
5. Preserve the existing clock and native sample-player dispatch; no second clock or direct voice bypass.

Before implementing this seam, inspect all consumers of `currentPattern` and the complete step-dispatch state machine, then isolate the smallest change that lets the audio callback read from a selected source while every non-audio stock path continues to use the ordinary pattern. The exact event and note-length semantics must be tested; the source switch must not be treated as proof of independent overlapping channel playback.

## Updated Phase 0 findings

- [x] Locate the audio-buffer callback that advances the sequencer clock.
- [x] Confirm that play/stop and workspace reload manipulate shared sequencer/player state.
- [x] Confirm that the public active-pattern pointer is also used by stock save and UI paths.
- [x] Reject an unguarded active-pattern pointer swap as unsafe.
- [ ] Trace every `currentPattern` consumer relevant to playback, UI and persistence.
- [ ] Design and prototype a guarded step-source seam.
- [ ] Build the untouched original target and measure memory/timing headroom.

## Playback-source read audit

A line-by-line audit of `currentPattern` references inside `core/source/mtSequencer.cpp` found the following groups:

- **Audio step read:** `play_microStep()` takes its row directly from `currentPattern->track[row]`.
- **Playback length and position:** `switchRowStep()` reads track 0 length; `reset_actual_pos()` reads each row's length; playback status/position helpers also derive their bounds from the active pattern.
- **Stock song/performance management:** `playSongFromPosition()`, `switchRamPatternsNow()` and `switchPerformanceTrackNow()` save/load or swap the stock pattern buffers.
- **Recording and MIDI start:** recording destination calculations, live note recording/editing handlers and MIDI-start handling access the stock active pattern.
- **Persistence/copy:** `copyCurrentPatternToBuff()` explicitly copies `currentPattern`; file-save code also obtains that pointer through `getPatternToSaveToFile()`.

This confirms the seam cannot be limited to replacing the one step pointer in `play_microStep()`. Pattern length, reset/position, end-of-pattern and clock-start behavior must all agree on the selected playback source, while recording, editing, stock song management, copy and save must remain bound to the stock pattern.

### Refined integration boundary

The candidate design is a **read-only playback source accessor** used only by the sequencer's playback path, with the stock `currentPattern` remaining the sole pattern for the UI, recording, editing and persistence paths. The accessor would resolve either the normal active pattern or an OctaMED translated runtime pattern based on an explicit playback-owner state.

The custom-mode lifecycle must be explicit rather than piggybacking blindly on `playPattern()`:

- Enter only when the stock sequencer is stopped and no recording, selection, performance or song transition is active.
- Stop/release all open sample notes before changing playback ownership.
- Initialize/reset the shared sequencer timing state in a controlled method.
- Use the same `tick()` and `tick_uStep()` clock path.
- Route note-on/off through existing sample-player dispatch.
- On exit, stop custom playback and restore stock playback ownership without loading, saving or swapping a pattern as a side effect.
- Disable stock recording, pattern editing, song/performance switching and file-save actions while the custom mode owns the sequencer.

This remains a design specification, not implemented code. The next code change should be a small sequencer API and compile-time-safe accessors, after the remaining helpers used by the audio path have been traced. Do not add the UI or song file format until the source-selection lifecycle can be tested independently.

## Playback lifecycle edge cases confirmed

The remaining sequencer control-flow review found several details that the external-source API must account for:

- `tick_uStep()` advances all sixteen sequencer rows on the shared clock. Pattern completion is detected when the final row (row 15) wraps, not when the last sample row (row 7) wraps. A translated eight-sample-channel pattern must therefore initialize the remaining rows as empty and preserve the common pattern length.
- `switchRowStep()` invokes the configured pattern/song-end callbacks and can switch RAM patterns when song mode or sequential switching is active. The custom-mode entry path must reject/disable those stock transitions and define its own end behavior without allowing a workspace pattern swap.
- `stop()` releases open notes and FX, resets shared track state, calls `reset_actual_pos()`, resets the sequential switch and sends MIDI stop. Its callback-context path must not perform SD-card work. The external source cannot be detached until the stop/reset operation has completed.
- `player.onPatternOrSelectionEnd`, `player.onSongEnd` and `player.onGlobalStep` are function pointers, initialized to `nullCallback`. A custom mode must not overwrite these and then lose the stock callbacks; if it needs custom end handling, it must save/restore callbacks or use a dedicated ownership-aware callback path.
- `resetChanceState()` also records `mtProject.values.actualPattern` as the active pattern index. This is another stock-project assumption that should be left intact or explicitly separated; it is not a reason to repurpose the stock project index for OctaMED patterns.

### Revised minimum safe prototype

The first code prototype should be limited to a guarded, stopped-only source registration and a read-only playback accessor. It should not yet implement song chaining, recording, MIDI input start/continue, performance mode, sequential switching, or UI editing. The proof should use one translated pattern, internal clock, eight sample tracks, and an explicit main-loop stop/exit. All other modes remain stock-only.

This is intentionally narrower than the final target: it isolates the question “can the existing sequencer read an alternate step source and dispatch it through the existing sample player?” before adding more OctaMED behavior.

## First source-seam implementation (in progress)

The first firmware code seam is now present on `octamed-native-foundation`:

- Added a caller-owned `strPattern*` playback override registration API, with stopped-state checks.
- Added explicit activation/deactivation and clear operations. The override is not selected merely by registering it.
- Added an audio-core playback accessor that selects the override only while explicitly active; the stock `currentPattern` pointer remains unchanged.
- Routed the sequencer's step-data read, per-row step-length calculation, backward-position reset length and global playback-wrap length through the playback source.
- Kept the public/UI `getPatternLengthWithSel()` query and all editor/save accessors on the stock workspace pattern.

This is an integration seam only, not a playable OctaMED implementation. There is no OctaMED model, translator, owner/controller, custom start/stop lifecycle, UI, persistence, or test pattern yet. The API has not been compiled or exercised on hardware.

### Remaining source-seam review before a playable proof

- Audit every remaining playback-time use of stock pattern length and pattern contents, including row-wrap/end handling and MIDI/external-clock entry paths.
- Ensure stock song/sequential/performance transitions cannot be armed while an alternate source is active.
- Add a dedicated start/stop owner that initializes shared sequencer state without invoking stock workspace reload or save side effects.
- Add a fixed-capacity translated test pattern and validate the eight sample-channel dispatch path.
- Compile the original MK66 target and inspect memory/section placement before treating the seam as accepted.

### Playback ownership lifecycle seam

A second code pass adds explicit lifecycle operations around the source seam:

- `startPlaybackPatternOverride(fromPos)` starts the existing shared sequencer clock against the registered source, only after explicit activation and stopped-state checks.
- `stopPlaybackPatternOverride()` provides an owner-level stop operation. The normal sequencer stop path also detects active override ownership, suppresses the stock performance-exit callback during stop, restores it afterward, and releases override ownership.
- Stock pattern/selection/song starts, recording start, performance-mode entry and incoming MIDI Start are rejected while the override is active.
- Song/sequential pattern loads and stock pattern-end callbacks are suppressed while the override owns playback. Sequential-switch arming/changing is also blocked.
- The playback length helper prioritizes the override source, while the public workspace/UI pattern-length helper remains stock-bound.

This makes the seam more self-contained, but it is still only a source-selection/lifecycle scaffold. It has not been compiled. Remaining work includes reviewing every public route that can mutate sequencer ownership, verifying stop behavior from all call contexts, auditing all real-time source reads, and adding a translated test pattern before a hardware test.

### Follow-up audit: alternate-owner isolation

A further pass over the public sequencer entry points added protection for the remaining stock operations that could interfere with an alternate playback owner:

- Pattern looping and song continuation are blocked while the override is active.
- Recording cannot be re-enabled through the separate `recEnable(true)` path.
- Grid/MIDI note handlers return without editing or recording into the stock workspace pattern while the override owns playback.
- MIDI song-position changes are ignored while the alternate source is active.
- Direct next-pattern loading and RAM pattern swaps are blocked.
- Registration cannot replace the source while it is already active.
- Stock global-step, pattern-end and song-end callbacks are saved and suspended on activation, then restored when playback stops or the override is deactivated/cleared.

The playback-specific length query now reports the override length while active; stock pattern editing and persistence accessors remain bound to `currentPattern`.

### Important remaining validation

The source has been reviewed through the visible sequencer entry points, but this is not a formal whole-program proof. The code still needs a full original-target compile and static inspection for section placement, memory use, and any external caller that bypasses the guarded sequencer API. The alternate-source API currently accepts a caller-owned full `strPattern`; no fixed-capacity OctaMED model or translator has been added. No build or device test has been run.

### Pattern-editor mutation guards

The editor implementation is split into `mtSequencer_patternEdit.cpp`, so the ownership audit was extended there rather than assuming all edits pass through the note-recording handlers. During active alternate playback, the pattern-edit entry points now refuse stock edits, including fill operations, note/instrument/FX/volume/micromove changes, insert/delete, paste, duplicate/expand/shrink, selected-step clearing, and the shared pattern/step mutation helpers. These guards are inactive during normal Tracker operation and while preparing an override before activation.

This protects the stock workspace pattern from the editor paths that were audited. File-manager UI actions and any external code that writes directly through a raw pattern pointer still require owner/UI-level gating; the pointer API cannot make arbitrary external writes safe.

## Original Tracker memory-layout findings

The original MK66 target's linker script maps a 16 MiB external-RAM window beginning at `0x70000000`. The SDRAM controller configuration uses a 16-bit port and `addressMask = 0xFC0000`. The driver's `ExternalSDRAM::test()` currently tests only a 4 MiB span beginning at the base address (`kRamSize = 4 * 1024 * 1024`); that test length is **not** a declaration of the device's total capacity and does not establish that the physical device is only 4 MiB. Confirm the fitted SDRAM part or run a full address-range memory test before making a definitive physical-capacity claim.

The existing named external sections already account for substantial memory on the original target:

- Sample memory: 11.25 MiB.
- Delay buffer: 1.5 MiB.
- Reverb buffer: 32 KiB.
- Shared scratch buffer: 768 KiB.
- Total of those four statically declared buffers: 14,188,544 bytes (13.53125 MiB).

The sequencer's two workspace patterns are also placed in `.noinit.$EXTERNAL_RAM` by `__NOINIT(EXTERNAL_RAM)` and occupy 32,864 bytes together. These figures are source-level allocations, not a complete linker-map measurement; other objects may also be collected into the same output section.

The linker combines `.scratch_memory`, `.delay_memory`, `.reverb_memory`, `.sample_memory`, and `.noinit.$RAM4*` / `.noinit.$EXTERNAL_RAM*` inputs in the shared `.noinit_RAM4` output section. This is not a private OctaMED arena. The `__NOINIT(EXTERNAL_RAM)` macro places an object in that NOLOAD section but does not initialise it or reserve a private partition.

The SDRAM startup order is now confirmed: `TrackerMain::setup()` calls `initHardware()` before `TrackerImpl::init()`; `initHardware()` powers the external RAM and calls `externalRAM.init()` before the sequencer's `init()` clears and uses the external workspace patterns. The global `Sequencer` constructor itself is empty, so it does not touch those buffers before SDRAM initialisation.

The playback override still requires a caller-owned full `strPattern` destination (16,432 bytes), alongside the compact OctaMED model (7,168 bytes). The combined additional storage is 23,600 bytes. This is small relative to the nominal 16 MiB linker window, but do not commit a static allocation until a successful original-target linker map confirms the complete `.noinit_RAM4` occupancy and the actual board memory range. Do not reuse `seq[0]`, `seq[1]`, or the editor clipboard.

## Compact model and first translator implementation

The first fixed-capacity model and translator are now present in `core/source/OctaMedPattern.h/.cpp`:

- Eight sample channels, 128 rows per channel.
- Seven-byte step payload: note, instrument, volume and two FX type/value pairs.
- Pattern tempo, swing and active row count.
- Explicit reset helper that fills notes with the Tracker empty-note value, volume with the Tracker default, and clears both FX slots.
- Validation for row count, tempo, swing, note range and volume range.
- Translator into a caller-supplied `Sequencer::strPattern`. It sets all sixteen track lengths consistently, copies the eight sample channels, and leaves all eight MIDI tracks empty. Unused rows are cleared.
- The translated pattern's file header and CRC are zeroed because this buffer is runtime playback data, not a stock pattern file.

The step grid occupies 7,168 bytes. The model and translator do not allocate a global buffer or claim external SDRAM. The caller must provide a dedicated destination buffer that does not alias either stock workspace pattern or the editor clipboard. This keeps the new model's memory cost explicit until the full linker map is available.

This is source implementation only. No compiler build, automated unit test, linker map, or hardware playback test has been run. The translator is not yet connected to a UI, song owner, or start/stop controller.

## First playback-owner implementation

A caller-owned lifecycle wrapper is now present in `core/source/OctaMedPlaybackOwner.h/.cpp`. It deliberately does not allocate either the compact model or the translated buffer:

- `prepare()` validates and translates the compact source, registers the caller's playback buffer with the sequencer, and activates alternate playback ownership.
- `start()` starts from a requested row. It reactivates the registered source after a previous normal stop has released active ownership, allowing a prepared pattern to be replayed.
- `stop()` uses the sequencer's existing main-loop stop route.
- `release()` clears the sequencer registration before dropping the borrowed pointers.

The sequencer now refuses to replace an already-registered alternate source, preventing one owner from silently stealing another owner's playback buffer. The compact model also rejects instrument indices outside the 48 sample instruments supported by this first eight-sample-channel implementation.

### Tempo integration

The existing sequencer clock normally reads the project's global tempo for internal-clock playback; merely writing the translated pattern's `tempoRezerwa` would therefore have had no effect. `getCurrentTempo()` now reads the alternate pattern's tempo while alternate playback is active on the internal clock, unless an active tempo FX overrides it. External-clock playback continues to use the incoming external tempo. The stock global project tempo is not modified.

### Build integration and remaining validation

The core makefile discovers all `core/source/*.cpp` files automatically, so the two new implementation files are included by the existing source-discovery rule without editing a generated source list.

This remains uncompiled and untested. In particular, the original MK66 build must verify C++ compilation, link-time section placement, timing and the translated playback path on hardware. The caller must keep the compact source and playback buffer alive for the owner's prepared lifetime; the translated buffer must not alias stock pattern storage or the editor clipboard.



### Playback swing routing
- The compact OctaMED model defaults to neutral swing (50%), matching the sequencer's swing midpoint.
- Validation accepts the sequencer's supported 25–75% range.
- Activating alternate playback applies the translated pattern's swing through the existing player swing engine. The sequencer already alternates its tempo correction each global step; normal stop resets swing, and replay activation reapplies the pattern value.


### Memory audit correction
- The earlier note that treated `ExternalSDRAM::kRamSize = 4 MiB` as the physical SDRAM capacity was too strong. That constant is only the size of the current RAM test span. The controller config and linker map a 16 MiB window; the physical part/capacity still needs confirmation.
- SDRAM initialisation order is confirmed in the MK66 startup path: external RAM is powered and initialised in `initHardware()` before `TrackerImpl::init()` calls `sequencer.init()`.
- Source-level static allocations currently identified in the shared external section total at least 13.53125 MiB for sample, delay, reverb and scratch buffers, plus the two 16,432-byte sequencer workspace patterns. A complete map is still required before reserving the OctaMED model and translated pattern buffer.


### Playback-owner guard hardening
- Alternate pattern registration now rejects either stock workspace pattern pointer, preventing the override API from taking ownership of a buffer that the normal sequencer may swap or edit.
- Activation rejects a second activation while already active, preventing callback snapshots from being overwritten with the temporary no-op callbacks.
- Starting from a row beyond the translated pattern's final active row is rejected instead of allowing an out-of-range musical start position.


### Additional external-memory allocation found: pattern clipboard
The source audit found one more fixed external-RAM object that was not in the earlier subtotal:
- `core/source/mtSequencer_patternEdit.cpp`: `copyPastePattern`, a `Sequencer::strPattern`, placed in `.noinit.$EXTERNAL_RAM` with `__NOINIT(EXTERNAL_RAM)`.

Updated known external allocations for the original MK66 build:
- Sample memory: 11.25 MiB.
- Delay memory: 1.5 MiB.
- Reverb memory: 32 KiB.
- Shared scratch: 768 KiB.
- Two sequencer work patterns: 32,864 bytes.
- Pattern clipboard: 16,432 bytes.
- **Known total: 14,237,840 bytes (13.578125 MiB).**

The compact OctaMED model plus translated playback buffer require approximately 23,600 additional bytes. The nominal 16 MiB linker window would leave about 1.42 MiB after these known allocations, before any other unaccounted section contributions or alignment. The repository contains no original Tracker board schematic/BOM or explicit SDRAM part-number declaration, so the fitted chip capacity remains unverified. The existing 13.58 MiB source allocation is strong evidence that the firmware is designed to use substantially more than 4 MiB, but is not a substitute for hardware validation or a linker map.


## DRAMA1 OCT v21 integration checkpoint (2026-12-13)

- Development is isolated on `drama1-oct-v21`, starting at the verified DRAMA1TEXT021 source commit `b45baaca5d1f2a996a2f0195d5289a26a736d92d`.
- The original v21 source branch and `main` are unchanged.
- The native OctaMED playback-source scaffold, compact eight-channel pattern model, translator and playback-owner lifecycle are now ported onto this base.
- Firmware edition identity is `DRAMA1 OCT`; the test artifact identifier is `DRAMA1OCT`.
- CI is being run against the original MK66 target. A first compile attempt caught and fixed shell quoting for the edition string; a fresh compile is required to validate the fix and then compile the new OctaMED translation and sequencer changes.
- This remains a playback foundation only: no user-facing OctaMED screen, MMD/MED file loader, .mti instrument importer, or hardware playback validation is claimed yet.


## Original Tracker OG instrument-format finding (2026-12-13)

The supplied Sam Slater OG project archive was successfully extracted and inspected. It contains `project.mt`, nine `patterns/pattern_XX.mtp` files, legacy `instruments/instrument_XX.mti` records (388 bytes each), and paired mono 16-bit 44.1 kHz WAV files under `samples/instrXX.wav`.

The DRAMA1TEXT021 source already has explicit compatibility paths for this legacy OG layout:
- `cProjectsInstrumentFileFormatOld` resolves `instruments/instrument_%02d.mti`.
- `cProjectsSamplesFilesFormat` resolves `samples/instr%02d.wav`.
- `ProjectOpen::copyInstruments()` copies the old `.mti` instrument record into the workspace.
- `WorkspaceProjectLoad::loadInstrStruct()` migrates a workspace `.mti` to the current `.pti` workspace filename before loading it through `loadInstrumentFormFileStruct()` and the instrument version-recovery path.

Therefore `.mti` is not a missing format to recreate. It is the OG legacy instrument-record format already supported by this source. Future OctaMED import work should preserve this compatibility and should not fabricate `.mti` files or replace them with Mini/Plus `.pti` instruments. The supplied archive's `license.txt` identifies its project and samples as CC BY-NC 4.0.


## DRAMA1 OCT build verification (2026-12-13, Build 100)

The isolated `drama1-oct-v21` head `a323f39f99035a87ab11ef846ef0a31bc1a4074b` completed GitHub Actions run `49097631401` successfully.

Verified outputs from artifact `DRAMA1OCT`:
- `PolyendTracker_DRAMA1OCT.ptf` — 2,592,593 bytes (Original Tracker OG).
- `TrackerPlus_DRAMA1OCT.ptf` — 4,764,763 bytes.
- `TrackerMini_DRAMA1OCT.ptf` — 4,849,574 bytes.

The artifact ZIP was downloaded and inspected; all three files are present. This verifies compilation and packaging, not boot or audio behavior on physical hardware.

The linker summary for the Original Tracker target reports:
- FLASH: 915,196 / 1,048,576 bytes (87.28%).
- RAM: 174,076 / 262,144 bytes (66.40%).
- EXTERNAL_RAM: 15,563,328 / 16,777,216 bytes (92.76%).

This is the actual linked occupancy for Build 100 and supersedes estimates based only on source-level allocations. It leaves approximately 1,213,888 bytes in the nominal external-RAM linker window, before considering runtime fragmentation or physical SDRAM validation. The Plus and Mini builds report 99.98% external-RAM linker occupancy; they are not the primary target and must not be treated as evidence of safe headroom for new features on those devices.

Build 100 resolves the earlier compiler/section errors for the current source. The firmware remains a scaffold: no OctaMED UI, MED/MMD importer, OctaMED song persistence, or physical hardware playback test is implemented or claimed. The next development milestone is a bounded MMD1 parser/test fixture using the supplied `worms` module, followed by an importer that maps only verified fields into the native model.


## First MMD1 importer milestone (2026-12-13)

The supplied Disk 1 `worms` file has now been extracted from the Amiga FFS image with the correct data-block ordering and inspected as a real MMD1 module. Its file begins with the `MMD1` signature and is 70,144 bytes. The module's `modlen` field is zero, so a safe reader must use the supplied buffer length as its boundary rather than assuming that field is always populated.

Verified metadata from this exact test module:
- Song pointer: 52; block pointer table: 24,724; instrument pointer table: 840; expansion pointer: 25,490.
- First song: 20 stored blocks and 36 order entries.
- Default tempo: 79; 13 instruments; widest block: four tracks.
- Block 0 is four tracks by 256 rows; the other 19 blocks are four tracks by 64 rows.
- The first order entry selects block 0.
- The first cell in block 0, track 0, row 0 decodes to note 27, instrument index 10, command 0x19, parameter 0x00.

A new bounded, allocation-free MMD1 reader has been added:
- `core/source/OctaMedMmd1Importer.h`
- `core/source/OctaMedMmd1Importer.cpp`

It validates the MMD1 signature, header pointers, song header, order list, block pointer table, MMD1 block geometry, optional block-info pointers and optional instrument-header pointers. It exposes a bounded four-byte cell reader that masks the reserved high bits from note and instrument fields. The parser supports the MMD1 four-track geometry found in `worms`, and validates the documented 4/8/12/16-track MMD1 layouts up to 3,200 rows per block.

This is deliberately a parser milestone, not yet a complete song importer. It does not yet convert MMD effect commands, extract/convert instrument sample payloads, split oversized patterns, or build a playable song order. In particular, the 256-row first block cannot fit directly into the current 128-row OctaMED runtime pattern model; the importer must split that block into two 128-row segments and expand its order references before playback. The next check is an Original Tracker CI build of this parser, followed by a host-side parser test against the extracted `worms` bytes.


### MMD1 order segmentation

The importer now also exposes `expandOctamedMmd1Order()`. It expands each original order entry into caller-owned segments of at most 128 rows, without allocating memory. A 256-row block becomes two consecutive 128-row segments; a 64-row block remains one segment.

For the supplied `worms` test module, the expected expanded arrangement is 37 segments from the original 36 order entries. This gives the later song importer a way to retain the complete 256-row opening block while feeding the existing 128-row native pattern model.

A host-side harness using the extracted `worms` module bytes confirmed the metadata and segment calculations: 20 blocks, 36 original orders, 37 expanded segments, tempo 79, four tracks, 13 sample slots, and the first block split into rows 0–127 and 128–255. The harness also checked the first cell's raw note/instrument/command/parameter tuple. The firmware CI build separately compiles the actual importer translation unit; full target link and artifact validation are still pending for the latest parser commits.

The MMD1 cell encoding and block geometry were checked against Teijo Kinnunen's MMD format specification: https://github.com/dv1/ion_player/blob/master/extern/uade-2.13/amigasrc/players/med/MMD_FileFormat.doc. The implementation reads the four-byte cell fields but deliberately does not translate command bytes yet. Effect mapping must be implemented and tested before the imported song can be described as musically faithful.


### `worms` instrument metadata and sample-data gap

The module's MMD0 expansion metadata has also been inspected:
- Its instrument-info table contains 13 labels: `YesSir`, `Drill`, `Bazooka`, `Funky 3`, `Funky 4`, `OiNutter`, `WatchThis`, `Sine base`, `Punch`, `Baa`, `TakeCover`, an empty slot, and `Wobble`.
- The expansion table uses 42-byte entries, with the first 40 bytes holding each null-terminated instrument name.
- The module's 13-entry instrument pointer table contains zero in every slot. There are therefore no embedded PCM/synth instrument payloads in this `worms` module, even though it carries instrument labels and sample descriptors.

The parser now exposes a bounded instrument-name accessor and counts non-zero embedded instrument pointers. It does not allocate a 63-name table or copy names into permanent storage; callers provide a small destination buffer.

The supplied Disk 2 sample bank contains 35 separately named 8SVX/raw sample files, but their filenames do not directly match the 13 `worms` instrument labels. No one-to-one sample assignment has been verified. The importer must not silently substitute samples based on guesswork: sample-bank matching or an explicit user mapping is still required before this demo can reproduce its original sound.



### `worms` MMD1 effect-command audit (2026-12-13)

A scan of every four-byte cell in the supplied 70,144-byte `worms` module found five distinct non-zero command opcodes. This is a count of the actual stored command/parameter pairs, not a guess based on the song's sound:

| MMD command | Stored parameters observed | Occurrences | Format-level meaning |
|---|---:|---:|---|
| `0x01` | `0x02`, `0x03`, `0x04` | 139 | Pitch slide up |
| `0x02` | `0x02`, `0x03`, `0x04` | 284 | Pitch slide down |
| `0x0C` | `0x10`, `0x20`, `0x30`, `0x40`, `0x50`, `0x60` | 316 | Set volume |
| `0x0F` | `0xF1`, `0xF8`, `0xF9` | 25 | Miscellaneous: play note twice; filter off/on |
| `0x19` | Multiple byte values | 146 | Sample offset |

The command meanings were cross-checked against OpenMPT's independently implemented MED loader (`ConvertMEDEffect` in `soundlib/Load_med.cpp`) and the MMD format documentation. OpenMPT identifies `0x01`/`0x02` as pitch slides, `0x0C` as set volume, `0x0F` as miscellaneous, and `0x19` as sample offset. For `0x0F`, the observed `0xF1` operand is “play note twice”; `0xF8` and `0xF9` switch the Amiga sample filter off/on.

**Native conversion is not yet implemented.** The stored command bytes must remain available until each effect has a verified Tracker equivalent and its parameter scaling/clock semantics have been tested. In particular:
- Pitch slides must not be mapped to a similarly named native control until its per-step value and slide-memory behavior are confirmed.
- The volume command's exact numeric interpretation depends on the MED volume-display/format context; the raw operands are retained.
- The note-repeat and Amiga filter commands have no proven one-to-one equivalent in the current native effect list.
- Sample offset is not the same as a generic sample-slice selection; no substitution is made.

This audit corrects the scope of the earlier parser milestone: the MMD1 reader extracts command bytes, but does not yet map effects into Tracker FX slots or reproduce their sound. References: [OpenMPT MED loader](https://github.com/OpenMPT/OpenMPT/blob/master/soundlib/Load_med.cpp) and [Teijo Kinnunen's MMD format specification](https://github.com/dv1/ion_player/blob/master/extern/uade-2.13/amigasrc/players/med/MMD_FileFormat.doc).


## Four-channel correction (2026-12-13)

The target workflow and the supplied `worms` MMD1 test module use four OctaMED audio channels. The earlier eight-channel model was incorrect for this project and has been corrected in source:

- `OctaMedPattern::kChannelCount` is now 4.
- The compact step grid is now 4 × 128 rows (3,584 bytes), half the previous eight-channel allocation.
- Translation maps OctaMED channels 0–3 to Tracker sample tracks 0–3.
- Tracker sample tracks 4–7 and all MIDI tracks are explicitly cleared and remain empty.
- The MMD1 parser's broader 4/8/12/16-track validation remains format-level parsing support; it does not mean this four-channel OctaMED workflow should display or import extra audio channels as active channels.

This is a source correction committed on `drama1-oct-v21`. It still requires the Original Tracker OG CI build and hardware test. The next importer work must populate only four OctaMED channels, retain raw effect bytes until mappings are verified, and keep the 256-row `worms` block split into two 128-row order segments.
