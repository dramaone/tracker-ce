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

Build a minimal eight-channel sample tracker with:

1. A dedicated song/pattern screen.
2. Eight visible sample channels.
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
- Define a compact, fixed-capacity song model for eight channels.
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

**Exit condition:** a user can create and play a short eight-channel song on hardware.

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
2. **Voice allocation:** the engine has eight audio voices, so the eight sample channels must be mapped carefully; overlapping notes and release tails need explicit policy.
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

The original MK66 target has a 256 KiB internal RAM region in its linker script and a separately mapped external-RAM region beginning at `0x70000000`. The linker script labels that external region as 16 MiB, but the MK66 `ExternalSDRAM` driver declares a 4 MiB SDRAM device. The 16 MiB linker span must therefore not be treated as proof that 16 MiB is physically available; memory budgeting for the original hardware uses the driver's 4 MiB figure unless the board memory configuration is independently verified.

The linker places `.scratch_memory`, `.delay_memory`, `.reverb_memory`, `.sample_memory`, and `.noinit.$RAM4*` / `.noinit.$EXTERNAL_RAM*` inputs in the external `.noinit_RAM4` section. This is a shared pool, not an OctaMED-reserved arena. SDRAM is explicitly initialised by `ExternalSDRAM::init()`; static objects in the NOLOAD section must not be assumed to contain zeroed or valid data at startup.

Known sequencer-related external-RAM allocations in the current source are:

- `Sequencer::strPattern seq[2]`: two stock workspace patterns, each 16,432 bytes (32,864 bytes total).
- `Sequencer::strPattern copyPastePattern`: one additional 16,432-byte editor clipboard pattern.

That is 49,296 bytes of known pattern storage, before the other audio and sample allocations in the same linker section. The pattern-editor clipboard is also in external RAM; it is not part of the two-element sequencer array.

### Memory decision for the first OctaMED prototype

Do not allocate a third full-size `strPattern` as the OctaMED editing model. Keep the native model compact and fixed-capacity: eight sample channels by 128 rows, with a small per-row representation for note, instrument, volume and effect data, plus small per-channel and per-pattern metadata. At seven bytes per row (note, instrument, volume and two two-byte FX slots), the step payload is 7,168 bytes; metadata and alignment add only a small amount. This is a design estimate, not a measured compiler `sizeof`.

The existing playback override currently consumes a caller-owned `strPattern*`, so the first translator still needs a full 16,432-byte translated playback buffer. The likely arrangement is therefore one compact native model plus one dedicated translated buffer in external SDRAM, allocated with the same NOLOAD placement convention only after confirming the macro definition, SDRAM init order, and complete external-section occupancy. Do not reuse `copyPastePattern` or either stock pattern buffer.

The next implementation step is to define the compact model and translator interfaces, then add compile-time size assertions. Before committing a static external buffer, resolve the `__NOINIT(EXTERNAL_RAM)` macro's exact definition and inspect the complete set of external-section allocations. The linker map from a successful original-target build is still required to establish actual section usage and headroom. No build, map, or hardware memory test has yet been run for this branch.

### Section-macro confirmation

The exact macro definition is in `core/include/cr_section_macros.h`: `__NOINIT(EXTERNAL_RAM)` expands to a variable in section `.noinit.$EXTERNAL_RAM`, which is explicitly collected by the MK66 linker script's `.noinit_RAM4` output section. The macro itself only places the object; it does not initialise or reserve a private partition for it. The `.noinit_RAM4` output section also collects other named audio-memory sections, so a complete linker map remains necessary before claiming available headroom.

The current source-level pattern storage count is therefore confirmed to be placed in that shared external section, but the total occupancy is not yet established. The exact SDRAM initialisation call order relative to all static object use also remains to be audited before the new buffer is introduced.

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
