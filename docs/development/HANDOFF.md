# Release continuation (2026-12-02)

## Resume from verified source checkpoints

Continue `djshellshoxxx/gapfill` through the existing #40/#43/#44 stack. Fetch live
refs and inspect current ownership/checks before acting; these IDs identify inspected
source checkpoints, not permanent heads. Read `AGENTS.md`, engineering standards,
`DECISIONS.md`, `STATUS.md` and the latest session notes. Older handoffs below are historical.

| Checkpoint | Commit / evidence |
|---|---|
| Previously qualified candidate | `ae87910a32ebe24c2c9f8e1758b4ce7d5e866642`; [run 44267822342 attempt 2](https://github.com/djshellshoxxx/gapfill/actions/runs/44267822342), all 17 jobs passed |
| #42 release gate merged | `d1f9c8c39dfa37dbe24988c265c81703200d7905`; independent review and 15 targeted tests passed |
| #40 branding checkpoint | `3c670e1e98f8ef8a3236595cab3aacfb9aa2f4ac`; tree prefix `6e9a492`, equivalent to local `8d88be5`, preserving master `fc1e12a` |
| External candidate advance preserved | `6d5caf170df6a8bbbece98418239405ad4d2e597`, including reviewed GlobalSettings lifetime repair `f8c1197`; expected-head guard prevented overwriting this work |
| Candidate CI follow-ups in this update | Windows harness source `13a078f` safely replaces the temporary Windows skip; bounded validator diagnostics source `de924b9`; reconciled tooling 145/145 passed in 4.395 s |
| #43 routing fix, ready for review | `6f14bec6ad322291ed4e73b9d11e3d9b5c8ada80`; branch `codex/fix-sparse-preset-routing-20261202`; base #40 |
| #44 callback/replay fix, ready for review | `e90d6a97c225e1b0eadaf6fd47134753d79e68ff`; branch `codex/fix-event-callback-replay-20261202`; stacked on #43 |
| Published lifecycle recovery, no PR | `673a182bd70e51b6c549071129797afd521105cd`; branch `codex/fix-recorder-lifecycle-20261202`, parent #44 `e90d6a9`; exact tree `280e4d815ff3daecbc2382b1b2da6cd9f1049084`, equal to local `781978238ba91f836a676de631eeca77df9ca2f9` |
| Native-tested lifecycle integration | `e9c809275f6f2f8c53a34d76267fcd07ab327c33`; exact lifecycle tree `280e4d815ff3daecbc2382b1b2da6cd9f1049084`; actual processor regression plus four selections passed, 101 executions / 99 distinct tests |
| Native-tested repaired source | `6e0e282f1a7f76488e929ec0a999ca1602418f40`; tree `b50a45cec64b23cc0a54ecfb258eb751e8e11ded`, identical to `185c027` and published #44 source `e90d6a9` |
| Independently tested settings lifetime | Tests-only `96d0d6637ef0fd348e53ddb44ead68638bb200a2` fails 0/1 at `observer.expired()`; immutable production `f8c1197` passes 1/0, including persistence and zero-exit teardown |

The earlier 17-job success includes Linux MIDI ON/OFF, Windows, both macOS architectures,
ASan+UBSan, TSan and performance/300-second soak. It qualifies only `ae87910`.

## Completed implementation and verification

[#43](https://github.com/djshellshoxxx/gapfill/pull/43) repairs
`PluginProcessor::applyParameterState` so missing preset routing fields retain the
current `wetSolo`, `wetBusMainMode` and `wetBusLevel`. Regression coverage includes
all eight present/absent combinations, real file loading/Undo and full/legacy host restore.
[#44](https://github.com/djshellshoxxx/gapfill/pull/44) repairs the processor/explain
adapter and events replay to retain full host callback lengths, enforce bounded replay
allocation and preserve tempo continuity in health tracking. It covers mixed 32–8192
callbacks prepared at 512, exact source cutoffs, the 1–65536 bound and genuine seeks.

Both fixes have independent review and actual native red/green proof. Do not reapply
the original source commits or repeat the completed baseline merely to restart work.
The verified root checkpoint `e9c809275f6f2f8c53a34d76267fcd07ab327c33` contains the
lifecycle source at exact tree `280e4d815ff3daecbc2382b1b2da6cd9f1049084`. Its full
native rebuild and processor integration tests completed successfully; the build
freeze is released. The seven completed filter results below belong to `6e0e282`.
A host restart after the earlier seven-filter run preserved the workspace and Git
history but removed `/tmp`. Those seven results remain historical evidence at the
recorded source; their executable, build, toolchain and logs were lost. The later
`e9c8092` recovery rebuilt the complete target and saved fresh evidence in the workspace.

| Native filter | Repaired result |
|---|---:|
| WetOut | 17 passed, 0 failed |
| Events | 51 passed, 0 failed |
| WetBus | 25 passed, 0 failed |
| StateQa | 7 passed, 0 failed |
| StateCompat | 12 passed, 0 failed |
| Transport | 55 passed, 0 failed |
| Golden | 12 passed, 0 failed |

All seven commands exited zero: 179 passing executions, 175 distinct tests because
filters match group and test names. Baseline `4590ea1` had WetOut 15/2 and Events 47/3,
reproducing the omitted routes, callback lengths, replay boundaries and false warning.
Clang 19.1.7 built the full native executable with all original translation units/tests,
`MIDI_OUT=ON`, diagnostic `-O0 -g0 -DNDEBUG` and `-ffp-contract=off`; PCH was local only.
StateCompat002's historical release-render fingerprint remains unverified for this
Clang/platform; all checked-in Golden comparisons passed. This is selected diagnostic
validation, not a claim that the full release/platform matrix ran locally.

The current lifecycle source `e9c8092` passed 126/126 Python tooling tests in
3.224 s, 362-ID validation, completeness (zero failures/six existing exemptions),
layout and i18n freshness (3,243 keys, no stale outputs). The earlier callback/replay
source passed 126/126 in 2.456 s with 3,241 i18n keys. The earlier 125/126 tooling
run is historical. Separate nightly
tooling remains 19/20 because GPG sockets were blocked in that runtime; Xvfb was
also unavailable. A later ordinary Unix-socket bind still returned EPERM.

Session-local native evidence: the former
`/tmp/gapfill-native-green-results-2e641817c806.json`,
`/tmp/gapfill-native-validation-config-2e641817c806.json` and `gapfill-native-red`
logs/results were lost in the host restart. Those artifacts no longer exist at
these paths. Tool output preserves the actual completed outcomes and exact source IDs.

## Execute next

1. Refresh live PR heads/jobs and active ownership. Native recovery and actual processor
   validation at `e9c8092` are complete; do not rebuild merely to restart the task.
   #43 preflight and its Linux full-unit job passed (1,726 native / 126 Python / GUI
   lifecycle 1/1); Linux/Windows builds and CI gate remain pending. #44 remains queued.
   The #43 run used the earlier `3c670e1` base, not the new lifetime/CI repairs. No runs were
   cancelled by this continuation; cancellation/browser capabilities were unavailable.
2. Complete hosted Windows validation of the release-harness fix and investigate the
   Linux pluginval signal described below on the repaired GlobalSettings source.
   The external `f8c1197`/`6d5caf1` history is preserved; the temporary Windows skip
   is superseded by the independently reviewed native Git Bash harness. Preserve the original failed result even
   if diagnostic replay passes. This candidate update includes both CI repairs and
   the ledger; verify the live head before publishing further changes. Keep later
   updates before final qualification; do not relax gates to accept docs-only green.
3. When its required hosted checks pass, merge reviewed **#43 into #40**. Retarget
   **#44 to #40**, recheck the base/head and required checks, and merge it when
   qualified. Preserve the stacked changes and use the existing PRs.
4. When a PR slot opens, propose the already reviewed and locally verified lifecycle
   branch as a separate PR. Rebase/merge its base carefully after #44 lands, retaining
   its nightly TSan filter and any new GDB dependency. Run required hosted checks,
   then integrate through #40. No fourth remote PR while the cap is occupied.
   Do not repeat completed core/TSan/processor baselines unless source changes.
5. Resolve qualification failures and obtain complete native/sanitizer/soak assurance
   on the **final #40 SHA**, then merge **#40 into master** only when all gates pass.
   Old-head success, ordinary PR green and docs-only green cannot qualify that commit.
   Preserve the #42 source gate, artifact checks and manual acceptance requirements.
   Then choose transport-validity/state-change recording or STATE-GRAPH/CORE-CALLBACK
   work after a reproducible defect and explicit ownership are established.
6. Update this handoff with actual integrated SHAs and hosted results. No release
   publication or use of signing identities is authorized by this handoff.

## Verified recorder lifecycle work

Reconstruction is complete in
`/workspace/scratch/2e641817c806/gapfill-recorder-lifecycle`. Local commit
`781978238ba91f836a676de631eeca77df9ca2f9` is preserved remotely as
`673a182bd70e51b6c549071129797afd521105cd` on `codex/fix-recorder-lifecycle-20261202`,
parent #44 source `e90d6a9`. The verified remote tree is
`280e4d815ff3daecbc2382b1b2da6cd9f1049084`, exactly equal to the reconstructed source.
No fourth PR was opened. Independent exact-source review approved the repair;
13 Python i18n/native-QA tests passed in 0.915 s, diff checks passed and the module
index table was corrected.

The fresh GCC 14 core-only harness at local `7819782` / published `673a182`, exact
tree `280e4d8`, passed all 10 `EventRecorderLifecycle` tests and exited zero. Actual
EventRecorder/codec/test sources and freshly pinned JUCE `91ad83a` compiled with
strict warnings. This is fresh recovered-source proof, separate from the historical
10/10 before the restart. `Events` does not select this category.

Persistent evidence is now
`/workspace/scratch/2e641817c806/recorder-lifecycle-build-7819782.log` and
`/workspace/scratch/2e641817c806/recorder-lifecycle-native-7819782.log`.
The fresh fully instrumented GCC 14 TSan harness on the same exact source passed
10/10, exit zero with no reports. Pinned JUCE core and actual recorder/codec code
were instrumented. Its runtime log is
`/workspace/scratch/2e641817c806/recorder-lifecycle-tsan-7819782.log`, with build logs
in the same workspace directory. Syntax-only checks passed for
`Source/features/events/Diagnostics.cpp`, `Source/features/health/Gui.cpp` and the
complete `Tests/features/TestEvents.cpp`.

The recovered full native build at `e9c8092` compiled all 535 translation units.
Actual processor busy-save 1/0, EventRecorderLifecycle 10/0, Events 52/0, Health 26/0
and Golden 12/0 all exited zero through teardown: 101 executions / 99 distinct tests,
with no signals, timeouts or UNVERIFIED notices. The Health filter also ran a headless
presentation layout matrix; no native display/screenshots or interactive UI acceptance
is claimed. The source freeze is released. Evidence and the reusable environment are
under `/workspace/scratch/2e641817c806/native-lifecycle-validation/`; use `env.sh`, then
`cmake --build /tmp/gapfill-clang-build-2e641817c806 --target GapFillTests --parallel 1`
only if relevant source changes. Select `EventRecorderLifecycle` explicitly; `Events`
does not select that category. Hosted platform and interactive GUI checks remain.

## Newly diagnosed hosted failures

In [d1f9c8c run 47020979661](https://github.com/djshellshoxxx/gapfill/actions/runs/47020979661),
Windows job 143964677426 passed all 1,722 native tests but Python passed 122/126.
The release workflow tests selected WSL's `bash` without a distribution. Source
`13a078f` repairs native Git Bash discovery, Python binding and fixture startup/error
classification while executing the unchanged production release script. All 20 focused
tests and 131 tooling tests passed locally; root independently reviewed and ran the
focused suite. Actual Windows Git Bash execution remains a required hosted check.

Linux MIDI_OUT=OFF job 143964677365 passed 1,723 native and 126 tooling tests, but
pluginval 1.0.4 printed SUCCESS and exited -11/SIGSEGV after 16.32 seconds, seed
`0x7914a01`, strictness 10, in-process, without a saved backtrace. Plugin-versus-validator
ownership remains unproven. Preserve the signal as a failure; never accept the printed
verdict alone. External source `f8c1197` replaces the static strong GlobalSettings
owner with a weak slot. Independent review found no blocking defect: existing
editors/panels retain one instance, the last holder flushes it, and persisted keys,
schema and production path remain unchanged. This addresses a plausible teardown
hazard; a unit lifetime test does not prove the actual pluginval signal is resolved.
Independent actual-source red/green is complete: the unchanged new GF_TEST fails
against the old strong slot and passes against immutable `f8c1197`, including reloading
the saved value. The bounded harness uses real GlobalSettings, SafeXml, XmlLimits,
TestFramework and pinned JUCE core/events/data_structures objects, with no mocks.
Source/object hashes, commands and actual exits are saved under workspace
`native-lifecycle-validation/global-settings/no-pch/`. Full incremental compilation
was killed twice in unchanged Strings.cpp under low shared memory; do not report
those attempts as successful full builds or the bounded test as host qualification.
The candidate now includes a bounded GDB evidence-collection adapter
(`tools/qa/validator_crash.py`, source `de924b9`): one 120-second replay with identical
strictness, in-process mode, GUI coverage and the captured seed. It preserves the
original failed row/log/hash, records actual debugger evidence, and cleans its owned
session with stable process handles on every exit. A successful replay never changes
the original failure. Independent review found and repaired child leakage after an
early debugger exit; real regressions cover both exit 0 and 7 as well as timeout.
All 14 diagnostic tests and the combined 145-test tooling discovery passed. GDB itself
was not run locally: PTRACE_TRACEME returned EPERM, and GDB/pluginval are unavailable.
The Linux nightly job now installs GDB so the next signal failure can capture evidence.
An upstream similar Windows timer-teardown report is a hypothesis, not attribution
of this Linux crash. Exact logs/QA matrices are in
`/workspace/scratch/2e641817c806/ci-diagnostics-d1f9c8c/`; artifacts 15682469202 (Linux)
and 15683018447 (Windows) preserve the hosted source evidence.

The same older run's macOS Intel job subsequently passed native 1,722/1,722,
Python 126/126, GUI lifecycle 1/1, performance 22/22, pluginval and CLAP. TSan also
passed. ASan/UBSan was still executing tests at the last inspection, with no test
result available; do not infer a pass from completed compilation.

## Publication, environment and scope

Shell Git push has no credential here. The connected GitHub Git-data API successfully
published the source branches and exact remote trees were verified. Re-read live refs
and use expected-head guards; never overwrite a moved branch. Source tree equality
establishes which files were tested, not hosted acceptance of a different commit SHA.

GCC Release/O0 builds were killed; Clang recovery succeeded. Set
`CMAKE_BUILD_PARALLEL_LEVEL=1` in the environment before configuring on constrained
machines (a `-D` cache entry does not limit JUCE's helper bootstrap). Keep source
changes isolated while a build is active. Do not infer X11 availability from
`xvfb-run` exiting zero; the real `x11_test_session.py` connection must succeed.

Preserve parameter IDs/order, plugin identity, formats, deterministic DSP, fixtures
and goldens. The freeze remains except for the approved F-G01 package. F-L20 per-voice
formant, F-X06 cross-process co-operation, F-M03 editor growth and MIDI Program Change
remain post-1.0. Keep deferred UI branches/backups under the existing disposition ledger.
Real DAW/hardware use, listening, screen readers, visual acceptance, long soak and
signing/notarization remain unverified. A 300-second CI soak does not establish the
longer release periods. No beta2 release has been published by this continuation.
---

# Historical release continuation (2026-11-18, full-assurance repairs for 5667f8a)

- Candidate stays `integration/gapfill-release-20261116`, draft PR #40. It now also
  contains #35 (docs/dev/14). With that, #32/#35/#36/#37/#38/#39 are all ancestors of #40.
- Evidence came from the run 43886723865 artifacts (per-test logs in `qa-matrix/*-logs/`
  and `sanitizer-evidence/*.log`), not from the job logs. The job logs only print the matrix.

## Failures on 5667f8a and their causes

| Job | Failure | Cause | Fix |
|---|---|---|---|
| Linux MIDI-ON | `MidiProcessor.declared_output_never_echoes_input...` | 5667f8a stopped clearing input when output is compiled in but both modes are off. F-L11 spec line 33 requires the clear. | Restored `kDeclared` in `beginMidiOutput`. The older WP10 test `plugin_off_..._keeps_the_incoming_cc` now asserts `ccSurvived == !kDeclared`. |
| Windows | `Effective.feature_hooks_leave_default_parameters_neutral` | `gatherContext` does `g.snap = {}`. MSVC copies the temporary's indeterminate tail padding (offset 360, after `GrooveSnapshot::valid`). | `GrooveSnapshot` gets a named zeroed `reserved[3]`. The size and layout are unchanged. |
| Windows | `Taste.corrupt_oversized_or_partial_library...` | `/proc/...` can be created on a Windows drive. | The unwritable target is now a path below a regular file. |
| Windows | `test_i18n_catalog` inventory | `sorted(WindowsPath)` ignores case. | `build_catalog.source_order` sorts by case-sensitive path parts. Has a regression test. |
| macOS Intel | AU not registered after 8 `auval -a` | Listing alone never triggered the rescan. | Discovery mirrors ci.yml's passing step: `killall -9`, then an `auval -v` probe per attempt. Every attempt's evidence is kept. |
| macOS arm64 | unit-all 1800 s timeout in `CoopRenderMatrix` | Stalled inside the 64/4-thread config, the only `std::barrier` user. The progress line prints *before* each config. | `Tests/support/TestSync.h` provides a mutex/condvar barrier and semaphore. `tools/test_test_sync.cpp` runs in preflight. |
| macOS, TSan, ASan | `EditorLifecycle` 600 s deadline | Release on 2 CPUs took 470 s: two unpaced spin loops starve the message thread. ASan progressed steadily (125 cycles in 574 s). | One yield per block and per parameter sweep. The child has a 120 s per-phase stall detector (mutation-checked: it fails with the phase name). The total deadline is x4 only under sanitizers (`TestTimeScale.h`). Rounds, deadlines in Release and assertions are unchanged. |

## Follow-up on deff8c4 (push run 44229039992)

- Windows full QA: every row passes (auval is macOS-only). macOS arm64 now finishes the whole suite: the CoopRenderMatrix stall is gone.
- Three macOS failures remained, and each is fixed in the next commit:
  - EditorLifecycle child printed nothing after its header. It never serviced its first callSync because `runDispatchLoop()` is `[NSApp run]` on macOS. `MessageLoopTestRunner` now runs `CFRunLoopRunInMode` until `hasStopMessageBeenSent()` (macOS only). The stall detector now also covers the first callSync.
  - `Golden.alloc_guard_counts...`: Apple clang elides a matching new/delete expression pair. The probe now calls `::operator new[]` directly.
  - `Evolve.random_access_seek...`: memcmp across stack padding. The helper zeroes the storage and constructs in place; snapshots are copied with memcpy.
- None of these is reproducible on Linux. All three need the hosted macOS run.

## Local evidence (Linux, GCC 13, Release, MIDI_OUT=ON)

- Focused groups pass: MidiProcessor 3, MidiOut 15, Effective 14, Taste 24, CoopRenderMatrix 1 (19 s).
  EditorLifecycle passes on 2 CPUs in 241 s (was 470 s).
- Preflight (validate_repo, tooling unittests, completeness audit, layout, i18n --check) passes.
  TestSync passes normally and under GCC TSan.
- Full suite (x11_test_session, Xvfb): 1709 passed, 0 failed.
- NOT verified here: Windows, macOS, and the TSan/ASan full builds. They need the hosted push run
  on the new head. The macOS fixes are reasoned from artifacts and are not reproduced.

---

# Release continuation (2026-11-16, native QA repairs)

- Candidate: `integration/gapfill-release-20261116`, draft PR #40; next tag
  candidate `v0.0.2-beta2`. No new release or merge has been performed.
- Consolidates #32/#36, latest Glitch `34aada5`, CI speed `01a0671`, and build
  target tests `a87b1b0`. The portable worker fix at `43c1c6f` now builds on both
  Apple architectures. Existing fixtures/goldens are preserved.

## Hosted evidence before these repairs

Push run [43843843236](https://github.com/djshellshoxxx/gapfill/actions/runs/43843843236)
on `43c1c6f` failed full assurance even though ordinary Linux/Windows/macOS
builds, smoke tests, plugin validators and package checks passed. Linux full
unit tests, MIDI-OFF native QA, performance and 300-second soak also passed.

- Windows full QA exited `3221225725` (stack overflow) in the 2,000-level state
  nesting regression. Preflight also had UTF-8 and Windows binary-path failures.
  EVENT drawing and two settings-identity assertions failed before the crash.
- Linux MIDI-ON: 1,705 passed, three failed (two stale MIDI declaration assertions
  and real loss of incoming CC while both MIDI output modes were disabled).
- macOS arm64/x86_64: full suite timed out at `CoopRenderMatrix` (1,800 seconds);
  editor lifecycle child exceeded 600 seconds. Intel AU discovery was absent.
- TSan stopped inside JUCE's timed condition-variable wait with GCC 11.4's missing
  `pthread_cond_clockwait` interceptor (GCC PR 101978); no project threading test
  completed. ASan+UBSan executed the suite but failed the editor lifecycle deadline;
  its report contains no address/undefined-behavior diagnostic. Neither is a pass.

## Repairs in this continuation

- State and preset loading reject more than 64 nested XML elements and DTD/entity
  declarations before JUCE's recursive parser. Binary states validate canonical
  UTF-8 first. Rejection leaves the session unchanged. See
  `Source/features/state/README.md` and actual-processor regressions in `StateQa`.
- Disabled MIDI output preserves incoming MIDI/CC, while active modes and old-note
  flushes retain ownership. Declaration tests now cover the selected build option.
- Native drawing is flushed before pixel inspection; no-op settings tests snapshot
  the same object's representation instead of comparing unrelated padding bytes.
- Tooling reads catalogs as UTF-8 and quotes the test-binary path correctly on
  Windows. The generated i18n inventory is refreshed; catalogs are unchanged.
- Sanitizer jobs select GCC 12 and run a timed-wait runtime smoke test before their
  full build. All sanitizer diagnostics, leak checks and workload selections stay
  enabled. AU QA requires bounded discovery of the built bundle's exact identity
  before running the existing real `auval -v` check.
- Co-op matrix phases and every 25th editor lifecycle cycle report progress for
  timeout diagnosis. Bar counts, stress rate assertions and deadlines are unchanged.
- GUI snapshot matrix now includes Glitch at minimum/large sizes and 100/150/200%.

## Local evidence and remaining work

- 109 tooling tests pass. XML resource-limit tests pass normally and with
  ASan+UBSan; the timed-wait smoke passes normally and under local GCC 14 TSan.
  Local ASan leak detection is disabled because this workspace uses ptrace;
  hosted leak detection stays enabled.
- Repository validation (362 stable IDs), completeness audit (zero findings),
  layout checks, i18n freshness, packaging fixtures, CI/build helpers and workflow
  syntax pass. The standalone portable-worker regression remains in preflight.
- `tools.qa.nightly_test`: 19 pass, one environment failure creating an ephemeral
  GPG key because this workspace cannot launch gpg-agent's Unix socket. Not skipped
  and not reported as a pass; hosted preflight must verify it.
- Native Linux MIDI-ON Release compilation is in progress. The workspace exceeded
  memory limits with four and then two compiler jobs; resumed with one. No complete
  native result for these repairs is claimed here.
- Require a successful push CI/full-assurance run on the exact new head. In
  particular, the macOS co-op and editor stress timeouts are still unresolved.
  Do not merge or publish based solely on ordinary build/validator success.
- Real DAW/listening, signing/notarization and interactive accessibility remain
  unverified. Authenticated release workflow dispatch is still needed after green
  gates; the GitHub connector has no dispatch action. Keep release-beta.yml's
  exact-SHA, artifact and package-validation requirements.

---

# Handoff (2026-11-07, updated 2026-11-11)

## 2026-11-11 wind-down (GapFill paused by the owner, relayed by the coordinator session)

- Fixed on this branch since 2026-11-07 (commits 8970449, a181043, 745fa96, 1b78831):
  - `preset_files_round_trip_through_disk` / `fg01_filtMax`: juce's skew snaps only in convertTo0to1, so the
    fresh raw value (7999.9995) and a file load (8000) differed; glitch ranges now snap in both directions.
  - `IntegratedStress::soak_many_seeds` seed 5003 (22.05 kHz, random <= 8192, stereo+sc+wet) and seed 1016
    (192 kHz, 8192, mono+sc+wet): Wet-bus output > +6 dBFS with the Glitch rack OFF and `wetBusLevel` fuzzed to
    +9.9 / +10.6 dB (the F-L12 trim sits after the -1 dBFS Wet Safety limiter). The driver now caps
    wetBusLevel at 0 dB like Output; the 2.0 bound is unchanged. 5/5 consecutive group runs pass.
  - Rack gain staging (resonance/feedback compensation, soft ceiling; whole-output contract test).
- Still open: the soak is not run-to-run deterministic (same binary: peak 2.43 then 1.00 for seed 5003);
  likely wall-clock driven code (Quality Auto CPU governor or co-op timing) - unverified, not investigated.
- Real hosts, listening, screenshots, release artefacts: not done.


Read `docs/progress/SESSION-NOTES.md` first (decisions, working commands, pitfalls); this file adds the 2026-11-07 pass.

- Latest pushed commit: see `git log -1 origin/claude/zealous-gauss-7b4omr` (PR #39 -> `claude/stoic-brown-92wmta`).
- Open PRs: #32 (integration -> master), #35 (docs), #36 (P1 baseline), #37/#38 (stacked on #36), #39 (this work).
- Done this pass: root cause + fix of the 4 hosted-CI failures (FMA contraction, commit 74bb8ac, cherry-pickable onto
  #36); F-G01 Glitch rack (spec `docs/dev/features/F-G01-glitch-rack.md`, DECISIONS 19-21).
- Known failures: none locally after 64d2786. CI on #39: check the latest run.
- Next actions, in order:
  1. Owner: cherry-pick 74bb8ac onto #36 (or merge #39 first), add `hot-file-ok` to #39, then the merge order in
     `CONSOLIDATION_PLAN.md`.
  2. T-02-style screenshots of the GLITCH tab at 100/150/200 % (`GF_SCREENSHOT_DIR`, Xvfb).
  3. P3 correctness packages from SESSION-NOTES (TAIL branch ready locally in the old session; EVENT, STATE-GRAPH,
     CORE-CALLBACK).
  4. Check the hosted toolchain's default `-march` in the release job (portability of Linux binaries).
- Resume commands:

      git fetch origin && git checkout claude/zealous-gauss-7b4omr
      bash tools/ci_fetch_deps.sh
      cmake -S . -B build-dev -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
      cmake --build build-dev --parallel 4 --target GapFillTests
      xvfb-run -a -s "-screen 0 6000x4000x24" build-dev/artefacts/GapFillTests Glitch
      xvfb-run -a -s "-screen 0 6000x4000x24" python3 tools/qa/x11_test_session.py build-dev/artefacts/GapFillTests

- Pitfalls found this pass: editing a header while ninja builds produces ODR-mixed objects (segfault in the
  processor constructor) - use a separate worktree for parallel builds; skewed continuous ranges need an interval to
  resave byte-identically; `grep -o` in an `&&` chain succeeds even when it prints a stale list.
