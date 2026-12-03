// GapFill
// Copyright © 2026 Sheldon Davidson.
// Licensed under AGPL-3.0-or-later. See LICENSE.
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "PluginProcessor.h"
#include "features/harmonic/psola/PitchSourceRouter.h"

#include "PluginEditor.h"
#include "features/FeatureHooks.h"
#include "features/state/StateSubtrees.h"
#include "features/state/SavedStateCache.h"
#include "features/state/XmlLimits.h"
#include "features/panic/WetSafety.h"
#include "features/wetout/WetOut.h"
#include "features/wetbus/WetBus.h"
#include "features/glitch/GlitchHooks.h"
#include "dsp/SoloLimit.h"
#include "features/state/SafeXml.h"

namespace gapfill
{

static_assert (MeterState::numReasonCounters == numRejectReasons,
               "MeterState::reasonCount must cover every RejectReason");

namespace
{
    constexpr double kMaxLookaheadSeconds = 0.25;
    constexpr double kHistorySeconds      = 6.0;
    constexpr int    kSidechainSilenceSeconds = 3;
    constexpr double kCaptureMinSeconds = 0.5;   // history needed before Capture can latch
}

//==============================================================================
juce::AudioProcessor::BusesProperties GapFillAudioProcessor::makeBuses()
{
    auto props = BusesProperties()
                     .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                     .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                     .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false);

    if (wetbus::isDeclared())
        props = props.withOutput ("Wet", juce::AudioChannelSet::stereo(), false);

    return props;
}

GapFillAudioProcessor::GapFillAudioProcessor()
    : AudioProcessor (makeBuses()),                      // Input, Output, Sidechain (+ the optional "Wet" output, F-L12)
      apvts (*this, nullptr, "GAPFILL", createParameterLayout())
{
    params.connect (apvts);
    pitchSource = std::make_unique<harmonic::psola::PitchSourceRouter>();
    setModelVersions ({}, false);
    bypassParameter = apvts.getParameter ("bypass");
    midiLearn.connect (apvts);
    liveControl.setMidiLearn (&midiLearn);
    liveControl.setEventQueue (&fillEvents);
    engine.setLockPublication (&recipeServices.lockPublication);
    liveControl.setLockEpochReader ([] (void* self) noexcept
    {
        return static_cast<GapFillAudioProcessor*> (self)->recipeServices.lockPublication.currentEpoch();
    }, this);
    liveControl.setPanicHook ([] (void* self) noexcept
    {
        auto& processor = *static_cast<GapFillAudioProcessor*> (self);
        processor.coopMember.cancelGroupScenes();
        processor.panicWet();
    }, this);
    liveControl.scenes().setModelVersionsCommittedCallback ([this] { syncModelVersions(); });
    liveControl.setGroupSceneCancelReader ([] (void* self, std::uint8_t group) noexcept
    {
        return static_cast<GapFillAudioProcessor*> (self)->coopMember.groupCancelGeneration (group);
    }, this);
    liveControl.setFeatureCommandSink ([] (void* self, const Command& command) noexcept
    {
        static_cast<GapFillAudioProcessor*> (self)->dispatchFeatureCommand (command);
    }, this);
    recipeHistory.setChangeCallback ([] (void* self) noexcept
    {
        static_cast<GapFillAudioProcessor*> (self)->publishRecipeTargets();
    }, this);
    publishRecipeTargets();
    explainState.attach (*this, apvts);
    fillEvents.setTap (&explainState.recorder);

    for (const auto& id : allParameterIDs())
        apvts.addParameterListener (id, this);

    randomSource.setSeedRandomly();
    savedStateCache = std::make_unique<state::SavedStateCache>();
    juce::MemoryBlock initialState;
    getStateInformation (initialState); // establish a valid fallback before a host's first save
    startTimerHz (15);
}

GapFillAudioProcessor::~GapFillAudioProcessor()
{
    stopTimer();
    fillEvents.setTap (nullptr);

    for (const auto& id : allParameterIDs())
        apvts.removeParameterListener (id, this);
}

//==============================================================================
bool GapFillAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainIn  = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (mainIn != mainOut)
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto side = layouts.getChannelSet (true, 1);

        if (! side.isDisabled()
             && side != juce::AudioChannelSet::mono()
             && side != juce::AudioChannelSet::stereo())
            return false;
    }

    return wetbus::isLayoutSupported (layouts);
}

//==============================================================================
void GapFillAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    prepared.store (false);

    // Evolve (audio thread) reads this lazily-built table; build it here so the first fill never allocates
    // or takes the static-initialisation lock inside the audio callback (found by TestIntegratedStress).
    (void) surpriseTargets (0);

    currentSampleRate = juce::jmax (8000.0, sampleRate);
    transportTracker.prepare (currentSampleRate);
    preparedBlockSize = juce::jlimit (16, 65536, samplesPerBlock > 0 ? samplesPerBlock : 512);
    mainChannels = juce::jlimit (1, 2, juce::jmax (1, getMainBusNumOutputChannels()));

    maxLookaheadSamples = (int) std::ceil (kMaxLookaheadSeconds * currentSampleRate) + 8;
    delayRingSize = maxLookaheadSamples + preparedBlockSize * 2 + 16;

    mainBuffer.setSize (2, preparedBlockSize, false, true, false);
    wetBuffer.setSize (2, preparedBlockSize, false, true, false);
    delayRing.setSize (2, delayRingSize, false, true, false);
    delayRing.clear();

    monoMain.assign ((size_t) preparedBlockSize, 0.0f);
    monoSide.assign ((size_t) preparedBlockSize, 0.0f);

    history.prepare (2, (int) std::ceil (kHistorySeconds * currentSampleRate));
    shaping.capture.prepare (currentSampleRate, 2);   // C-10: sample-rate change clears the latch
    pitchSource->prepare (currentSampleRate);
    analysis.prepare (currentSampleRate, preparedBlockSize);
    const auto* wetOutput = getBusCount (false) > wetbus::kWetBusIndex ? getBus (false, wetbus::kWetBusIndex) : nullptr;
    const bool wetEnabled = wetOutput != nullptr && wetOutput->isEnabled();
    const auto renderChannels = wetEnabled ? juce::jmax (mainChannels, wetOutput->getNumberOfChannels()) : mainChannels;
    engine.prepare (currentSampleRate, preparedBlockSize, renderChannels);
    scTracker.prepare (currentSampleRate);               // F-L13
    qualityCtl.reset();                                  // F-D03: starts at Full, applies the setting at the first idle moment
    midiOut.requestFlush();                              // F-L11: nothing may be left sounding from before
    extendedMidiOut.prepare (currentSampleRate);
    recipeServices.prepare (currentSampleRate);
    fxChain.prepare (currentSampleRate, preparedBlockSize, renderChannels);
    glitchRack.prepare (currentSampleRate);                 // F-G01: allocates every glitch buffer here
    {
        tail::PreparedBounds bounds;
        const auto spectralSize = currentSampleRate <= 48000.0 ? 1024 : 2048;
        const auto support = 2.0 * (spectralSize - 1) / currentSampleRate;
        const auto fade = 0.25 + 256.0 / currentSampleRate;
        bounds.legacySeconds = { support + fade, 2.0 + fade, 4.0 + fade,
            16.0 + fade, 1.5 + fade, 4.5 + fade + support };
        const bool published = preparedTailBounds.publish (bounds);
        jassert (published);
        juce::ignoreUnused (published);
    }
    contextState.prepare (currentSampleRate);
    engine.setFxMeters (&fxChain.getMeters());
    soloSplitter.prepare (currentSampleRate, 2);
    liveControl.prepare (currentSampleRate, preparedBlockSize);
    coopMember.configureDeterministic (gatherCoopConfig());

    for (auto& hp : lowProtect)
        hp.reset();

    lastLowProtectHz = -1.0f;
    lastSoloXoverLM = lastSoloXoverMH = -1.0f;

    for (auto* s : { &dryGain, &wetGain, &outGain, &centreProtect, &widthAmount, &bypassMix })
    {
        s->reset (currentSampleRate, 0.02);
        s->setCurrentAndTargetValue (0.0f);
    }

    {
        const auto mix = wetbus::mainMixTargets (wetEnabled, pi (params.wetBusMainMode), pb (params.wetSolo),
                                                pv (params.dry) * 0.01f, pv (params.wet) * 0.01f);
        dryGain.setCurrentAndTargetValue (mix.dry);
        wetGain.setCurrentAndTargetValue (mix.wet);
    }
    outGain.setCurrentAndTargetValue (dbToGain (pv (params.output)));
    widthAmount.setCurrentAndTargetValue (pv (params.width) * 0.01f);
    wetBusLevel.prepare (currentSampleRate, pv (params.wetBusLevel));

    delayWrite = 0;
    samplesProcessed = 0;
    sidechainSilentSamples = kSidechainSilenceSeconds * (int) currentSampleRate;
    sidechainHasSignal = false;

    currentLatency = targetLatency = juce::jlimit (0, maxLookaheadSamples,
                                                   (int) std::round (pv (params.lookahead) * 0.001 * currentSampleRate));
    latencyCrossfade = latencyCrossfadeLength = 0;

    setLatencySamples (currentLatency);
    latencyToReport.store (currentLatency);
    meters.latencySamples.store (currentLatency);

    startTimelineEpoch();
    prepared.store (true);
}

void GapFillAudioProcessor::releaseResources()
{
    prepared.store (false);
    reset();
    coopMember.release();                                // F-X06: free the registry slot
}

void GapFillAudioProcessor::reset()
{
    // Hosts call this on transport jumps and when re-arming a track: every
    // piece of running DSP state has to go, without reallocating anything.
    engine.reset();
    scTracker.reset();                                   // F-L13
    qualityCtl.reset();                                  // F-D03
    midiOut.requestFlush();                              // F-L11
    extendedMidiOut.requestFlush();
    fxChain.reset();
    wetBusLevel.reset();
    contextState.reset();
    analysis.reset();
    history.clear();
    shaping.capture.reset();
    pitchSource->reset();

    delayRing.clear();
    wetBuffer.clear();
    mainBuffer.clear();
    delayWrite = 0;
    samplesProcessed = 0;
    startTimelineEpoch();
    latencyCrossfade = latencyCrossfadeLength = 0;
    currentLatency = targetLatency;

    for (auto& hp : lowProtect)
        hp.reset();

    soloSplitter.reset();
    lastLowProtectHz = -1.0f;
    meterIn = meterOut = meterWet = 0.0f;
    meters.inputLevel.store (0.0f);
    meters.outputLevel.store (0.0f);
    meters.wetLevel.store (0.0f);
    meters.confidence.store (0.0f);
    meters.bandConf0.store (0.0f);
    meters.bandConf1.store (0.0f);
    meters.bandConf2.store (0.0f);
    meters.activeVoices.store (0);
    meters.currentAlgo.store (-1);
    meters.sidechainConnected.store (false);
    meters.sidechainRequested.store (false);
    meters.captureActive.store (false);

    transportTracker.reset();
   #ifdef GAPFILL_UNIT_TESTS
    transportJumpCountForTests = 0;
   #endif
    sidechainSilentSamples = kSidechainSilenceSeconds * (int) currentSampleRate;
    sidechainHasSignal = false;
}

//==============================================================================
void GapFillAudioProcessor::timerCallback()
{
    const auto saveFailure = stateSaveFailure.exchange (0, std::memory_order_relaxed);
    if (saveFailure != 0)
        recipeServices.postMessage (saveFailure == 1
            ? "Project state could not be saved within its validation or size limits. The previous saved state was retained."
            : "Project state could not be saved within its validation or size limits. No previous valid state was available.", 6000);
    drainFillEvents();
    explainState.timerTick (juce::Time::getMillisecondCounter());
    const auto tasteRevision = contextState.tasteService().revision();
    contextState.timerTick (juce::Time::getMillisecondCounter(), pb (params.fx05_on), pv (params.fx05_strength) * 0.01f);
    if (tasteRevision != contextState.tasteService().revision())
        updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));

    const auto wanted = latencyToReport.load();

    if (wanted != getLatencySamples())
        setLatencySamples (wanted);

    // Applies CC moves and completed learns on the thread that owns them.
    // MIDI learn is intentionally bounded so the plugin cannot stay armed
    // indefinitely after the context menu closes.
    liveControl.pump (*this);
    pumpCoop();

    const bool learnChanged = midiLearn.applyPendingChanges();
    const bool learnTimedOut = midiLearn.advanceLearningTimeout();
    recipeServices.tick();

    if (learnChanged || learnTimedOut)
        updateHostDisplay();
}

void GapFillAudioProcessor::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == "lookahead")
    {
        const auto wanted = juce::jlimit (0, maxLookaheadSamples > 0 ? maxLookaheadSamples
                                                                     : (int) std::ceil (kMaxLookaheadSeconds * currentSampleRate) + 8,
                                           (int) std::round ((double) newValue * 0.001 * currentSampleRate));
        latencyToReport.store (wanted, std::memory_order_relaxed);
        meters.latencySamples.store (wanted, std::memory_order_relaxed);
    }

    if (! programChangeInProgress.load (std::memory_order_relaxed))
        currentProgram.store (-1, std::memory_order_relaxed);
}

//==============================================================================
int GapFillAudioProcessor::drainFillEvents()
{
    FillEvent batch[16];
    int total = 0;

    for (;;)
    {
        const auto n = fillEvents.pop (batch, 16);

        if (n <= 0)
            break;

        for (int i = 0; i < n; ++i)
        {
            if (recipeServices.onFillEvent (batch[i]))
                continue;                                  // preview / lock events: not history, not outcomes

            if (batch[i].type == FillEventType::Started)
                recipeHistory.push (batch[i].recipe, { batch[i].pos, batch[i].lengthSamples }, batch[i].extras);

            if (isGapOutcome (batch[i].type))
                outcomeLog.push (batch[i]);

            explainState.onFillEvent (batch[i]);
            contextState.onFillEvent (batch[i]);
        }

        total += n;
    }

    explainState.noteQueueDrops (fillEvents.getDroppedCount(), fillEvents.getDroppedOptionalCount());
    return total;
}

void GapFillAudioProcessor::drainCommands() noexcept
{
    Command batch[CommandQueue::capacity];
    const auto n = commands.pop (batch, CommandQueue::capacity);

    for (int i = 0; i < n; ++i)
    {
        liveControl.handleCommand (batch[i], engine);
        dispatchFeatureCommand (batch[i]);
    }
}

void GapFillAudioProcessor::dispatchFeatureCommand (const Command& command) noexcept
{
    if (! engine.acceptsLockCommand (command))
    {
        rejectedLockCommands.fetch_add (1, std::memory_order_relaxed);
        return;
    }
    explainState.onCommand (command);
    if (command.type == CommandType::Recapture)
        shaping.capture.requestRecapture();
    else if (command.type == CommandType::ReleaseCapture)
        shaping.capture.requestRelease();
    else if (! fxChain.handleCommand (command))
        hooks::dispatchCommand (engine, command);
    contextState.onCommand (command);
}

void GapFillAudioProcessor::publishRecipeTargets() noexcept
{
    commands::RecipeTargetSnapshot snapshot;
    snapshot.generation = recipeHistory.getGeneration();
    snapshot.count = recipeHistory.size();
    for (int i = 0; i < snapshot.count; ++i)
    {
        snapshot.recipes[(size_t) i] = recipeHistory.get (i);
        snapshot.extras[(size_t) i] = recipeHistory.getExtras (i);
    }
    liveControl.publishRecipeTargets (snapshot);
}

void GapFillAudioProcessor::startTimelineEpoch() noexcept
{
    publishedOutputPosition.store (samplesProcessed - targetLatency, std::memory_order_release);
    if (++timelineEpoch == 0)
        ++timelineEpoch;
    fillEvents.setTimelineEpoch (timelineEpoch, (std::uint32_t) std::lround (currentSampleRate));
}

//==============================================================================
AnalysisSettings GapFillAudioProcessor::gatherAnalysisSettings (bool sidechainActive, int startSample) const
{
    AnalysisSettings s;
    s.mode           = (DetMode) juce::jlimit (0, 2, pi (params.detMode));
    s.source         = (DetSource) juce::jlimit (0, 2, pi (params.detSource));
    s.sensitivity01  = pv (params.sensitivity) * 0.01f;
    s.gapThresh01    = pv (params.gapThresh) * 0.01f;
    s.protectHoldMs  = pv (params.protectHold);
    s.retrigGuardMs  = pv (params.retrigGuard);
    s.gapReleaseMs   = pv (params.gapRelease);
    s.xoverLowMid    = pv (params.xoverLM);
    s.xoverMidHigh   = juce::jmax (s.xoverLowMid * 1.5f, pv (params.xoverMH));
    s.sidechainActive = sidechainActive;
    const auto t = sceneTransportAt (startSample, 0);
    const auto& scene = liveControl.sceneView();
    if (scene.appliesAt (t.ppq, t.valid))
        scene.applyAnalysisTo (s);
    return s;
}

EngineSettings GapFillAudioProcessor::gatherEngineSettings (int startSample)
{
    EngineSettings s;
    s.voiceFormant.amount01 = pv (params.fl20Amount) * 0.01f;
    if (s.voiceFormant.amount01 > 0.0f)
    {
        s.voiceFormant.enabled = true;
        s.voiceFormant.shiftSt = pv (params.fl20Shift);
        s.voiceFormant.tiltDbPerOct = pv (params.fl20Tilt);
        s.voiceFormant.vowel = pi (params.fl20Vowel);
        s.voiceFormant.preserve01 = pv (params.fl20Preserve) * 0.01f;
        s.voiceFormant.detail = pi (params.fl20Detail);
    }
    s.mode         = (DetMode) juce::jlimit (0, 2, pi (params.detMode));
    s.fill01       = pv (params.fill) * 0.01f;
    s.intensity01  = pv (params.intensity) * 0.01f;
    s.complexity01 = pv (params.complexity) * 0.01f;
    s.chaos01      = pv (params.chaos) * 0.01f;
    s.density01    = pv (params.density) * 0.01f;
    s.fillTypeIndex = pi (params.fillType);
    s.seed         = pi (params.seed);

    for (int i = 0; i < numAlgos; ++i)
        s.weights[i] = pv (params.algoWeights[i]) * 0.01f;

    s.minGapMs      = pv (params.minGap);
    s.maxFillMs     = pv (params.maxFill);
    s.protectHoldMs = pv (params.protectHold);
    s.lookaheadMs   = pv (params.lookahead);

    s.protTrans01 = pv (params.protTrans) * 0.01f;
    s.protNext01  = pv (params.protNext) * 0.01f;
    s.protSC01    = pv (params.protSC) * 0.01f;

    s.pingPong = pb (params.pingPong);

    s.xoverLM = pv (params.xoverLM);
    s.xoverMH = juce::jmax (s.xoverLM * 1.5f, pv (params.xoverMH));

    s.bandOn[0] = pb (params.bandLowOn);
    s.bandOn[1] = pb (params.bandMidOn);
    s.bandOn[2] = pb (params.bandHighOn);
    s.bandAmt[0] = pv (params.bandLowAmt) * 0.01f;
    s.bandAmt[1] = pv (params.bandMidAmt) * 0.01f;
    s.bandAmt[2] = pv (params.bandHighAmt) * 0.01f;
    s.bandInt[0] = pv (params.bandLowInt) * 0.01f;
    s.bandInt[1] = pv (params.bandMidInt) * 0.01f;
    s.bandInt[2] = pv (params.bandHighInt) * 0.01f;
    s.bandProb[0] = pv (params.bandLowProb) * 0.01f;
    s.bandProb[1] = pv (params.bandMidProb) * 0.01f;
    s.bandProb[2] = pv (params.bandHighProb) * 0.01f;

    // Feature settings and the block stage of the effective-settings pipeline
    // (docs/dev/02 F0-5). Both are the identity while every feature is neutral.
    hooks::gatherFeatureSettings (s, params);
    const auto models = getModelVersions();
    s.fx.cloud.modelVersion = models.cloud;
    s.perf.arr.modelVersion = models.arrangement;
    s.perf.groove.modelVersion = models.groove;
    Effective::MacroOutputs macroOut;
    uiState.mutationOverlay.apply (s);          // F-L17 Mutation Lab preview: first stage, identity while inactive
    auto modulation = hooks::gatherModulationInputs (params);
    liveControl.fillModulationInputs (modulation, s.seed);
    const auto t = sceneTransportAt (startSample, 0);
    const auto& scene = liveControl.sceneView();
    if (scene.appliesAt (t.ppq, t.valid))
        scene.applyBaseTo (s, modulation);
    Effective::applyBlock (s, modulation, macroOut);

    return s;
}

//==============================================================================
void GapFillAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const explain::BlockTimer cpuTimer (explainState, buffer.getNumSamples(), currentSampleRate);

    adoptPendingLockRestore();
    shaping.capture.setDetailed (pb (params.fm08_detail));
    midiLearn.processMidi (midi);
    liveControl.beginBlock (midi, engine, samplesProcessed - (std::int64_t) targetLatency);
    recipeServices.onMidi (engine, midi);
    drainCommands();

    const auto numSamples = buffer.getNumSamples();

    // Clear any output channel that has no matching input.
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (! prepared.load() || numSamples <= 0)
    {
        clearWetBus (buffer);                          // F-L12: never leave sidechain residue on the Wet output
        return;
    }

    hostBlockSamples = numSamples;
    beginHostCallbackTiming();
    const bool bypassed = pb (params.bypass);

    if constexpr (midiout::kActive)
        beginMidiOutput (midi, numSamples, bypassed);

    int offset = 0;

    while (offset < numSamples)
    {
        const auto n = sceneSegmentLength (offset, juce::jmin (preparedBlockSize, numSamples - offset));
        processChunk (buffer, offset, n, bypassed);
        offset += n;
    }

    if constexpr (midiout::kActive)
        finishMidiOutput (midi);
}

void GapFillAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const explain::BlockTimer cpuTimer (explainState, buffer.getNumSamples(), currentSampleRate);

    adoptPendingLockRestore();
    shaping.capture.setDetailed (pb (params.fm08_detail));
    midiLearn.processMidi (midi);
    liveControl.beginBlock (midi, engine, samplesProcessed - (std::int64_t) targetLatency);
    recipeServices.onMidi (engine, midi);
    drainCommands();

    const auto numSamples = buffer.getNumSamples();

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (! prepared.load() || numSamples <= 0)
    {
        clearWetBus (buffer);
        return;
    }

    hostBlockSamples = numSamples;
    beginHostCallbackTiming();

    if constexpr (midiout::kActive)
        beginMidiOutput (midi, numSamples, true);

    int offset = 0;

    while (offset < numSamples)
    {
        const auto n = sceneSegmentLength (offset, juce::jmin (preparedBlockSize, numSamples - offset));
        processChunk (buffer, offset, n, true);
        offset += n;
    }

    if constexpr (midiout::kActive)
        finishMidiOutput (midi);
}

void GapFillAudioProcessor::clearWetBus (juce::AudioBuffer<float>& buffer) noexcept
{
    if (getBusCount (false) > wetbus::kWetBusIndex && getBus (false, wetbus::kWetBusIndex)->isEnabled())
        getBusBuffer (buffer, false, wetbus::kWetBusIndex).clear();
}

midiout::Settings GapFillAudioProcessor::gatherMidiOutSettings() const noexcept
{
    midiout::Settings m;
    m.mode = juce::jlimit (0, (int) midiout::NumModes - 1, pi (params.midiOutMode));
    m.note = juce::jlimit (0, 127, pi (params.midiOutNote));
    m.channel = juce::jlimit (1, 16, pi (params.midiOutChan));
    m.offsetSamples = (int) std::lround (midiOutOffsetMs.load (std::memory_order_relaxed) * 0.001 * currentSampleRate);
    return m;
}

//==============================================================================
void GapFillAudioProcessor::processChunk (juce::AudioBuffer<float>& buffer,
                                          int startSample, int numSamples, bool bypassed)
{
    auto mainBus = getBusBuffer (buffer, true, 0);
    auto outBus  = getBusBuffer (buffer, false, 0);

    if (mainBus.getNumChannels() <= 0 || outBus.getNumChannels() <= 0)
        return;

    const auto inChannels = juce::jmax (1, mainBus.getNumChannels());

    // ---- copy the main input somewhere stable ---------------------------
    float liveInputPeak = 0.0f;

    {
        const auto* inL = mainBus.getReadPointer (0, startSample);
        const auto* inR = inChannels > 1 ? mainBus.getReadPointer (1, startSample) : inL;

        auto* dstL = mainBuffer.getWritePointer (0);
        auto* dstR = mainBuffer.getWritePointer (1);

        for (int i = 0; i < numSamples; ++i)
        {
            dstL[i] = sanitise (inL[i], 32.0f);
            dstR[i] = sanitise (inR[i], 32.0f);
            liveInputPeak = juce::jmax (liveInputPeak, std::abs (dstL[i]), std::abs (dstR[i]));
        }
    }

    // ---- sidechain -------------------------------------------------------
    sidechainBusEnabled = (getBusCount (true) > 1 && getBus (true, 1) != nullptr
                            && getBus (true, 1)->isEnabled());

    bool sidechainSeen = false;

    if (sidechainBusEnabled)
    {
        auto scBus = getBusBuffer (buffer, true, 1);

        if (scBus.getNumChannels() > 0)
        {
            const auto* scL = scBus.getReadPointer (0, startSample);
            const auto* scR = scBus.getNumChannels() > 1 ? scBus.getReadPointer (1, startSample) : scL;

            for (int i = 0; i < numSamples; ++i)
            {
                const auto v = 0.5f * (sanitise (scL[i], 32.0f) + sanitise (scR[i], 32.0f));
                monoSide[(size_t) i] = v;

                if (std::abs (v) > 1.0e-6f)
                    sidechainSeen = true;
            }
        }
        else
        {
            std::fill_n (monoSide.begin(), numSamples, 0.0f);
        }
    }
    else
    {
        std::fill_n (monoSide.begin(), numSamples, 0.0f);
    }

    if (sidechainSeen)
        sidechainSilentSamples = 0;
    else
        sidechainSilentSamples = juce::jmin (sidechainSilentSamples + numSamples,
                                             kSidechainSilenceSeconds * (int) currentSampleRate + 1);

    sidechainHasSignal = sidechainSilentSamples < kSidechainSilenceSeconds * (int) currentSampleRate;

    auto analysisSettings = gatherAnalysisSettings (false, startSample);
    const auto detSource = analysisSettings.source;
    const bool sidechainActive = sidechainBusEnabled && sidechainHasSignal
                                   && detSource != DetSource::Main;

    // F-L13: the onset tracker runs only while a gate or snap is set AND the sidechain bus is connected.
    const bool scDriveRequested = pi (params.scGate) != 0 || pv (params.scSnap) > 0.0f;
    const bool scDriveWanted = scDriveRequested && sidechainBusEnabled;

    if (scDriveWanted)
        scTracker.process (monoSide.data(), numSamples, samplesProcessed, pv (params.scThresh));

    meters.sidechainConnected.store (sidechainBusEnabled && sidechainHasSignal);
    meters.sidechainRequested.store (detSource != DetSource::Main || scDriveRequested);

    // ---- mono detection signal ------------------------------------------
    {
        const auto* l = mainBuffer.getReadPointer (0);
        const auto* r = mainBuffer.getReadPointer (1);

        for (int i = 0; i < numSamples; ++i)
            monoMain[(size_t) i] = inChannels > 1 ? 0.5f * (l[i] + r[i]) : l[i];
    }

    // ---- history + analysis ---------------------------------------------
    // Capture latches the fill source by pausing the history writer. It only
    // engages once enough material exists, so a restored or early latch can
    // never leave the fills reading silence.
    const auto captureReady = history.getWritePosition() >= (std::int64_t) (kCaptureMinSeconds * currentSampleRate);
    const auto historyFirst = history.getWritePosition();
    shaping.capture.noteParameter (pb (params.capture));
    shaping.capture.setLengthMs (pv (params.captureLength));
    const bool captureHeld = pb (params.capture) && captureReady && ! shaping.capture.isSuppressed();

    if (! captureHeld)
        history.write (mainBuffer, 0, numSamples);

    // C-10: records the live tap, tracks engage / release, advances a pending recapture copy.
    const bool captureSwapped = shaping.capture.update (captureHeld, mainBuffer, 0, numSamples, history);

    if (captureSwapped)
        engine.sourceChanged();

    const SourceHistory* snapshot = shaping.capture.getActiveSnapshot();
    const SourceHistory& fillSource = snapshot != nullptr ? *snapshot : history;

    // Project the scene's mode before admission, so a new pitch path warms up
    // at the same boundary as its audio settings. FX Send zero still warms it.
    EngineSettings pitchAdmission;
    pitchAdmission.perf.pitchSync.enabled = pi (params.fx01_mode) != 0;
    const auto pitchTransport = sceneTransportAt (startSample, numSamples);
    const auto& pitchScene = liveControl.sceneView();
    if (pitchScene.appliesAt (pitchTransport.ppq, pitchTransport.valid))
        pitchScene.applyFxTo (pitchAdmission);
    pitchSource->setActive (pitchAdmission.perf.pitchSync.enabled);
    const auto copy = shaping.capture.getCopyDescriptor();
    harmonic::psola::PitchSourceChunk pitchChunk;
    pitchChunk.liveFirst = shaping.capture.isDetailed() && ! captureHeld ? historyFirst
        : shaping.capture.getLiveTap().getWritePosition() - numSamples;
    pitchChunk.historyFirst = historyFirst;
    pitchChunk.historyWritten = ! captureHeld;
    pitchChunk.held = captureHeld;
    pitchChunk.copy = { copy.generation, copy.targetIndex, copy.liveStart, copy.total };
    pitchChunk.activeSnapshotIndex = shaping.capture.getActiveSnapshotIndex();
    pitchChunk.activeSnapshotGeneration = shaping.capture.getActiveSnapshotGeneration();
    pitchSource->push (monoMain.data(), numSamples, pitchChunk);

    meters.captureActive.store (captureHeld, std::memory_order_relaxed);

    analysisSettings.sidechainActive = sidechainActive;
    uiState.recordTap.write (monoMain.data(), numSamples);      // U-6 Auto-Calibrate tap (idle: one atomic load)
    const auto analysisPosBefore = analysis.getAnalysisPosition();
    analysis.processBlock (monoMain.data(), sidechainActive ? monoSide.data() : nullptr,
                           numSamples, analysisSettings);
    if constexpr (midiout::kActive)
        collectEarlyMidiHits (samplesProcessed, numSamples);
    uiState.profile.accumulate (analysis, analysisPosBefore, analysis.getAnalysisPosition());   // F-M22 (idle: one atomic load)

    // ---- latency / lookahead --------------------------------------------
    const auto wantedLatency = segmentLatencySamples;

    if (wantedLatency != targetLatency)
    {
        pendingLatencyFrom = currentLatency;
        targetLatency = wantedLatency;
        extendedMidiOut.requestFlush();
        midiOut.requestFlush();
        latencyCrossfadeLength = juce::jmin (numSamples, 256);
        latencyCrossfade = 0;
        latencyToReport.store (targetLatency);
        meters.latencySamples.store (targetLatency);
    }

    // ---- generate the wet bus -------------------------------------------
    wetBuffer.clear (0, numSamples);

    auto engineSettings = gatherEngineSettings (startSample);
    engineSettings.sourceChannels = inChannels;
    engineSettings.perf.pitchTracker = pitchSource.get();
    engineSettings.perf.captureHeld = captureHeld;
    engineSettings.perf.captureScan01 = shaping.capture.isDetailed() ? pv (params.fm08_scan) * 0.01f : 0.0f;
    engineSettings.perf.captureWindowSamples = shaping.capture.getWindowSamples();
    engineSettings.sidechainActive = sidechainActive;
    engineSettings.bypassed = bypassed;
    engineSettings.perf.sc.tracker = scDriveWanted ? &scTracker : nullptr;     // F-L13 (inert without a connected bus)
    engineSettings.historyOffset = samplesProcessed + numSamples - fillSource.getWritePosition();
    updateTempoInfo (engineSettings, startSample, numSamples);
    updateContextForChunk (engineSettings, numSamples); // WP7 trackers see projected V3 context controls

    // F-D03 quality: the level in force (changes only while the engine is idle, or after a short fade).
    {
        const auto step = qualityCtl.update (pi (params.qualityMode), isNonRealtime(), (double) numSamples / currentSampleRate,
                                             explainState.cpu.getCpu01(), explainState.cpu.getOverrunCount(), engine.isIdle());

        if (step.forceFade)
            panicWet();

        if (step.level != engine.getQualityLevel())
            engine.setQualityLevel (step.level);

        quality::applyToSettings (engineSettings, step.level);
        appliedQuality.store (step.level, std::memory_order_relaxed);
    }

    // F-X06 co-op: join / leave the group, snapshot the peers published up to the previous block.
    const bool deterministicCoop = pb (params.coopDeterministic);
    const bool coopOn = ! deterministicCoop && pi (params.coopGroup) != 0;

    if (deterministicCoop)
        engineSettings.perf.coop = coopMember.beginDeterministicChunk (gatherCoopConfig(),
            { engineSettings.transportValid, engineSettings.ppqAtBlockStart, engineSettings.samplesPerBeat,
              scenes::quantiser::barLength (engineSettings.perf.tsNum, engineSettings.perf.tsDen), numSamples });
    else if (coopOn || coopMember.getId() != 0 || coopMember.getGroup() != 0)
        engineSettings.perf.coop = coopMember.beginChunk (pi (params.coopGroup), pi (params.coopMode), currentSampleRate,
                                                          juce::Time::getMillisecondCounterHiRes(), juce::Time::getMillisecondCounter());
    liveControl.prepareChunk (engineSettings, numSamples, samplesProcessed - (std::int64_t) targetLatency);
    const float* panicGains = liveControl.wetGains (numSamples);   // N-USE-a: fixed ramp on the wet bus
    const float* dryDuck = liveControl.dryDuckGains (numSamples);   // F-M10: null unless a hold ducks the dry
    shaping.effective.publish (engineSettings);   // C-0

    {
        // WP3: health codes + event recording observe the chunk (bounded, allocation-free).
        explain::ChunkInfo ci;
        ci.numSamples = numSamples;
        ci.hostBlockSamples = hostBlockSamples;
        ci.sampleRate = currentSampleRate;
        ci.blockStart = startSample == 0;
        ci.transportValid = engineSettings.transportValid;
        ci.ppq = engineSettings.ppqAtBlockStart;
        ci.bpm = engineSettings.samplesPerBeat > 1.0 ? 60.0 * currentSampleRate / engineSettings.samplesPerBeat : 120.0;
        ci.tsNum = engineSettings.perf.tsNum;
        ci.tsDen = engineSettings.perf.tsDen;
        ci.tempoFeatureOn = pb (params.syncEnable) || pb (params.maxFillSync)
                             || engineSettings.perf.quantDivision >= 0 || engineSettings.perf.modSync;
        ci.freeTimingFallback = ci.tempoFeatureOn && ! ci.transportValid
                                && ! shaping.tempo.hostTempoSeenRecently (currentSampleRate);
        ci.scRequested = detSource != DetSource::Main || scDriveRequested;
        ci.scBusEnabled = sidechainBusEnabled;
        ci.scPeak = sidechainBusEnabled ? explain::peakOf (monoSide.data(), numSamples) : 0.0f;
        ci.bypassed = bypassed;
        ci.panicActive = liveControl.panic().isPanicked();
        ci.droppedTotal = fillEvents.getDroppedCount();
        explainState.onChunk (ci);
    }

    if (bypassed)
    {
        // Keep analysing (so the visualiser still shows what the detector sees)
        // but stop scheduling and fade out anything still playing.
        liveControl.clearHolds();                      // F-M10: bypass releases every hold
        engineSettings.fill01 = 0.0f;
        panicWet();
    }

    const auto outputStart = samplesProcessed - (std::int64_t) targetLatency;
    const auto skip = (int) juce::jlimit ((std::int64_t) 0, (std::int64_t) numSamples, -outputStart);

    analysis.discardEventsBefore (juce::jmax ((std::int64_t) 0, outputStart));

    // WP8 (FX-0): bus effect chain sees the wet bus before the wet post-processing.
    EngineSettings continuousSettings;
    const auto extendedModulation = engineSettings.perf.extendedMacroRuntime != nullptr;
    const EngineSettings* busSettings = &engineSettings;
    if (extendedModulation)
    {
        prepareModulatedBus (continuousSettings, engineSettings, numSamples);
        engineSettings.perf.previewTensionSend01 = continuousSettings.perf.previewTensionSend01;
        busSettings = &continuousSettings;
    }
    else
    {
        engineSettings.perf.previewTensionSend01 = contextState.tensionFxSend (engineSettings, numSamples);
        fx::applyEffectSend (engineSettings.fx, engineSettings.perf.previewTensionSend01);
    }
    auto fxIo = fxChain.beginBlock (busSettings->fx, numSamples);

    engine.clearTransitions();
    if constexpr (midiout::kActive)
    {
        extendedMidiEvents.clear();
        engine.setMidiEventBuffer (extendedMidiOwner ? &extendedMidiEvents : nullptr,
                                  pb (params.midiExtHitOn) && pi (params.midiExtTiming) == 0, pi (params.midiExtCC));
    }

    if (skip < numSamples)
    {
        engine.process (wetBuffer, skip, numSamples - skip, outputStart + skip,
                        analysis, fillSource, engineSettings, &viz, &fillEvents, &fxIo);
    }

    if constexpr (midiout::kActive)
    {
        if (extendedMidiOwner)
            extendedMidiOut.consume (extendedMidiEvents);
        else
            midiOut.consume (engine.getTransitions(), outputStart, startSample, numSamples);
    }

    if (coopOn)
        coopMember.publish (engine.getTransitions(), outputStart, numSamples,                    // F-X06
                            engineSettings.transportValid && engineSettings.samplesPerBeat > 1.0,
                            engineSettings.ppqAtBlockStart, engineSettings.samplesPerBeat);

    fxChain.processBus (wetBuffer, 0, numSamples, busSettings->fx, fxIo, outputStart);

    // ---- dry path: lookahead delay with click-free latency changes -------
    {
        auto* ringL = delayRing.getWritePointer (0);
        auto* ringR = delayRing.getWritePointer (1);
        const auto* srcL = mainBuffer.getReadPointer (0);
        const auto* srcR = mainBuffer.getReadPointer (1);
        auto* dstL = mainBuffer.getWritePointer (0);
        auto* dstR = mainBuffer.getWritePointer (1);

        for (int i = 0; i < numSamples; ++i)
        {
            ringL[delayWrite] = srcL[i];
            ringR[delayWrite] = srcR[i];

            const auto readNew = (delayWrite - targetLatency + delayRingSize) % delayRingSize;

            float outL, outR;

            if (currentLatency != targetLatency && latencyCrossfadeLength > 0)
            {
                const auto readOld = (delayWrite - pendingLatencyFrom + delayRingSize) % delayRingSize;
                const auto t = juce::jlimit (0.0f, 1.0f, (float) latencyCrossfade / (float) latencyCrossfadeLength);
                float ga, gb;
                equalPower (t, ga, gb);
                outL = ringL[readOld] * ga + ringL[readNew] * gb;
                outR = ringR[readOld] * ga + ringR[readNew] * gb;

                if (++latencyCrossfade >= latencyCrossfadeLength)
                    currentLatency = targetLatency;
            }
            else
            {
                currentLatency = targetLatency;
                outL = ringL[readNew];
                outR = ringR[readNew];
            }

            dstL[i] = outL;
            dstR[i] = outR;
            delayWrite = (delayWrite + 1) % delayRingSize;
        }
    }

    // F-G01: one settings snapshot per chunk. The grid follows the heard (latency-delayed) timeline.
    auto glitchSettings = glitch::gatherSettings (params);
    if (glitchSettings.target == glitch::Target::Output && pb (params.wetSafety))
        glitchSettings.ceiling = 2.0f * panic::kWetSafetyCeiling;   // keep the +6 dBFS contract on the whole output
    glitch::Timing glitchTiming;
    {
        const auto spb = engineSettings.samplesPerBeat > 1.0 ? engineSettings.samplesPerBeat : 0.5 * currentSampleRate;
        glitchTiming.sampleRate = currentSampleRate;
        glitchTiming.playing = engineSettings.transportValid;
        glitchTiming.samplesPerBeat = spb;
        glitchTiming.ppqAtStart = engineSettings.ppqAtBlockStart - (double) targetLatency / spb;
        glitchTiming.tsNum = engineSettings.perf.tsNum;
        glitchTiming.tsDen = engineSettings.perf.tsDen;
        glitchTiming.bypassed = bypassed;
    }

    // ---- wet post-processing --------------------------------------------
    {
        auto* wl = wetBuffer.getWritePointer (0);
        auto* wr = wetBuffer.getWritePointer (1);

        // Low Protect: keep the generated material out of the kick/sub region.
        const auto lowHz = engineSettings.perf.sceneProtectLowHz >= 0.0f
            ? engineSettings.perf.sceneProtectLowHz : pv (params.protLow);

        if (lowHz > 20.5f)
        {
            if (std::abs (lowHz - lastLowProtectHz) > 0.5f)
            {
                lastLowProtectHz = lowHz;

                for (auto& hp : lowProtect)
                    hp.set (currentSampleRate, lowHz);
            }

            for (int i = 0; i < numSamples; ++i)
            {
                wl[i] = lowProtect[0].process (wl[i]);
                wr[i] = lowProtect[1].process (wr[i]);
            }
        }
        else
        {
            lastLowProtectHz = -1.0f;
        }

        centreProtect.setTargetValue (engineSettings.perf.sceneProtectCenter01 >= 0.0f
            ? engineSettings.perf.sceneProtectCenter01 : pv (params.protCenter) * 0.01f);
        // C-2: the Space macro owns the wet width while it maps it; F-M21 Tension adds its delta on top.
        const float widthBase = busSettings->perf.macroWidthOn ? busSettings->perf.macroWidth01 : pv (params.width) * 0.01f;
        widthAmount.setTargetValue (widthBase + contextState.tensionWidthDelta (*busSettings, widthBase,
                                                                               extendedModulation ? 0 : numSamples));
        const bool monoWet = pb (params.wetMono);

        for (int i = 0; i < numSamples; ++i)
        {
            const auto cp = centreProtect.getNextValue();
            auto width = widthAmount.getNextValue();

            auto mid  = 0.5f * (wl[i] + wr[i]);
            auto side = 0.5f * (wl[i] - wr[i]);

            // Center Protect pushes generated material out to the sides so that
            // centred kick/snare/bass/vocal stays clear.
            mid  *= (1.0f - cp);
            side *= (1.0f + 0.7f * cp);

            if (monoWet)
            {
                width = 0.0f;
                mid = 0.5f * (wl[i] + wr[i]) * (1.0f - cp * 0.5f);
            }

            side *= width;

            wl[i] = sanitise (mid + side);
            wr[i] = sanitise (mid - side);
        }

        // F-G01: the Glitch rack on the fill bus (Target = Fills only), before the safety limiter.
        if (glitchSettings.target == glitch::Target::Fills)
            glitchRack.process (wl, wr, numSamples, glitchSettings, glitchTiming);

        // F-L25: soft limiter on the wet bus only (last stage, stateless, off by default).
        if (pb (params.wetSafety))
            panic::wetSafetyProcess (wl, wr, numSamples);
    }

    // WP4: the wet bus after protect and width, before the dry/wet mix (U-2 tap, F-S06 loudness).
    recipeServices.afterWet (wetBuffer, skip, numSamples - skip, outputStart + skip);

    // ---- mix -------------------------------------------------------------
    const auto* wetOutput = getBusCount (false) > wetbus::kWetBusIndex ? getBus (false, wetbus::kWetBusIndex) : nullptr;
    const bool wetEnabled = wetOutput != nullptr && wetOutput->isEnabled();
    const auto mixTarget = wetbus::mainMixTargets (wetEnabled, pi (params.wetBusMainMode), pb (params.wetSolo),
                                                  pv (params.dry) * 0.01f, pv (params.wet) * 0.01f);
    wetBusLevel.setTargetDecibels (pv (params.wetBusLevel));
    dryGain.setTargetValue (mixTarget.dry);
    wetGain.setTargetValue (mixTarget.wet);
    outGain.setTargetValue (dbToGain (pv (params.output)));
    bypassMix.setTargetValue (bypassed ? 1.0f : 0.0f);

    const bool audition = pb (params.audition);

    auto* outL = outBus.getWritePointer (0, startSample);
    auto* outR = outBus.getNumChannels() > 1 ? outBus.getWritePointer (1, startSample) : nullptr;

    const auto* dryL = mainBuffer.getReadPointer (0);
    const auto* dryR = mainBuffer.getReadPointer (1);
    const auto* wetL = wetBuffer.getReadPointer (0);
    const auto* wetR = wetBuffer.getReadPointer (1);

    // F-L12: the optional "Wet" output bus carries the wet signal at unity (panic ramp x (1 - bypass)).
    // Its channels alias the sidechain input in the host's in-place buffer; the sidechain was copied to
    // monoSide at the top of this chunk, and every sample of the bus is overwritten below.
    float* wetBusL = nullptr;
    float* wetBusR = nullptr;

    if (getBusCount (false) > wetbus::kWetBusIndex && getBus (false, wetbus::kWetBusIndex)->isEnabled())
    {
        auto wetBus = getBusBuffer (buffer, false, wetbus::kWetBusIndex);

        if (wetBus.getNumChannels() >= 1)
        {
            wetBusL = wetBus.getWritePointer (0, startSample);
            if (wetBus.getNumChannels() >= 2)
                wetBusR = wetBus.getWritePointer (1, startSample);
        }
    }

    const bool wetBusSilent = (audition && ! bypassed) || (pi (params.bandSolo) > 0 && ! bypassed);

    float peakOut = 0.0f, peakWet = 0.0f;
    const bool wetBusUnity = wetBusLevel.isNeutral();

    for (int i = 0; i < numSamples; ++i)
    {
        const auto byp = bypassMix.getNextValue();
        const auto d = lerp (dryGain.getNextValue(), 1.0f, byp) * (dryDuck != nullptr ? dryDuck[i] : 1.0f);   // F-M10 Dry Duck
        const auto w = wetGain.getNextValue() * (1.0f - byp) * panicGains[i];
        const auto o = lerp (outGain.getNextValue() * recipeServices.nextMatchGain(), 1.0f, byp);   // F-S06 trim (1.0 when off)

        float l, r;

        if (audition && ! bypassed)
        {
            // Monitor exactly what the detector is listening to.
            const auto mono = sidechainActive ? monoSide[(size_t) i] : monoMain[(size_t) i];
            l = r = mono;
        }
        else
        {
            l = dryL[i] * d + wetL[i] * w;
            r = dryR[i] * d + wetR[i] * w;
        }

        l = sanitise (l * o, 16.0f);
        r = sanitise (r * o, 16.0f);

        peakWet = juce::jmax (peakWet, std::abs (wetL[i] * w), std::abs (wetR[i] * w));
        if (outR == nullptr && wetBusR != nullptr)
            l = r = wetbus::monoSample (l, r);
        outL[i] = l;

        if (wetBusL != nullptr)
        {
            auto g = (1.0f - byp) * panicGains[i];
            if (! wetBusUnity)
                g *= wetBusLevel.nextGain();
            if (wetBusR != nullptr)
            {
                wetBusL[i] = wetBusSilent ? 0.0f : sanitise (wetL[i] * g, 16.0f);
                wetBusR[i] = wetBusSilent ? 0.0f : sanitise (wetR[i] * g, 16.0f);
            }
            else
                wetBusL[i] = wetBusSilent ? 0.0f : sanitise (wetbus::monoSample (wetL[i], wetR[i]) * g, 16.0f);
        }

        if (outR != nullptr)
        {
            outR[i] = r;
            peakOut = juce::jmax (peakOut, std::abs (l), std::abs (r));
        }
        else
        {
            peakOut = juce::jmax (peakOut, std::abs (l));
        }
    }

    // F-G01: the Glitch rack on the whole output (Target = Whole output). Not while auditioning the detector.
    if (glitchSettings.target == glitch::Target::Output && ! (audition && ! bypassed))
        glitchRack.process (outL, outR, numSamples, glitchSettings, glitchTiming);

    // ---- band solo / audition of the spectral lanes ----------------------
    const auto solo = juce::jlimit (0, 3, pi (params.bandSolo));

    if (solo > 0 && ! bypassed)
    {
        const auto lm = pv (params.xoverLM);
        const auto mh = juce::jmax (lm * 1.5f, pv (params.xoverMH));

        if (std::abs (lm - lastSoloXoverLM) > 0.5f || std::abs (mh - lastSoloXoverMH) > 0.5f)
        {
            lastSoloXoverLM = lm;
            lastSoloXoverMH = mh;
            soloSplitter.setCrossovers (lm, mh);
        }

        peakOut = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float lo, mi, hi;
            soloSplitter.processStereo (0, outL[i], lo, mi, hi);
            outL[i] = dsp::soloLimit (solo == 1 ? lo : (solo == 2 ? mi : hi));

            auto finalR = outL[i];

            if (outR != nullptr)
            {
                soloSplitter.processStereo (1, outR[i], lo, mi, hi);
                outR[i] = dsp::soloLimit (solo == 1 ? lo : (solo == 2 ? mi : hi));
                finalR = outR[i];
            }

            peakOut = juce::jmax (peakOut, std::abs (outL[i]), std::abs (finalR));
        }
    }

    // ---- metering --------------------------------------------------------
    {
        // Preserve the original 0.82-per-512-samples-at-48-kHz feel, but make
        // it a time constant rather than a host-buffer-size-dependent step.
        constexpr double referenceSeconds = 512.0 / 48000.0;
        const auto elapsedSeconds = (double) numSamples / currentSampleRate;
        const auto decay = (float) std::pow (0.82, elapsedSeconds / referenceSeconds);

        meterIn  = juce::jmax (liveInputPeak, meterIn * decay);
        meterOut = juce::jmax (peakOut, meterOut * decay);
        meterWet = juce::jmax (peakWet, meterWet * decay);

        meters.inputLevel.store (meterIn);
        meters.outputLevel.store (meterOut);
        meters.wetLevel.store (meterWet);
        meters.confidence.store (analysis.getCurrentConfidence());

        const auto& frame = analysis.frameAt (juce::jmax ((std::int64_t) 0, outputStart));
        meters.bandConf0.store (frame.bandConf[0]);
        meters.bandConf1.store (frame.bandConf[1]);
        meters.bandConf2.store (frame.bandConf[2]);
        meters.activeVoices.store (engine.getActiveVoiceCount());
        meters.currentAlgo.store (engine.getCurrentAlgo());
        meters.blockCounter.store (meters.blockCounter.load (std::memory_order_relaxed) + 1, std::memory_order_relaxed);
        meters.previewStatus.store ((int) engine.getPreviewStatusCode(), std::memory_order_relaxed);
        recipeServices.publish (engine, engineSettings.transportValid && engineSettings.samplesPerBeat > 1.0
                                          ? 60.0 * currentSampleRate / engineSettings.samplesPerBeat : 0.0);

        for (int r = 0; r < MeterState::numReasonCounters; ++r)
            meters.reasonCount[r].store ((std::uint32_t) engine.getRejectCount ((RejectReason) r), std::memory_order_relaxed);
    }

    samplesProcessed += numSamples;
    publishedOutputPosition.store (samplesProcessed - targetLatency, std::memory_order_release);
}

//==============================================================================
double GapFillAudioProcessor::getTailLengthSeconds() const
{
    tail::Activation active;
    active.legacy = { pv (params.fmtAmount) > 0.0f, pv (params.resAmount) > 0.0f,
        pv (params.fsdAmount) > 0.0f, pv (params.dubAmount) > 0.0f,
        pv (params.cvAmount) > 0.0f, pv (params.sfzAmount) > 0.0f };
    return tail::predictSeconds (preparedTailBounds.load(), active);
}

int GapFillAudioProcessor::getNumPrograms()
{
    return (int) getFactoryPresets().size();
}

void GapFillAudioProcessor::setCurrentProgram (int index)
{
    const auto& presets = getFactoryPresets();

    if (index < 0 || index >= (int) presets.size())
        return;

    programChangeInProgress.store (true, std::memory_order_relaxed);
    applyPreset (apvts, index);
    midiOut.requestFlush();
    extendedMidiOut.requestFlush();
    setModelVersions ({}, false);
    currentProgram.store (index, std::memory_order_relaxed);
    programChangeInProgress.store (false, std::memory_order_relaxed);
}

const juce::String GapFillAudioProcessor::getProgramName (int index)
{
    const auto& presets = getFactoryPresets();

    if (index < 0 || index >= (int) presets.size())
        return {};

    return presets[(size_t) index].name;
}

juce::String GapFillAudioProcessor::getCurrentPresetName() const
{
    const auto& presets = getFactoryPresets();

    const auto program = currentProgram.load (std::memory_order_relaxed);

    if (program < 0 || program >= (int) presets.size())
        return "Custom";

    return presets[(size_t) program].name;
}

void GapFillAudioProcessor::selectPreset (int index)
{
    pushUndoSnapshot();
    setCurrentProgram (index);
    updateHostDisplay();
}

void GapFillAudioProcessor::resetAllParameters()
{
    pushUndoSnapshot();
    programChangeInProgress.store (true, std::memory_order_relaxed);
    resetToDefaults (apvts);
    midiOut.requestFlush();
    extendedMidiOut.requestFlush();
    setModelVersions ({}, false);
    currentProgram.store (0, std::memory_order_relaxed);
    programChangeInProgress.store (false, std::memory_order_relaxed);
    updateHostDisplay();
}

void GapFillAudioProcessor::randomise (bool everything)
{
    pushUndoSnapshot();
    randomiseParameters (apvts, everything, randomSource);
    currentProgram.store (-1, std::memory_order_relaxed);
    updateHostDisplay();
}

juce::String GapFillAudioProcessor::surprise()
{
    pushUndoSnapshot();
    juce::String name;
    lastSurpriseProfile = surpriseParameters (apvts, randomSource, lastSurpriseProfile, name);
    currentProgram.store (-1, std::memory_order_relaxed);
    updateHostDisplay();
    return name;
}

void GapFillAudioProcessor::pushUndoSnapshot()
{
    undoStack.push_back (apvts.copyState().createCopy());
    ++undoPushCount;

    if ((int) undoStack.size() > maxUndoSteps)
        undoStack.erase (undoStack.begin());
}

bool GapFillAudioProcessor::undo()
{
    if (undoStack.empty())
        return false;

    auto snapshot = std::move (undoStack.back());
    undoStack.pop_back();
    return applyParameterState (snapshot, true);          // performance state is never undone (docs/dev/02 F0-1)
}

//==============================================================================
void GapFillAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto retainPrevious = [this, &destData]
    {
        const auto result = savedStateCache->retainOnFailure (destData);
        stateSaveFailure.store (result == state::SavedStateCache::Fallback::Unavailable ? 2 : 1,
                                std::memory_order_relaxed);
    };
    juce::ValueTree root ("GAPFILL_STATE");
    root.setProperty ("version", 1, nullptr);
    root.setProperty ("stateVersion", state::kStateVersion, nullptr);
    root.setProperty ("program", currentProgram.load (std::memory_order_relaxed), nullptr);
    root.setProperty ("editorWidth", savedEditorWidth.load (std::memory_order_relaxed), nullptr);
    root.setProperty ("editorHeight", savedEditorHeight.load (std::memory_order_relaxed), nullptr);
    root.setProperty ("tooltips", tooltipsEnabled.load (std::memory_order_relaxed), nullptr);
    root.setProperty ("reducedMotion", reducedMotionEnabled.load (std::memory_order_relaxed), nullptr);
    root.setProperty ("keyboardNavigation", keyboardNavigationEnabled.load (std::memory_order_relaxed), nullptr);
    uiState.writeState (root);
    auto parameters = apvts.copyState();
    coopMember.applyAssignedSlotToState (parameters);
    root.appendChild (parameters, nullptr);
    root.appendChild (midiLearn.toValueTree(), nullptr);
    const auto written = state::writeSubtrees (*this, root, state::reservedSubtrees());
    if (! written.ok)
    {
        retainPrevious();
        return;
    }

    if (auto xml = root.createXml())
    {
        juce::MemoryBlock candidate;
        copyXmlToBinary (*xml, candidate);
        if (candidate.getSize() > (size_t) maxPresetFileBytes)
        {
            retainPrevious();
            return;
        }
        savedStateCache->remember (candidate);
        destData.swapWith (candidate);
    }
    else
        retainPrevious();
}

bool GapFillAudioProcessor::isParameterStateValid (const juce::ValueTree& state) const
{
    if (! state.isValid() || ! state.hasType (apvts.state.getType()))
        return false;

    juce::StringArray seenKnownParameters;

    for (int i = 0; i < state.getNumChildren(); ++i)
    {
        const auto child = state.getChild (i);
        const auto id = child.getProperty ("id").toString();

        if (id.isEmpty() || apvts.getParameter (id) == nullptr)
            continue; // forward-compatible unknown metadata/parameters

        if (seenKnownParameters.contains (id))
            return false;

        seenKnownParameters.add (id);

        // JUCE writes `<PARAM id="x"/>` without a value for a parameter that was never set in this tree, which is
        // exactly what a state saved by an older build (fewer parameters) looks like after it was loaded and saved
        // again. That is "not stored", not "malformed": the loader gives such a parameter its default.
        if (! child.hasProperty ("value"))
            continue;

        // APVTS stores real-unit (denormalised) values, and values that have
        // been through XML come back as strings, so parse rather than type-check.
        const auto value = child.getProperty ("value");
        double real = 0.0;

        if (value.isDouble() || value.isInt() || value.isInt64() || value.isBool())
        {
            real = (double) value;
        }
        else if (value.isString())
        {
            const auto text = value.toString().trim();

            // A character whitelist alone accepts incomplete numbers such as
            // "1e", "++2" and "1-2". Validate the full grammar
            // [+-]digits[.digits][(e|E)[+-]digits] before the locale-independent
            // juce parse. (std::from_chars<double> is unavailable on Apple libc++.)
            const auto* p = text.toRawUTF8();
            const auto skipDigits = [&p] { int n = 0; while (*p >= '0' && *p <= '9') { ++p; ++n; } return n; };
            if (*p == '+' || *p == '-')
                ++p;
            int mantissaDigits = skipDigits();
            if (*p == '.')
            {
                ++p;
                mantissaDigits += skipDigits();
            }
            if (mantissaDigits == 0)
                return false;
            if (*p == 'e' || *p == 'E')
            {
                ++p;
                if (*p == '+' || *p == '-')
                    ++p;
                if (skipDigits() == 0)
                    return false;
            }
            if (*p != '\0')
                return false;

            real = text.getDoubleValue();
        }
        else
        {
            return false;
        }

        if (! std::isfinite (real))
            return false;

        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (id)))
        {
            const auto& range = ranged->getNormalisableRange();
            const auto tolerance = 1.0e-4 * juce::jmax (1.0, (double) (range.end - range.start));

            if (real < (double) range.start - tolerance || real > (double) range.end + tolerance)
                return false;
        }
    }

    return true;
}

void GapFillAudioProcessor::snapParametersToState()
{
    // A parameter the loaded state does not carry (state from an older build, or a node without a value) must come
    // back at its default: replaceState() leaves such a parameter untouched, so it would keep the previous
    // instance's value ("residue") and the next save would write a value-less node that older validators reject.
    for (auto* p : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const auto node = apvts.state.getChildWithProperty ("id", ranged->getParameterID());

            if (! node.isValid() || ! node.hasProperty ("value"))
                ranged->setValueNotifyingHost (ranged->getDefaultValue());
        }

    // replaceState() only touches a parameter whose real value differs. A
    // discrete parameter left at an off-grid normalised value (a bool at 0.78
    // is already "on") would keep that raw value, so hosts that compare
    // normalised values after a restore see a mismatch. Snap every parameter
    // to exactly the restored state.
    for (auto* p : getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p);

        if (ranged == nullptr)
            continue;

        if (auto* raw = apvts.getRawParameterValue (ranged->getParameterID()))
        {
            const auto target = ranged->convertTo0to1 (raw->load());

            if (std::abs (ranged->getValue() - target) > 1.0e-6f)
                ranged->setValueNotifyingHost (target);
        }
    }
}

void GapFillAudioProcessor::replaceParameterStateKeepingPerformance (const juce::ValueTree& state)
{
    // Overwrite the performance nodes of the incoming tree with the current ones, so the values travel the exact
    // same path as an ordinary load (no float round trip through normalised values: Undo stays bit-exact).
    auto incoming = state.createCopy();
    const auto current = apvts.copyState();

    for (const auto& id : performanceParameterIDs())
    {
        const auto now = current.getChildWithProperty ("id", id);
        auto node = incoming.getChildWithProperty ("id", id);

        if (! now.isValid())
            continue;

        if (node.isValid())
            node.setProperty ("value", now.getProperty ("value"), nullptr);
        else
            incoming.appendChild (now.createCopy(), nullptr);
    }

    apvts.replaceState (incoming);
}

bool GapFillAudioProcessor::applyParameterState (const juce::ValueTree& state, bool keepPerformance)
{
    if (! isParameterStateValid (state))
        return false;

    programChangeInProgress.store (true, std::memory_order_relaxed);

    if (keepPerformance)
    {
        replaceParameterStateKeepingPerformance (state);       // Undo
    }
    else
    {
        // F-M17: .gapfill file load keeps the routing switches (wet-only) as they are now.
        auto incoming = state.createCopy();
        const auto current = apvts.copyState();

        for (const auto& id : routingParameterIDs())
        {
            const auto now = current.getChildWithProperty ("id", id);
            auto node = incoming.getChildWithProperty ("id", id);

            if (! now.isValid())
                continue;

            if (node.isValid())
                node.setProperty ("value", now.getProperty ("value"), nullptr);
            else
                incoming.appendChild (now.createCopy(), nullptr); // older presets may predate this routing parameter
        }

        apvts.replaceState (incoming);
    }

    snapParametersToState();
    syncModelVersions();
    midiOut.requestFlush();
    extendedMidiOut.requestFlush();
    liveControl.forceHoldsOff();                    // F-M10: holds are never ON after a restore
    currentProgram.store (-1, std::memory_order_relaxed);
    programChangeInProgress.store (false, std::memory_order_relaxed);
    updateHostDisplay();
    return true;
}

bool GapFillAudioProcessor::saveParameterStateToFile (const juce::File& file, juce::String& error)
{
    error.clear();

    if (file == juce::File() || file.isDirectory())
    {
        error = "The selected preset destination is not a writable file.";
        return false;
    }

    auto parameters = apvts.copyState();
    coopMember.applyAssignedSlotToState (parameters);
    auto xml = parameters.createXml();

    if (xml == nullptr)
    {
        error = "GapFill could not create preset data.";
        return false;
    }

    if (! xml->writeTo (file))
    {
        error = "GapFill could not write the preset file. Check the folder permissions and available disk space.";
        return false;
    }

    return true;
}

bool GapFillAudioProcessor::loadParameterStateFromFile (const juce::File& file, juce::String& error)
{
    error.clear();

    if (! file.existsAsFile())
    {
        error = "The selected preset file does not exist.";
        return false;
    }

    const auto size = file.getSize();

    if (size <= 0)
    {
        error = "The selected preset file is empty.";
        return false;
    }

    if (size > maxPresetFileBytes)
    {
        error = "The selected preset file is too large. GapFill preset files must be 1 MB or smaller.";
        return false;
    }

    const auto text = file.loadFileAsString();
    auto xml = state::parseUntrustedXml (text);

    if (xml == nullptr)
    {
        error = "The selected file is not valid GapFill XML.";
        return false;
    }

    auto tree = juce::ValueTree::fromXml (*xml);

    if (isParameterStateValid (tree))
        pushUndoSnapshot();

    if (! applyParameterState (tree))
    {
        error = "The selected file is not a valid GapFill preset or contains invalid parameter values.";
        return false;
    }

    return true;
}

//==============================================================================
void GapFillAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 8 || sizeInBytes > maxPresetFileBytes)
        return;
    // Match the UTF-8 payload length used by AudioProcessor::getXmlFromBinary.
    // Check before either XML parsing or ValueTree conversion can recurse.
    const auto* bytes = static_cast<const char*> (data);
    const auto length = (int) juce::ByteOrder::littleEndianInt (bytes + 4);
    const auto xmlBytes = juce::jmin (length, sizeInBytes - 8);
    if (xmlBytes <= 0 || ! juce::CharPointer_UTF8::isValidString (bytes + 8, xmlBytes)
        || ! state::processingInstructionsOnlyInProlog ({ bytes + 8, (std::size_t) xmlBytes })
        || ! state::xmlWithinLimits ({ bytes + 8, (std::size_t) xmlBytes }))
        return;
    auto xml = getXmlFromBinary (data, sizeInBytes);

    if (xml == nullptr)
        return;

    auto root = juce::ValueTree::fromXml (*xml);

    if (! root.isValid())
        return;

    // Older states (no stateVersion) are upgraded in place before anything is read.
    state::migrate (root, state::readStateVersion (root));

    juce::ValueTree paramState;
    juce::ValueTree mapState;
    int restoredProgram = -1;
    int restoredEditorWidth = savedEditorWidth.load (std::memory_order_relaxed);
    int restoredEditorHeight = savedEditorHeight.load (std::memory_order_relaxed);
    bool restoredTooltips = tooltipsEnabled.load (std::memory_order_relaxed);
    bool restoredReducedMotion = reducedMotionEnabled.load (std::memory_order_relaxed);
    bool restoredKeyboardNavigation = keyboardNavigationEnabled.load (std::memory_order_relaxed);
    bool wrappedState = false;

    if (root.hasType ("GAPFILL_STATE"))
    {
        wrappedState = true;

        const auto savedProgram = (int) root.getProperty ("program", 0);
        const auto presetCount = (int) getFactoryPresets().size();
        restoredProgram = (savedProgram >= 0 && savedProgram < presetCount) ? savedProgram : -1;
        restoredEditorWidth = (int) root.getProperty ("editorWidth", 1100);
        restoredEditorHeight = (int) root.getProperty ("editorHeight", 700);
        restoredTooltips = (bool) root.getProperty ("tooltips", true);
        restoredReducedMotion = (bool) root.getProperty ("reducedMotion", false);
        restoredKeyboardNavigation = (bool) root.getProperty ("keyboardNavigation", false);

        if (root.getNumChildren() > 0)
            paramState = root.getChild (0);

        mapState = root.getChildWithName (MidiLearnManager::stateType);
    }
    else if (root.hasType (apvts.state.getType()))
    {
        // Tolerate a bare APVTS tree (older or externally written state).
        paramState = root;
    }

    // Validate every sound-affecting value before mutating any part of the
    // current instance. This keeps a malformed preset/project load atomic:
    // parameters, UI metadata and MIDI mappings all remain untouched on error.
    if (! isParameterStateValid (paramState))
        return;

    // Optional subtrees fail soft: validate all of them now, but a bad one only
    // resets itself - it never blocks the parameters above.
    const auto subtreePlan = wrappedState ? state::planSubtrees (root, state::reservedSubtrees())
                                          : state::SubtreePlan {};

    programChangeInProgress.store (true, std::memory_order_relaxed);
    apvts.replaceState (paramState.createCopy());
    snapParametersToState();
    syncModelVersions();
    midiOut.requestFlush();
    extendedMidiOut.requestFlush();
    liveControl.forceHoldsOff();                    // F-M10: holds are never ON after a restore
    currentProgram.store (restoredProgram, std::memory_order_relaxed);
    uiState.headerAb.requestReset();
    uiState.presetNavigation.requestReset();
    programChangeInProgress.store (false, std::memory_order_relaxed);

    if (wrappedState)
    {
        savedEditorWidth.store (juce::jlimit (860, 3200, restoredEditorWidth),
                                std::memory_order_relaxed);
        savedEditorHeight.store (juce::jlimit (560, 2200, restoredEditorHeight),
                                 std::memory_order_relaxed);
        tooltipsEnabled.store (restoredTooltips, std::memory_order_relaxed);
        reducedMotionEnabled.store (restoredReducedMotion, std::memory_order_relaxed);
        keyboardNavigationEnabled.store (restoredKeyboardNavigation, std::memory_order_relaxed);
        uiState.readState (root);

        // Absent in state written before MIDI learn existed; leave the current
        // mappings alone in that case rather than wiping them.
        if (mapState.isValid())
            midiLearn.restoreFromValueTree (mapState);

        state::applyPlan (*this, subtreePlan);
    }

    // Cache the fully validated, sanitized restored state, rather than the
    // unchecked incoming bytes. A host may fail its first save after loading.
    juce::MemoryBlock restoredSnapshot;
    getStateInformation (restoredSnapshot);

    // Every parameter may have moved: CLAP hosts need a value rescan and VST3
    // hosts refresh their displayed values.
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

//==============================================================================
juce::AudioProcessorEditor* GapFillAudioProcessor::createEditor()
{
    return new GapFillAudioProcessorEditor (*this);
}

//==============================================================================
MidiLearnManager* findMidiLearnManager (juce::AudioProcessorValueTreeState& state)
{
    // The test harness drives a bare APVTS, so a failed cast is expected there
    // and simply means the MIDI items are left out of the menu.
    if (auto* processor = dynamic_cast<GapFillAudioProcessor*> (&state.processor))
        return &processor->getMidiLearnManager();

    return nullptr;
}

} // namespace gapfill

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new gapfill::GapFillAudioProcessor();
}
