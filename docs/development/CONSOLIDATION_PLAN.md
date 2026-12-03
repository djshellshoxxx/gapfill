# Consolidation plan (2026-12-02)

Continue the existing [#40](https://github.com/djshellshoxxx/gapfill/pull/40) release
candidate. #32/#35/#36/#37/#38/#39/#41 are already ancestors of the previously
qualified `ae87910`; do not reapply them. IDs below identify inspected source
checkpoints; fetch live refs and current checks before every integration action.

## Current order

1. **Completed:** #42's independently reviewed release-assurance gate merged at
   `d1f9c8c39dfa37dbe24988c265c81703200d7905`; 15 targeted regressions passed.
2. **Published checkpoint:** #40 at `3c670e1e98f8ef8a3236595cab3aacfb9aa2f4ac`
   retains master branding `fc1e12a` and matches local `8d88be5` (tree prefix `6e9a492`).
   Connected GitHub Git-data API publication succeeded and remote trees were verified;
   shell Git push had no credential.
3. Published #40 checkpoint `da07ddf7bf4b441dddb0031984b9e2920ce5df30` includes the reviewed Windows release-harness repair,
   validator diagnostics and updated ledger. It preserves external candidate advance
   `6d5caf1`, including reviewed GlobalSettings lifetime fix `f8c1197`, and replaces
   only the temporary Windows test skip with the portable harness. The expected-head
   guard prevented an overwrite. Reconciled tooling passed 145/145 in 4.395 s;
   the unchanged GlobalSettings lifetime/persistence regression failed 0/1 against
   the old strong slot and passed 1/0 against actual `f8c1197` source in a bounded
   real-JUCE harness. This is independent source proof, not plugin unload qualification;
   actual Windows and Linux debugger evidence still need the hosted environment. The final
   source must receive real complete assurance; a docs-only green run is insufficient.
   Its exact remote tree `0208688467f9641ae4cb482f1858be726e63dd4d` matches reviewed
   local `0f7db45`; push assurance run47037984457 was initially queued.
4. [#43](https://github.com/djshellshoxxx/gapfill/pull/43), routing source checkpoint
   `6f14bec6ad322291ed4e73b9d11e3d9b5c8ada80`, is ready for review with independent
   source review and native red/green proof complete. Preflight and Linux full-unit
   tests passed (1,726 native / 126 Python / GUI lifecycle 1/1); Linux/Windows builds
   and CI gate remain pending. This run used base `3c670e1`. After required hosted
   checks pass, merge **#43 into #40**.
5. [#44](https://github.com/djshellshoxxx/gapfill/pull/44), callback/replay source
   checkpoint `e90d6a97c225e1b0eadaf6fd47134753d79e68ff`, is ready for review with
   independent review and native red/green proof complete. Retarget it from #43 to
   #40 after #43 lands, recheck base/head and required checks, then merge **#44 into #40**.
   Preflight/change detection passed; full Linux unit CI remains queued. Local
   proof is not full hosted qualification.
6. When a PR slot opens, propose the verified lifecycle branch separately, qualify its
   hosted checks and integrate through #40. Preserve both nightly TSan selection and
   the new Linux debugger dependency when updating its base.
   The same recorder follow-up now includes the independently reviewed unsigned
   parser-bound repair `705277d`, integrated locally as `de48a1d`: native red1/1,
   green2/0 across 21 cases, then current recorder integration parser2/0+lifecycle10/0.
   It also passed145/145 tooling and invariant checks. Consolidate these related
   recorder fixes in the existing branch; no extra remote branch or fourth PR.
7. Require complete native/sanitizer/soak assurance on the **final candidate SHA**,
   resolve any real failures, then merge **#40 into master**. Do not borrow old-head,
   ordinary PR or docs-only success. Preserve manual acceptance and signing requirements;
   this continuation does not publish a release.

The native-tested repaired source `6e0e282f1a7f76488e929ec0a999ca1602418f40` has
exact tree `b50a45cec64b23cc0a54ecfb258eb751e8e11ded`, equal to local `185c027` and
published #44 source `e90d6a9`. Seven native filters passed (179 executions/175
distinct tests). StateCompat002's historical release-render fingerprint remains
unverified for this Clang/platform; checked-in Golden comparisons passed.
These runs completed before a host restart removed their `/tmp` executable,
toolchain/build and logs; tool output preserves results at the recorded source.

The earlier [run 44267822342 attempt 2](https://github.com/djshellshoxxx/gapfill/actions/runs/44267822342)
passed all 17 jobs at `ae87910`. Later [run 47020979661](https://github.com/djshellshoxxx/gapfill/actions/runs/47020979661)
on `d1f9c8c` has failed Full QA Linux MIDI_OUT=OFF and Windows jobs. Windows native
tests passed; its release-shell fixture selected WSL and failed four Python cases.
The reviewed `13a078f` harness repair passed 20 focused / 131 tooling tests locally;
actual Windows execution remains pending. Linux native/tooling tests passed, but
pluginval printed SUCCESS then exited -11, with no backtrace; root cause is unproven.
The reviewed external GlobalSettings lifetime repair addresses a plausible hazard
and still requires actual validator qualification. macOS ARM/Intel, TSan and Linux MIDI_OUT=ON passed, as did the previously observed
Linux full unit tests and performance/300-second soak. ASan/UBSan and all four
platform-build jobs subsequently passed for that older commit.
Refresh remaining conclusions;
neither run establishes qualification of the final integrated head.

`recorder_lifecycle` owns the reconstructed repair committed locally at `781978238ba91f836a676de631eeca77df9ca2f9`
and published as `673a182bd70e51b6c549071129797afd521105cd` on
`codex/fix-recorder-lifecycle-20261202`, parent #44 source `e90d6a9`. Verified tree
`280e4d815ff3daecbc2382b1b2da6cd9f1049084` matches the local reconstruction. Exact-source
review approved it and 13 Python i18n/native-QA tests passed; no fourth PR was opened.
The fresh GCC 14 core-only harness at this exact tree passed 10/10
`EventRecorderLifecycle` tests, exit zero, using actual sources and pinned JUCE
`91ad83a` with strict warnings. This is new proof, separate from the historical
pre-restart 10/10. The fresh fully instrumented GCC 14 TSan harness also passed
10/10, exit zero/no reports, with JUCE core and actual recorder/codecs instrumented.
Diagnostics, health GUI and complete TestEvents syntax-only checks passed. The earlier
local lifecycle checkpoint `e9c809275f6f2f8c53a34d76267fcd07ab327c33`,
exact tree `280e4d8`, and full rebuild/integration verification completed: processor
busy-save 1/0, lifecycle 10/0, Events 52/0, Health 26/0, Golden 12/0; 101 executions /
99 distinct tests, every process exited zero through teardown. The source freeze is
released. Interactive GUI remains pending. Do not repeat completed
core/TSan baselines unless source changes; `Events` does not select this category.
The subsequent combined settings/CI tree `c1de9cf` at local `945dd7e` passed 145/145
tooling tests, but its full native incremental build was killed in unchanged
Strings.cpp even with temporary PCH bypass. No current native binary was produced;
the successful earlier `e9c8092` binary must not be relabeled as the new source.
That earlier `e9c8092` tree passed 126/126 tooling tests in 3.224 s, 362-ID validation,
completeness with zero failures/six exemptions, layout and i18n freshness (3,243 keys).
Preserve the published branch until a PR slot opens. The bounded validator diagnostic
adapter preserves the original crash even when replay succeeds; its actual process
cleanup regressions passed, but the plugin/validator root cause remains unresolved.
No runs were cancelled by this continuation: the connector lacks
cancellation and both browser options are unavailable. Older #40/#44 runs were already
cancelled when inspected; current #43/#44 must continue.

The existing `docs/progress/P2-branch-dispositions-20261104.md` remains the branch
ledger. Preserve deferred UI work, `backup/*`, frozen formats/parameters and the
post-1.0 exclusions. See [HANDOFF.md](HANDOFF.md) for ownership and execution details.
---

# Historical consolidation plan (2026-11-07)

Canonical detail: `docs/progress/SESSION-NOTES.md` (P0-P6 plan, owner decisions of 2026-11-04) and
`docs/progress/P2-branch-dispositions-20261104.md` (every stale branch, its SHA and disposition). This file is the
short merge order as of 2026-11-07; re-check live PR state before acting on it.

## Live state (read from GitHub 2026-11-07)

| PR | Head -> base | State | CI |
|---|---|---|---|
| #32 | integration/gapfill-completion-20261031 -> master | draft | preflight only (old run) |
| #36 | claude/stoic-brown-92wmta -> integration | draft, `hot-file-ok` | unit-tests red: 4 float-exactness failures (fixed by the first commit of this branch) |
| #37, #38 | stacked on #36 (CI speed, build-target tests) | draft | red for the same 4 tests |
| #35 | docs prompt -> master | draft | docs-only |
| this branch | claude/zealous-gauss-7b4omr -> claude/stoic-brown-92wmta | draft | pending |

Open PRs exceed the 3-PR cap of doc 13 rule 1; that cap is an owner policy and is reported, not enforced, here.

## Merge order (owner)

1. Land the `-ffp-contract=off` commit on #36 (cherry-pick `build: never contract ...` or merge this PR first).
   It is a one-file build change and makes #36/#37/#38 testable on the FMA-capable runners.
2. Merge #36 -> integration (merge commit), then #32 -> master (merge commit). #37/#38 rebase onto the result.
3. Merge the F-G01 commits of this branch (feature, lifted freeze: DECISIONS 19) after its CI is green.
4. Owner actions still open from 2026-11-04: the 30 approved branch deletions (proxy refuses them for sessions),
   doc 13 decisions 1, 2, 3, 5, and confirming the F-X01 Random All exception.
