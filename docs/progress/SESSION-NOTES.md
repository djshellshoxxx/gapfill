# Session notes (scratch: decisions, working commands, pitfalls)

Read this before re-deriving anything. Newest first inside each section.

## Decisions

- 2026-12-02 EVENT parser cycle completed: source `705277da0614d0cd05492ca7cf63d286882d8440`
  (local integration `de48a1dee6f18ced31ad859719073ff62e6e76ea`) repairs one signed-
  narrowing bound in fromFileText. Exact-source independent review approved. Native
  baseline `f6336bb` is1pass/1fail atformat1/block2147483648; repaired2/0 across
  12 rejection+9 inclusive terminal cases forformats1-3, preserving output on failure.
  Final delta: EventRecorder.cpp one comparison, TestEventParser.cpp, explain.cmake
  registration. Existing TestEventsCodec.cpp unchanged; no format/DSP/ID change.
  Consolidate into existing recorder-lifecycle branch, not another remote branch/PR.
- 2026-12-02 final bounded integration at `de48a1d` compiled current EventRecorder
  and parser tests; parser2/0+lifecycle10/0 passed, exit0. Unchanged lifecycle test
  and JUCE/helper objects were reused after exact source/blob/compiler checks;
  the failed fresh lifecycle-test compile is preserved in initial-attempt.json.
  Manifest/logs: `native-lifecycle-validation/event-parser-integrated/`; new binary
  SHA25695eced06c114cafd780014b024df1e388b79ba1154a14e76968f93e80d3529e0.
  Actual full tooling145/145 in4.765s; 362 IDs, completeness0/6exempt, layout and
  i18n3243/fresh passed. This is core integration, not full processor/host qualification.
- 2026-12-02 latest hosted snapshot: #40da07ddf push47037984457 queued, PR47037991728
  pending. #43 native/preflight passed, Linux/Windows builds/gate queued or absent.
  #44 preflight/change detection passed; unit144015969151 queued. Older d1 ASan/UBSan
  now SUCCESS (artifact15684754823), as are both sanitizers and all four platform builds.
  Only the known Windows harness and Linux pluginval QA jobs failed; no new failure.
- 2026-12-02 CI/ledger publication completed on existing #40:
  `da07ddf7bf4b441dddb0031984b9e2920ce5df30`, parent `6d5caf1`, exact remote tree
  `0208688467f9641ae4cb482f1858be726e63dd4d` matches reviewed local `0f7db45`.
  Push assurance run47037984457 and PR run47037991728 initially queued/pending.
  PR body now separates actual local proof from pending qualification. No new PR.
- 2026-12-02 combined local integration at `945dd7e` (history-only merge `d1231ff`,
  same tree `c1de9cff5b6dc04aa6945d326fa3904762fe4c56`) passed145/145 tooling in
  4.894 s and i18n3243 keys/fresh. The final bounded full-build attempt retained all
  536TUs/definitions but was killed in unchanged Strings.cpp even without its temporary
  PCH, exit1 after15.27s. No new native tests ran; surviving binary SHA2567bf6eec...
  still belongs to `e9c8092`. Evidence: `native-lifecycle-validation/integrated-945dd7e/`.
  Do not retry heavy builds until resources improve or relabel a stale executable.
- 2026-12-02 independent GlobalSettings red/green complete: unchanged new GF_TEST
  against tests-only `96d0d6637ef0fd348e53ddb44ead68638bb200a2` fails0/1 at
  `observer.expired()`, exit1; production `f8c1197` passes1/0, reloads the saved
  value and exits0 through teardown. Bounded harness compiles actual settings,
  SafeXml/XmlLimits/TestFramework and links existing pinned JUCE core/events/data_structures
  objects, no mocks. Peak compile/link child RSS~215MiB. Exact source/object hashes,
  commands and logs: workspace `native-lifecycle-validation/global-settings/no-pch/`.
  Full incremental compilation was killed twice in unchanged Strings.cpp under low
  shared memory; no full build or plugin unload pass is inferred. Root source freeze
  at `96d0d66` is released. The specific hosted SIGSEGV still needs qualification.
- 2026-12-02 concurrent worker reconciliation: candidate advanced from `3c670e1` to
  `6d5caf170df6a8bbbece98418239405ad4d2e597` while publication was prepared. The
  expected-head guard stopped the write before mutation. Preserve both external
  commits in history: GlobalSettings weak-slot lifetime repair `f8c1197` and the
  temporary Windows release-fixture skip `6d5caf1`. Independent review approved the
  lifetime contract and replacing only the skip with `13a078f`'s portable harness.
  Reconciled local source `7b2da0a` passed 145/145 Python tooling tests in 4.395 s,
  362-ID validation, completeness (zero failures/six exemptions), layout and i18n
  freshness (3,239 keys). Actual plugin unload qualification remains required.
- 2026-12-02 hosted refresh: #43 Linux full-unit job143981483654 passed native1,726/1,726,
  Python126/126 and GUI lifecycle1/1. Linux/Windows builds and CI gate remain pending;
  #44 preflight/change detection remain queued. #43 ran against older base `3c670e1`.
  In older full-assurance run47020979661, macOS Intel subsequently passed native1,722,
  Python126, lifecycle1, performance22, pluginval and CLAP; TSan passed. ASan/UBSan
  still executes tests, with no reported outcome. No additional distinct failed job
  was found, and none of these results qualifies the final combined candidate.
- 2026-12-02 CI follow-ups consolidated into this candidate update: Windows harness
  source `13a078f` and validator diagnostic source `de924b9`, independently reviewed.
  Combined Python discovery: 145/145 passed in 4.265 s; focused release-source 20/20
  and crash-diagnostic 14/14 independently executed. Real subprocess tests preserve
  SUCCESS-then-SIGSEGV failure despite successful diagnostic replay and prove child
  cleanup after timeout or debugger exit 0/7. One bounded GDB replay retains original
  validation options/seed and uses pidfds for safe cleanup; no original failure is
  suppressed. Actual GDB/pluginval reproduction remains hosted-only: local ptrace
  returned EPERM and debugger/validator tools were unavailable; no bypass attempted.
- 2026-12-02 integrated lifecycle native verification completed on `e9c8092`, exact tree
  `280e4d815ff3daecbc2382b1b2da6cd9f1049084` = published `673a182` / local `7819782`.
  Full 535-TU Clang build passed. Actual processor busy-save 1/0, lifecycle 10/0,
  Events 52/0, Health 26/0, Golden 12/0: 101 passing executions / 99 distinct tests,
  all exit zero through teardown, no signals/timeouts/UNVERIFIED. Health's presentation
  layout case passed headless; no native window/screenshots or interactive GUI claim.
  Source freeze released. Durable results, logs and env.sh: `native-lifecycle-validation/`
  in the workspace. Do not repeat this verification merely to resume the task.
- 2026-12-02 Windows CI blocker diagnosed: d1 job143964677426 passed 1722 native tests
  but four release-source Python cases selected WSL Bash, producing 122/126. One negative
  case falsely passed startup failure. Source `13a078f` verifies native Git Bash/MSYS,
  binds the actual Python interpreter, uses shell-function fixtures and spaced paths,
  and requires startup plus the intended rejection reason. Production release gate
  unchanged; independent review/20 focused tests passed, 131 tooling tests passed.
  Publish this CI-only follow-up through #40; hosted Windows validation is still required.
- 2026-12-02 Linux validator blocker diagnosed: d1 job143964677365 passed 1723 native
  and 126 tooling tests, then pluginval1.0.4 printed SUCCESS and exited -11/SIGSEGV,
  seed0x7914a01, strictness10 in-process. No stack was captured; plugin-versus-validator
  cause remains unproven. Preserve failure even if diagnostic replay passes. Bounded
  GDB evidence collection is now implemented as recorded above; original hosted evidence is
  in workspace `ci-diagnostics-d1f9c8c/` (artifacts15682469202/15683018447).
- 2026-12-02 native repaired-source validation: `6e0e282f1a7f76488e929ec0a999ca1602418f40`
  has exact tree `b50a45cec64b23cc0a54ecfb258eb751e8e11ded`, equal to `185c027` and
  published #44 source `e90d6a9`. All seven filters exited zero: WetOut 17/0, Events 51/0,
  WetBus 25/0, StateQa 7/0, StateCompat 12/0, Transport 55/0, Golden 12/0. This is 179 passing
  executions/175 distinct tests because filters match group/name. Baseline `4590ea1`
  reproduced WetOut 15/2 and Events 47/3. Clang 19.1.7, MIDI_OUT=ON, diagnostic
  `-O0 -g0 -DNDEBUG -ffp-contract=off`, local PCH only; all original TUs/tests retained.
  StateCompat002 historical release-render fingerprint remains unverified for this
  Clang/platform; all checked-in Golden comparisons passed. These results remain tied to `6e0e282`.
- 2026-12-02 source checkpoints (fetch live refs; do not treat them as permanent heads):
  #42 merged at `d1f9c8c39dfa37dbe24988c265c81703200d7905` after independent review/15 tests;
  published #40 branding checkpoint `3c670e1e98f8ef8a3236595cab3aacfb9aa2f4ac` matches local
  `8d88be5` and retains master `fc1e12a`. #32/#35/#36/#37/#38/#39/#41 already absorbed.
  Shell push lacked a credential; connected GitHub Git-data API publication succeeded and
  exact remote trees were verified. Expected-head guards remain required for subsequent writes.
- 2026-12-02 #43 routing (`6f14bec6ad322291ed4e73b9d11e3d9b5c8ada80`) and stacked #44
  callback/replay (`e90d6a97c225e1b0eadaf6fd47134753d79e68ff`) are READY FOR REVIEW with
  independent review and native red/green complete. #43 preflight last passed, unit queued;
  #44 last had no jobs. Publish ledger through #40 before final functional merges; after
  required checks, #43 -> #40, retarget #44 -> #40, full exact-SHA assurance, then #40 -> master.
- 2026-12-02 final local lifecycle tooling: root `e9c8092`, exact tree `280e4d8`,
  passed all 126 Python tooling tests in 3.224 s; 362 stable IDs validated, completeness
  0 failures/6 exemptions, layout passed and i18n 3,243 keys/no stale outputs.
- 2026-12-02 earlier tooling: combined tree `185c027` passed 126/126 Python tests in 2.456 s,
  validation 362 stable IDs, completeness 0 failures/6 existing exemptions, layout and
  i18n 3,241 keys/no stale outputs. Earlier 125/126 plus isolated provenance-test pass is
  historical; original transient Git error/timeout detail unavailable. Separate nightly
  tooling remains 19/20 with GPG socket failure. Packaging, CI/build helpers, four strict-warning
  C++ helpers and syntax passed. Xvfb sockets were blocked before the restart; post-restart availability and manual acceptance are unverified.
- 2026-12-02 qualification: [run 44267822342 attempt 2](https://github.com/djshellshoxxx/gapfill/actions/runs/44267822342)
  passed all 17 jobs at `ae87910a32ebe24c2c9f8e1758b4ce7d5e866642`, including native/sanitizer/soak.
  Later [run 47020979661](https://github.com/djshellshoxxx/gapfill/actions/runs/47020979661) on
  `d1f9c8c` has failed Full QA Linux MIDI_OUT=OFF and Windows jobs; diagnosis and repair
  state are recorded above. macOS ARM and Linux MIDI_OUT=ON passed, as did the previously observed
  Linux full unit tests and performance/300-second soak. Refresh remaining conclusions;
  no new full qualification claimed.
- 2026-12-02 active `recorder_lifecycle` assignment: reconstruction is committed locally as
  `781978238ba91f836a676de631eeca77df9ca2f9` and published at
  `673a182bd70e51b6c549071129797afd521105cd` on `codex/fix-recorder-lifecycle-20261202`,
  parent #44 source `e90d6a9`. Verified remote tree `280e4d815ff3daecbc2382b1b2da6cd9f1049084`
  equals the local reconstruction. Independent exact-source review approved; 13 Python
  i18n/native-QA tests passed in 0.915 s, diff check passed, MODULES table corrected.
  Fresh GCC 14 core-only harness passed 10/10 `EventRecorderLifecycle`, exit zero, at
  exact reconstructed tree `280e4d8`, using actual recorder/codec/tests and pinned JUCE
  `91ad83a` with strict warnings. This is separate from the pre-restart historical 10/10.
  Fresh fully instrumented GCC 14 TSan harness also passed 10/10, exit zero/no reports;
  pinned JUCE core and actual recorder/codecs were instrumented. Diagnostics.cpp, health/Gui.cpp
  and complete TestEvents.cpp syntax checks passed. Actual processor busy-save/restart and
  integrated native selections subsequently passed as recorded above; interactive GUI
  and hosted qualification remain pending. `Events` does not select the
  lifecycle category. No fourth PR. Native/TSan runtime and build logs are in workspace root,
  including `recorder-lifecycle-{native,tsan}-7819782.log`. Do not repeat core/TSan unless source changes.
- 2026-12-02 verified root checkpoint: `e9c809275f6f2f8c53a34d76267fcd07ab327c33`, exact tree
  `280e4d815ff3daecbc2382b1b2da6cd9f1049084`. Full-build recovery and actual processor
  integration completed; the source freeze is released. Engineering worker slices
  are complete; the coordinator owns candidate publication and check-gated integration.
  No runs were cancelled by this continuation:
  the connector lacks cancellation and both browser options are unavailable. Older
  #40/#44 runs were already cancelled when inspected; current #43/#44 must continue.
  Remaining EVENT transport-validity/model-subtree recording, STATE-GRAPH and CORE-CALLBACK stay open.
- 2026-12-02 host restart removed `/tmp`, including native logs/results, executable,
  build/toolchain and the uncommitted lifecycle repair. Workspace and Git history survived.
  Completed native outcomes at `6e0e282` remain preserved in tool output; do not claim the
  former green-results/validation-config JSON or red logs still exist. Earlier GCC Release/O0
  builds were killed; Clang recovery linked the full native executable. Build-action counts
  are not test counts.
- 2026-11-18 P3 TAIL: Tests/features/TestHostTail.cpp has been rewritten and pushed as claude/p3-tail-host-tests
  (stacked on #40). 5 real-processor tests: every card, max-feedback Dub and the all-card cascade, mono,
  44.1/96/192 kHz, the off ramp and concurrent host queries. Measured: Dub max feedback rings 8.36 s and
  reports 18.81 s; all cards ring 10.48 s and report 32.38 s. Mutation (constant 2.5 s) fails 4/5.
  Still open in TAIL: the parallel-return maximum (no parallel return exists yet).
- 2026-11-18: hosted failure details live in run artifacts. Download them with
  `curl -sSL https://api.github.com/repos/djshellshoxxx/gapfill/actions/artifacts/<id>/zip` (works unauthenticated here).
  Repairs are in HANDOFF.md (top table). The F-L11 spec governs input clearing in MIDI-declared builds.
- 2026-11-16 release continuation: #40 remains draft. Native builds/validators at
  43c1c6f passed, but full assurance found Windows state-recursion stack overflow,
  MIDI-ON CC loss, platform test defects and macOS long-test timeouts. Repairs and
  exact evidence are in docs/development/HANDOFF.md. Keep every acceptance gate;
  runtime/compiler fixes and diagnostic progress do not establish a sanitizer pass.
- OWNER 2026-11-07 (session prompt): F-G01 Glitch rack requested; freeze lifted for that package only (DECISIONS 19-21).
- 2026-11-07: hosted-CI failures on #36 = FMA contraction (toolchain emits FMA); fixed by -ffp-contract=off (74bb8ac,
  PR #39). Proof: v3 build of #36 head + fix, full suite 1674/0. See docs/development/STATUS.md and HANDOFF.md.
- OWNER 2026-11-04: (1) i18n cap -> 1 MiB (done on #36). (2) extra branches claude/stoic-brown-92wmta-<theme>
  allowed. (3) F-L20 per-voice formant, F-X06 cross-process co-op, F-M03 editor growth, MIDI Program Change are
  POST-1.0 (doc 13 governs; drop FORMANT/COOP cross-process/F-M03/PC rows from P4). (4) cleanup approved: #27 #33 #11
  closed by the session; the 30 branch deletions must be run by the owner (session proxy: 403 on non-session refs).
- 2026-11-04 P1: audit gaps closed on branch claude/stoic-brown-92wmta (based on integration 2c36731, master cea17ff merged).
  - TAPEXTRA lock = rename fm20.lock -> tapextra.lock (audit keys locks by macro suffix; validate_repo keys by
    header stem and only for headers whose stem == macro, so fm20.h is NOT checked by validate_repo; follow-up:
    rename fm20.h/.cpp -> tapextra.* in a separate refactor PR).
  - L21EXT (fl21_*) and BATTLEV2 (fm18_*) are registered host params with NO engine wiring (CV / BATTLEV2 P4).
    GUI rows drawn disabled (`ControlDef::inactive`, BattleCard reserved row) + ParamInfo "not active yet".
    Flip them on in the package that wires the engine.
  - Help order: Detector MIDI output 1230 -> 1235 (F-M23 doc pins Macros and modulation at 1230).
- i18n: pseudo catalog 270 KB > 256 KiB cap on integration (en 192 KB; +40% pseudo makes the cap unreachable).
  Spec value (doc 12 F-P04, i18n README, Catalog.h, tests) -> OWNER decision. Hidden behind the audit failure
  in #32 preflight because CI step order runs test_completeness_audit first.

- P0 baseline (integration 2c36731 + GCC13 test fix, full suite under Xvfb): 1666 passed, 6 failed:
  Audit.feature_parameters_are_never_randomised, Foundations.help_registry_returns_sections_sorted_by_order,
  ModulationPipeline.opt_in_decision_targets..., ParameterCompatibility.detailed_feature_tail_order...,
  StackBudget.big_objects_stay_small_by_value (engine 105304 > 96 KiB, processor 248368 > 192 KiB),
  Info.every_parameter_has_info. All six addressed on PR #36 (help order, ParamInfo, 3 stale tests, heap-owned
  HoldVoices + LiveControl). #32 CI never reached unit-tests (preflight failed first), so none were visible.
- Doc 12 C9 (no post-66 param randomised) vs F-X01 contract (Random All draws fx01_motion/scatter/tone while
  fx01_mode on): the contract governs; the Audit test encodes both. Flagged to the owner.
- P3 triage: TAIL partial (legacy wired; parallel max unused because no parallel return exists yet; processor
  tests missing: 16 s Dub, off ramp, mono, rates, concurrent queries). EVENT open. STATE-GRAPH partial (Lock only;
  scenes/macros serialisers read live models). CORE-CALLBACK open (diagnostic note, reproducer outside the repo).
- Session may push only claude/stoic-brown-92wmta; P2 (a)/(b) live on local branches p2/ci-speed, p2/build-target-tests.

- 2026-11-04 head of #36 (b95301f, code == d430239): full suite 1674 passed, 0 failed (Xvfb). StateQa
  populated_session_round_trip failed once in an earlier full run (passes alone/per group/full rerun); it now
  prints firstDifference. Treat a recurrence as a real order-dependence bug.
- P3 TAIL ready, unpushed (3-PR cap): local branch p3/tail cfa5422 = Tests/features/TestHostTail.cpp (5 tests,
  all pass; impulse test mutation-checked: dub rings 8.3 s, reports 19 s) + cmake/tests/tailprediction.cmake.
  Push as claude/stoic-brown-92wmta-tail once one of #36/#37/#38 merges. If the container was reclaimed,
  rewrite it from this description.
- Next P3 after TAIL: EVENT (recorder: host callback length + transport flags, versioned; replay > prepared
  block; ReplayPlayHead noPPQ/invalid tempo; incomplete marker for ModelVersions/subtree changes), then
  STATE-GRAPH (serialiser owner table, snapshots for scenes/macros, interleaving test into nightly TSan),
  then CORE-CALLBACK (in-repo reproducer first).

## Working commands
- deps: apt-get install ccache xvfb libasound2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxcomposite-dev
  libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev
- configure: cmake -S . -B build-dev -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
- build+test: JOBS=6 bash tools/dev/build-target.sh build-dev tests -Combinatorial   (16 GB box -> 6 jobs)
- preflight: python3 tools/validate_repo.py; python3 -m unittest tools/test_validate_repo.py tools/test_check_hot_files.py
  tools/test_completeness_audit.py tools/test_qa_matrix.py tools/test_check_layout_literals.py tools/test_x11_test_session.py;
  python3 -m unittest tools.qa.nightly_test tools.test_release_pipeline tools.test_i18n_catalog;
  python3 tools/audit/completeness_audit.py; python3 tools/check_layout_literals.py
- i18n regen: python3 Source/features/i18n/build_catalog.py  (--check to verify)
- absorbed-branch check: merge-tree --write-tree <int-or-master> <branch> == that ref's tree.

## Pitfalls
- Set `CMAKE_BUILD_PARALLEL_LEVEL=1` in the environment before configuring on constrained machines:
  a `-DCMAKE_BUILD_PARALLEL_LEVEL=1` cache entry does not limit JUCE's helper bootstrap.
- `xvfb-run` can return zero despite X-server socket failures in a restricted runtime; require
  `tools/qa/x11_test_session.py` to connect before counting any GUI test as executed.
- Test harness sync: use gftest::TestBarrier/TestSemaphore (Tests/support/TestSync.h), not std::barrier/semaphore
  (Apple libc++ atomic-wait stalls; TSan cannot see futex-based waits).
- Unpaced stress spin loops starve the message thread on <= 3 cores. Yield once per block/sweep.
- Struct `x = {}` on MSVC copies indeterminate padding. Byte-compared structs need named zeroed padding.
- Never edit headers while a ninja build of the same tree runs (ODR-mixed objects segfault); use `git worktree add`.
- Skewed continuous NormalisableRange values drift through save/load: give them an interval.
- Never put `git push` after `;` in a check chain: it runs even when the checks fail (pushed b95301f with a stale INVENTORY).
- Any change to a Source/*.cpp string or line layout needs `python3 Source/features/i18n/build_catalog.py` (INVENTORY line numbers).
- The i18n cap has three copies: Catalog.h, build_catalog.py, cmake/sources/i18n.cmake.
- GuiQa needs a display: run the suite as `xvfb-run -a -s "-screen 0 6000x4000x24" python3 tools/qa/x11_test_session.py <bin>`.
- `pkill -f <pattern>` inside a bash -c whose command line contains the pattern kills itself (exit 144).
- sizeof probe without linking: `template<size_t N,int T> struct Sz; Sz<sizeof(X),1> a;` + -fsyntax-only with the ninja command.
- JUCE/clap-juce-extensions are gitignored clones; a second worktree can symlink them.
- PROGRESS.md is a hot file; hot rule only bites ticket-titled (E-1:, F-L07:) or `feature`-labelled PRs.
