# Status update (2026-12-02)

Continue the existing release candidate `integration/gapfill-release-20261116`,
[PR #40](https://github.com/djshellshoxxx/gapfill/pull/40). Commit IDs below identify
inspected source checkpoints. Fetch live refs and current checks before acting;
later documentation or source commits can move a branch.

## Consolidation and published fixes

- Reviewed CI/ledger updates were published through existing #40 at
  `da07ddf7bf4b441dddb0031984b9e2920ce5df30`, exact tree
  `0208688467f9641ae4cb482f1858be726e63dd4d`, verified against local `0f7db45`.
  Parent `6d5caf1` preserves the concurrent worker's history. Push assurance run
  [47037984457](https://github.com/djshellshoxxx/gapfill/actions/runs/47037984457)
  and PR run 47037991728 were queued/pending when first inspected; no pass is claimed.
- Previously qualified source `ae87910a32ebe24c2c9f8e1758b4ce7d5e866642` passed all
  17 jobs in [run 44267822342, attempt 2](https://github.com/djshellshoxxx/gapfill/actions/runs/44267822342),
  including all eight native, sanitizer and performance/300-second-soak assurance rows.
  The older macOS failures are historical for that source. Windows strictness-10
  Editor Automation also completed successfully; issue #13's original cause is unproven.
- Independently reviewed [#42](https://github.com/djshellshoxxx/gapfill/pull/42)
  merged at `d1f9c8c39dfa37dbe24988c265c81703200d7905`; its 15 release-source
  regressions passed. Missing/skipped/failed/foreign-commit assurance cannot qualify a release.
- Published #40 source checkpoint `3c670e1e98f8ef8a3236595cab3aacfb9aa2f4ac`
  retains master branding `fc1e12a` and matches local `8d88be5` (tree prefix `6e9a492`).
  #32/#35/#36/#37/#38/#39/#41 were already absorbed; do not reapply their work.
- Another worker advanced #40 to `6d5caf170df6a8bbbece98418239405ad4d2e597`
  during publication. The expected-head guard stopped the write. This update preserves
  both external commits in history: `f8c1197` changes GlobalSettings to a weak shared
  slot so the last holder flushes and destroys it, and `6d5caf1` temporarily skipped
  the Windows release-shell fixtures. Independent review approved the lifetime fix
  and replacing that temporary skip with the tested native Git Bash harness; no unique
  external implementation was discarded. Actual plugin unload qualification remains open.
- [#43](https://github.com/djshellshoxxx/gapfill/pull/43), source checkpoint
  `6f14bec6ad322291ed4e73b9d11e3d9b5c8ada80`, preserves `wetSolo`, `wetBusMainMode`
  and `wetBusLevel` when legacy/sparse presets omit routing nodes. It is ready for review.
- [#44](https://github.com/djshellshoxxx/gapfill/pull/44), source checkpoint
  `e90d6a97c225e1b0eadaf6fd47134753d79e68ff`, preserves complete host callback
  lengths in capture/replay, bounds replay storage and corrects tempo-aware health
  tracking. It is ready for review and stacked on #43.
- The existing recorder follow-up also contains reviewed parser repair `705277d`
  (integrated locally as `de48a1d`). Comparing an unsigned record index with a
  signed-narrowed value previously let high-bit indexes bypass the declared count.
  One unsigned comparison fixes this while preserving formats 1-3 and the inclusive
  terminal-command boundary. Two new native tests cover 21 format/boundary cases:
  baseline 1 pass/1 fail at block 2147483648, repaired 2/0. Existing codec tests,
  parameter IDs, DSP and serialized formats are unchanged.

Both fixes passed independent source review and actual native failing-before/passing-after
checks. Shell push lacked a credential; the connected GitHub Git-data API published
these branches and exact remote trees were verified. Publication is separate from qualification.

## Verified native results

The repaired local source `6e0e282f1a7f76488e929ec0a999ca1602418f40` has tree
`b50a45cec64b23cc0a54ecfb258eb751e8e11ded`, identical to local `185c027` and
published #44 source `e90d6a9`. All seven selected native runs exited zero:

| Filter | Passed | Failed |
|---|---:|---:|
| WetOut | 17 | 0 |
| Events | 51 | 0 |
| WetBus | 25 | 0 |
| StateQa | 7 | 0 |
| StateCompat | 12 | 0 |
| Transport | 55 | 0 |
| Golden | 12 | 0 |

These are **179 passing executions covering 175 distinct tests**; filters match
both group and test names. The baseline `4590ea1` had WetOut 15/2 and Events 47/3,
reproducing the intended defects. The repaired runs used Clang 19.1.7,
`MIDI_OUT=ON`, diagnostic `-O0 -g0 -DNDEBUG` and `-ffp-contract=off`; the full native
executable retained all original translation units and tests, with a temporary local PCH.
The later integrated lifecycle source `e9c809275f6f2f8c53a34d76267fcd07ab327c33`,
exact tree `280e4d815ff3daecbc2382b1b2da6cd9f1049084`, also rebuilt successfully.
Actual processor busy-save 1/0, EventRecorderLifecycle 10/0, Events 52/0, Health 26/0
and Golden 12/0 all exited zero through teardown: **101 passing executions / 99 distinct
tests**, without signals, timeouts or UNVERIFIED notices. The source freeze is released.
These results are preserved under `native-lifecycle-validation/` in the workspace.
Health included a headless presentation layout test; no native window, screenshot
or interactive Record-button acceptance is claimed.

A host restart after the earlier `6e0e282` runs removed their temporary logs,
executable, build and toolchain. Those historical outcomes remain preserved in tool
output. The later `e9c8092` rebuild recovered the environment, and its evidence is
saved in the workspace as described above.

**Compatibility caveat:** the StateCompat002 historical release-render fingerprint
is unverified for this Clang/platform combination. All checked-in Golden comparisons
passed. Selected diagnostic runs do not replace the full supported-platform release matrix.

Independent actual-source validation of the external GlobalSettings repair also
completed. Tests-only `96d0d6637ef0fd348e53ddb44ead68638bb200a2` failed the unchanged
new regression at `observer.expired()` (0/1, exit 1). Production source `f8c1197`
passed 1/0 and exited zero through teardown, including reloading the persisted value.
The bounded harness compiled actual GlobalSettings, SafeXml, XmlLimits and TestFramework
sources against the existing pinned JUCE core/events/data_structures objects; it used
no mocked persistence. Exact commands, source/object hashes and logs are under
`native-lifecycle-validation/global-settings/no-pch/`. This proves the lifetime and
persistence contract, not the original pluginval crash attribution. A full incremental
native rebuild was killed twice in unchanged `Strings.cpp` amid low shared memory;
those failed builds are recorded separately and are not counted as passing runs.
One further bounded attempt on the combined tree `c1de9cff5b6dc04aa6945d326fa3904762fe4c56`
at local `945dd7e` also ended with compiler termination in Strings.cpp, even with
that file excluded from the temporary PCH. All 536 translation units and original
test definitions remained present. No test was run against a stale executable;
the surviving binary belongs to the earlier `e9c8092` build. Source review and
bounded regression proof remain valid; full integration still needs build resources.

A separate bounded recorder integration at local `de48a1d` freshly compiled the
current EventRecorder and parser tests, then passed parser 2/0 plus lifecycle 10/0,
exit zero (12 tests total). The unchanged lifecycle test object and JUCE/helper
objects were reused after source/blob and compiler-definition checks; a new attempt
to compile that unchanged test had been killed and is preserved separately. This
is actual current recorder code, not the stale full processor executable. Evidence
and object hashes: `native-lifecycle-validation/event-parser-integrated/`. It does
not replace full processor, host or platform qualification.

## Tooling and outstanding qualification

The final local lifecycle tree at `e9c8092` passed all 126 Python tooling tests in
3.224 seconds, validation of 362 stable IDs, completeness with zero failures/six
existing exemptions, layout and i18n freshness (3,243 keys, no stale outputs).
The earlier callback/replay tree passed 126/126 in 2.456 seconds with 3,241 i18n keys.
Packaging fixtures, CI/build
helpers, four strict-warning C++ helpers and syntax checks also passed during this continuation.
The earlier 125/126 tooling run is historical; the separate nightly tooling run remains
19/20 because the GPG fixture could not create its socket. Xvfb sockets were also
blocked in that runtime. A later ordinary Unix-socket bind still returned EPERM.

The Windows release-harness follow-up at source `13a078f` fixes the WSL/Git Bash
selection error described below. It verifies native MSYS Bash, binds the actual
Python interpreter, uses offline shell functions and paths containing spaces, and
requires fixture startup plus the intended rejection reason. Independent source
review and execution passed all 20 release-source tests; full tooling discovery
passed 131/131. The production release gate is unchanged. Hosted Windows execution
of the repair remains required.

The combined CI follow-ups, reconciled with external source `6d5caf1`, passed
**145/145 Python tooling tests** in 4.395 s, with independent execution of the 20 release-source and 14 crash
diagnostic tests. The diagnostic adapter preserves the original failed row and makes
one bounded GDB replay with the observed seed and unchanged validation coverage.
Pidfd-based cleanup covers timeout and normal/error debugger exits. Actual child
process regressions proved that SUCCESS followed by SIGSEGV remains failed, and that
remaining inferiors are stopped without changing the debugger's exit code.
The later local combination of routing, replay, lifecycle, settings and CI work at
`945dd7e` / tree `c1de9cf` also passed 145/145 tooling tests in 4.894 s, with a fresh
3,243-key i18n inventory. Its native rebuild limitation is recorded above.
The final parser integration `de48a1d` passed 145/145 tooling tests in 4.765 s;
362-ID validation, completeness, layout and i18n freshness also passed.

PR #43's [Linux full-unit job](https://github.com/djshellshoxxx/gapfill/actions/runs/47023657818/job/143981483654)
passed 1,726 native tests, 126 Python tests and its GUI lifecycle selection. Linux and
Windows builds plus the aggregate CI gate remain pending. #44 preflight and change
detection passed; its full Linux unit job remains queued.
This #43 run used base `3c670e1`, so it does not qualify the newer candidate changes. In the older
[d1f9c8c run 47020979661](https://github.com/djshellshoxxx/gapfill/actions/runs/47020979661),
Windows passed 1,722 native tests but failed four Python tests because unqualified
`bash` selected WSL without a distribution. One negative test also falsely accepted
that startup failure; the harness follow-up repairs both defects.

Linux MIDI_OUT=OFF passed 1,723 native and 126 tooling tests, but pluginval 1.0.4
printed SUCCESS and then exited -11 (SIGSEGV), seed `0x7914a01`, under strictness 10
in-process validation. The responsible plugin or validator code is unproven; no
backtrace was present. The separately reviewed `f8c1197` lifetime repair addresses a
plausible plugin-side teardown hazard, but it has not yet been shown to resolve this
specific signal. This remains a release blocker until the repaired source is qualified.
Targeted evidence is in `ci-diagnostics-d1f9c8c/` in the workspace. Other job conclusions
must be refreshed; macOS Intel, ASan/UBSan, TSan and all four platform builds
subsequently passed for that older commit. Its two known QA failures still prevent
qualification. No new complete qualification is claimed. Merge #43, retargeted
#44 and the separate lifecycle slice through #40 only when their checks pass, then
qualify the final candidate SHA before #40 can merge into master.

## Published follow-up and release limits

The reconstructed recorder start/stop repair is committed locally at
`781978238ba91f836a676de631eeca77df9ca2f9` and published as
`673a182bd70e51b6c549071129797afd521105cd` on
`codex/fix-recorder-lifecycle-20261202`, parent #44 source `e90d6a9`. Remote tree
`280e4d815ff3daecbc2382b1b2da6cd9f1049084` exactly matches the local source.
Independent review approved that exact reconstruction; 13 Python i18n/native-QA
tests passed in 0.915 s and the diff check passed. A fresh GCC 14 core-only
harness on this exact recovered tree passed all 10 `EventRecorderLifecycle` tests,
exit zero, using actual recorder/codec/test sources and pinned JUCE `91ad83a` with
strict warnings. The fresh fully instrumented GCC 14 TSan harness also passed
10/10, exit zero with no reports; pinned JUCE core and actual recorder/codec code
were instrumented. Syntax-only checks passed for `Diagnostics.cpp`, `health/Gui.cpp`
and the complete `TestEvents.cpp`. Actual processor busy-save/restart and the integrated
native selections subsequently passed at `e9c8092` as recorded above; interactive GUI
and hosted platform qualification remain pending. The `Events` substring
filter does not select `EventRecorderLifecycle`. No fourth PR was opened because
#40/#43/#44 occupy the cap.

This fresh 10/10 result qualifies the recovered core harness at the exact published
tree; it is separate from the historical pre-restart 10/10 on lost uncommitted source.
New native/TSan build and runtime logs are preserved in the workspace. Hosted
platform and interactive GUI verification are still required. The validator
evidence-collection repair is included in this candidate update; it does not fix or
qualify the original crash. An actual local debugger experiment was blocked by
PTRACE_TRACEME returning EPERM, and no bypass was attempted. No runs were cancelled by this continuation:
the connector lacks cancellation and both browser options are unavailable. Older
#40/#44 runs were already cancelled when inspected; current #43/#44 runs must continue.

Transport-validity/state-change recording, STATE-GRAPH and CORE-CALLBACK follow-ups
remain open. Real DAW/hardware use, listening, screen readers, visual acceptance,
long soak and signing/notarization remain unverified. The feature freeze and
post-1.0 exclusions remain in force. No beta2 release has been published by this
continuation. See [HANDOFF.md](HANDOFF.md) and [CONSOLIDATION_PLAN.md](CONSOLIDATION_PLAN.md)
for the next execution; the sections below retain historical evidence.
---

# Historical status update (2026-11-16)

Current candidate: `integration/gapfill-release-20261116`, draft PR #40. See
[HANDOFF.md](HANDOFF.md) for the native QA failure evidence, repairs and next steps.

Ordinary Windows/macOS/Linux builds and validators passed at `43c1c6f`; full
assurance did not. This continuation repairs XML recursion bounds, disabled-mode
MIDI pass-through and platform QA issues. It adds Glitch capture coverage and
progress diagnostics without relaxing the long-running test requirements.

109 local tooling tests pass. Native execution of the new head and real-host
acceptance are still pending; macOS co-op/editor lifecycle timeouts block release.
No beta2 release or merge has been performed. The historical results below describe
older heads and must not be treated as acceptance of the current candidate.

---

# Status (2026-11-07)

Branch `claude/zealous-gauss-7b4omr` (PR #39, base #36 head `1c94ce4`). Evidence-based; nothing here is host-verified.

## Verified locally (Linux, GCC 13.3, Release, Xvfb)

| Check | Result |
|---|---|
| #36 head + `-ffp-contract=off`, built with `-march=x86-64-v3` (FMA, like the CI runners) | full suite 1674 passed, 0 failed; the 4 CI failures (MacroExt, StateQa, WetBus, StateCompat002) pass |
| Standalone repro of the snapping arithmetic | `-march=x86-64-v3` reproduces the CI values; `-ffp-contract=off` restores 50 / 0 |
| This branch, full suite before the range-interval fix | 1702 passed, 2 failed (StateQa, StateCompat002: glitch defaults drifted on resave) |
| This branch after the fix | GlitchDsp + GlitchPlugin 31/31, StateQa 6/6, StateCompat002 5/5 |
| Preflight | validate_repo OK, completeness audit 0 failing, layout literals OK, i18n inventory current, 81 + 35 tool tests OK |

## Not verified

Real DAW hosts, listening tests, Windows/macOS interactive use, screen readers, screenshots of the GLITCH tab,
release ISA baseline of the hosted toolchain (it emits FMA; whether release binaries now require AVX2/FMA is open).

## Completion against the owner's list

See `FEATURE_MATRIX.md` / `feature-matrix.json`. Features B-I are implemented and tested; J is implemented with
screenshots pending; A is pre-existing; release artefacts for the new version are not built (owner approval and
green CI on #36 first).
