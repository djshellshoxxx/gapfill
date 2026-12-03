# Release continuation (2026-12-02)

Continue `djshellshoxxx/gapfill` through the existing #40/#43/#44 stack and the
existing recorder follow-up. Read `AGENTS.md`, engineering standards, `DECISIONS.md`,
`STATUS.md` and latest session notes. Fetch live refs/jobs before acting; the SHAs
below are verified checkpoints, not permanent heads. All assigned implementation
and independent-review slices are complete; no source freeze remains active.

## Current source and integration order

| Work | Verified checkpoint and status |
|---|---|
| #40 candidate | `da07ddf7bf4b441dddb0031984b9e2920ce5df30`; tree `0208688467f9641ae4cb482f1858be726e63dd4d`, verified equal to reviewed local `0f7db45` |
| #43 sparse-preset routing | `6f14bec6ad322291ed4e73b9d11e3d9b5c8ada80`; base #40; independent review/native proof complete; platform checks pending |
| #44 complete callback capture/replay | `e90d6a97c225e1b0eadaf6fd47134753d79e68ff`; stacked on #43; independent review/native proof complete; unit/platform checks pending |
| Recorder follow-up | Existing branch `codex/fix-recorder-lifecycle-20261202`; previously published `673a182bd70e51b6c549071129797afd521105cd`, parent #44. This continuation consolidates the candidate and parser repair into that branch; fetch its latest head |
| Latest recorder source proof | Parser source `705277da0614d0cd05492ca7cf63d286882d8440`, integrated locally as `de48a1dee6f18ced31ad859719073ff62e6e76ea`; exact-source review and bounded current-code integration passed |

1. Refresh current heads, ownership and checks. #40 push assurance is run
   [47037984457](https://github.com/djshellshoxxx/gapfill/actions/runs/47037984457);
   PR run is 47037991728. Both were queued/pending at the last inspection.
2. After required checks pass, merge reviewed **#43 into #40**. Retarget **#44 to
   #40**, recheck the new base/head and checks, then merge it when qualified.
3. When a PR slot opens, propose the **existing recorder branch** as a separate PR.
   It contains start/stop/save lifecycle protection plus the related parser-bound
   repair. Preserve both the explicit `EventRecorderLifecycle` TSan filter and GDB
   dependency. Qualify its required checks and integrate it through #40. No fourth PR.
4. Resolve actual failures and obtain complete native/sanitizer/soak assurance on
   the **final #40 SHA** before merging #40 into master. Ordinary PR green, docs-only
   green and success from older source cannot qualify that commit. Preserve the #42
   release-source gate and all artifact/manual acceptance requirements.
5. With integration qualified, select the remaining EVENT transport-validity/model-
   subtree recording, STATE-GRAPH or CORE-CALLBACK work after establishing a concrete
   reproducer and ownership. Avoid repeating completed baselines without new evidence.
6. Update this existing ledger with actual integrated SHAs/results. Release publication
   and use of signing identities are not authorized by this handoff.

## What is implemented and verified

- **#42**, merged at `d1f9c8c39dfa37dbe24988c265c81703200d7905`, rejects missing,
  skipped, failed, cancelled, incomplete or foreign-source release assurance. Its
  independent review and 15 original targeted regressions passed.
- **#43** preserves `wetSolo`, `wetBusMainMode` and `wetBusLevel` when sparse presets
  omit them; host-session restoration remains intact. **#44** retains full host
  callback sizes, bounds replay allocation and fixes tempo-aware health continuity.
  Actual baseline `4590ea1` reproduced five failures. Repaired `6e0e282` has the same
  tree as published #44 (`b50a45cec64b23cc0a54ecfb258eb751e8e11ded`): seven selections
  passed, **179 executions / 175 distinct tests**. Details are in STATUS.md.
- **Recorder lifecycle**, local `7819782` / published `673a182`, prevents entered or
  stale writers from crossing stop/restart and refuses unsafe saves without replacing
  an existing destination. Core native and fully instrumented GCC14 TSan each passed
  **10/10**. Full 535-TU Clang build at equivalent local `e9c8092` passed actual
  processor busy-save, lifecycle, Events, Health and Golden selections:
  **101 executions / 99 distinct tests**, all exit zero through teardown.
- **GlobalSettings**, external `f8c1197`, releases its weakly shared instance when
  the last holder releases it, flushing settings first. Independent source review
  passed. The unchanged actual-source regression fails 0/1 against old production
  in tests-only `96d0d66`, then passes **1/0**, including persisted-value reload and
  successful teardown. Real JUCE/persistence were used; no pluginval fix is inferred.
- **Event parser**, `705277d`, removes signed narrowing that accepted high-bit record
  indexes beyond the declared count. A one-line unsigned comparison retains formats
  1-3 and terminal commands at `block == numBlocks`. Native baseline `f6336bb` failed
  at format 1/block 2147483648 (1 pass/1 fail); repaired **2/0** covers 12 rejected and
  nine accepted boundary combinations, including unchanged output on rejection.
  Existing codec tests are unchanged; the new test TU is registered normally.
- **Current recorder integration**, local `de48a1d`, freshly compiled actual
  EventRecorder and the parser tests, then passed **parser 2/0 + lifecycle 10/0**,
  exit zero. Unchanged lifecycle-test and JUCE/helper objects were reused after
  source/blob and compiler checks; the failed fresh test-TU compile is preserved
  separately. This is bounded core integration, not a full processor/host build.
- **CI repairs**, published in #40 at `da07ddf`, restore native Git Bash fixture
  execution on Windows and prevent shell-startup errors from appearing as expected
  release rejection. The temporary external Windows skip is superseded; its commit
  remains in ancestry. Focused release-source **20/20**, crash diagnostics **14/14**,
  reconciled candidate tooling **145/145** all passed. The debugger adapter preserves
  the original failure and attempts one bounded replay; successful replay never
  clears failure. Actual signal and process-cleanup regressions passed.
- Final local parser integration passed **145/145 tooling in 4.765 s**, 362 stable
  parameter IDs, completeness zero failures/six existing exemptions, layout and
  i18n freshness (3,243 keys). No format, parameter, DSP or golden change was made.

## Exact gates and unresolved limits

#43's Linux job 143981483654 passed **1,726 native / 126 Python / GUI lifecycle 1/1**;
Linux/Windows builds and CI gate remain unfinished. That run used earlier base
`3c670e1`. #44 preflight/change detection passed; unit job 144015969151 is queued.
No current candidate native/sanitizer/platform result exists yet. Independent worker
reviews are complete; no GitHub review was submitted and no branch protection was bypassed.

Older [run 47020979661](https://github.com/djshellshoxxx/gapfill/actions/runs/47020979661)
at `d1f9c8c` passed both sanitizer jobs and all four platform builds, but failed two
full-QA rows. Windows passed 1,722 native tests and failed four WSL-based Python fixtures
(now repaired, actual hosted Windows execution pending). Linux MIDI-OFF passed 1,723
native/126 tooling, then pluginval 1.0.4 printed SUCCESS and exited -11/SIGSEGV with
seed `0x7914a01`, strictness 10/in-process. No backtrace established the cause. The
GlobalSettings repair addresses a plausible hazard; qualify the repaired GapFill
source with pluginval 1.0.4 and preserve failures even when replay succeeds. GDB is installed by the new
Linux workflow; local debugger/ptrace and X11 socket use were unavailable.

Historical `ae87910a32ebe24c2c9f8e1758b4ce7d5e866642` passed all 17 jobs in
[run 44267822342 attempt 2](https://github.com/djshellshoxxx/gapfill/actions/runs/44267822342),
including eight assurance rows and 300-second soak. It does not qualify later changes.
StateCompat002's historical release-render fingerprint is unverified for the local
Clang/platform; checked-in Golden comparisons passed.

Full incremental rebuild at combined local `945dd7e`, tree `c1de9cf`, was killed in
unchanged Strings.cpp even after verified temporary PCH bypass. No current full binary
was produced. The surviving full executable SHA256
`7bf6eec4410f83e824dd1816bcb91d6689f4fad967d1c208be6033ca9e4ca91a` belongs to
`e9c8092`; never relabel it as new source. Stop repeating heavy builds until resources
improve. An earlier host restart removed the first `6e0e282` build/logs; its recorded
results remain historical. Later recovered evidence is saved in the workspace.

Real DAW/hardware use, listening, screen readers, visual acceptance, long soak and
signing/notarization remain unverified. The feature freeze remains except approved
F-G01. F-L20, F-X06 cross-process co-operation, F-M03 editor growth and MIDI Program
Change remain post-1.0. Preserve parameter IDs/order, plugin identity, formats,
fixtures and goldens. No beta2 release was published. Deferred branches/backups stay
under the existing `docs/progress/P2-branch-dispositions-20261104.md` disposition ledger.

## Commands, evidence and publication

Run normal tooling from the chosen checkout:

```bash
python3 -m unittest discover -s tools -p 'test_*.py'
python3 tools/validate_repo.py
python3 tools/audit/completeness_audit.py
python3 tools/check_layout_literals.py
python3 Source/features/i18n/build_catalog.py --check
```

The workspace is `/workspace/scratch/2e641817c806`. Persistent evidence is under
`native-lifecycle-validation/` (full e9c8092 results; `global-settings/no-pch/`;
`integrated-945dd7e/` failed build; `event-parser-integrated/` current recorder proof),
`ci-diagnostics-d1f9c8c/`, and `event-parser-{red-f6336bb,green}.log`.
The current bounded recorder binary is
`/tmp/gapfill-event-parser-integrated-2e641817c806/event-recorder-tests`; its manifest
records reused objects and exact current-source proof. Temporary paths may be lost.

For a necessary full rebuild only after resources improve, source
`native-lifecycle-validation/env.sh`, then run
`cmake --build /tmp/gapfill-clang-build-2e641817c806 --target GapFillTests --parallel 1`.
Keep source frozen while compiling. All original TUs/definitions must remain; the
only PCH configuration is temporary. Select `EventRecorderLifecycle` explicitly:
`Events` does not select that group. The full target now also registers the new
GlobalSettings and parser test files; no current full-build pass is claimed.

Shell push has no credential; the GitHub Git-data connector published guarded refs.
Always re-read the live head, preserve concurrent work, verify exact remote tree
identity and use expected-head updates. Never force-push, create a fourth PR, borrow
old qualification, or suppress a failed validator exit. No runs were cancelled by
this continuation; cancellation/browser capabilities were unavailable.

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
