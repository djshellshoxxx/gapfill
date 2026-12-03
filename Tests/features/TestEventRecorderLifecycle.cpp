#include "../TestFramework.h"
#include "../support/AllocGuard.h"
#include "../support/ScopedTestThread.h"
#include "../support/TestSync.h"
#include "features/events/EventRecorder.h"

#include <chrono>

using namespace gapfill;
using namespace gapfill::events;
using namespace gftest;

namespace
{
    enum class Hook { Chunk, Command, Outcome };

    struct PausedWriter
    {
        TestSemaphore entered, resume;

        static void pause (void* context)
        {
            auto& self = *static_cast<PausedWriter*> (context);
            self.entered.release();
            self.resume.acquire();
        }
    };

    FillRecipe recipe()
    {
        FillRecipe value;
        value.algo = 3; // stable Granular ordinal, which accepts Harmonic metadata
        value.seed = 123456;
        return value;
    }

    RecipeExtras extras()
    {
        RecipeExtras value;
        value.harmonic = { 1, harmonic::psola::Outcome::Used, 3, 2, 220.0f, 0.9f };
        return value;
    }

    void write (EventRecorder& recorder, Hook hook)
    {
        if (hook == Hook::Chunk)
        {
            EventRecorder::Chunk chunk;
            chunk.numSamples = 1024;
            recorder.onChunk (chunk);
        }
        else if (hook == Hook::Command)
        {
            Command command;
            command.type = CommandType::LockRecipe;
            command.recipe = recipe();
            command.extras = extras();
            recorder.onCommand (command);
        }
        else
        {
            FillEvent event;
            event.type = FillEventType::Started;
            event.recipe = recipe();
            event.extras = extras();
            recorder.onFillEvent (event);
        }
    }

    void verifyRestartWaitsForWriter (Hook hook)
    {
        EventRecorder recorder;
        std::atomic<float> parameter { 1.0f };
        recorder.attachParameters ({ &parameter });
        GF_EXPECT (recorder.start ("<old/>", 48000.0, 512, "old", 2));
        PausedWriter paused;
        recorder.setBeforeWriteForTests (&PausedWriter::pause, &paused);
        ScopedTestThread audio ([&] (ScopedTestThread::StopToken) { write (recorder, hook); });
        const bool entered = paused.entered.try_acquire_for (std::chrono::seconds (5));

        recorder.stop();
        const bool stopped = ! recorder.isRecording();
        const bool restarted = recorder.start ("<new/>", 96000.0, 128, "new", 3);
        paused.resume.release();
        audio.join();
        recorder.setBeforeWriteForTests (nullptr, nullptr);

        GF_EXPECT (entered && stopped);
        GF_EXPECT (! restarted);
        const auto old = recorder.snapshot();
        GF_EXPECT (old.pluginVersion == "old" && old.sampleRate == 48000.0);
        GF_EXPECT (! old.records.empty());
        ReplayData parsed;
        GF_EXPECT (fromFileText (toFileText (old), parsed).wasOk());
        if (hook == Hook::Command)
        {
            Command restored;
            GF_EXPECT (old.records.size() == 5 && commandAt (parsed, 0, restored));
            GF_EXPECT (restored.recipe.seed == recipe().seed && restored.extras == extras());
        }
        else if (hook == Hook::Outcome)
        {
            FillRecipe restored;
            RecipeExtras detail;
            GF_EXPECT (old.records.size() == 5 && outcomeDetailsAt (parsed, 0, restored, detail));
            GF_EXPECT (restored.seed == recipe().seed && detail == extras());
        }

        parameter.store (2.0f, std::memory_order_relaxed);
        GF_EXPECT (recorder.start ("<new/>", 96000.0, 128, "new", 3));
        const auto clean = recorder.snapshot();
        GF_EXPECT (clean.records.empty() && clean.numBlocks == 0);
        GF_EXPECT (clean.pluginVersion == "new" && clean.sampleRate == 96000.0 && clean.formatVersion == 1);
        write (recorder, Hook::Chunk);
        recorder.stop();
        const auto current = recorder.snapshot();
        GF_EXPECT (current.numBlocks == 1 && ! current.incomplete);
        for (const auto& record : current.records)
            GF_EXPECT (record.block == 0 && record.type != (std::uint8_t) RecType::ParamChange);
    }

    void verifyStaleHookDoesNotEnterNextSession (Hook hook)
    {
        EventRecorder recorder;
        GF_EXPECT (recorder.start ("<old/>", 48000.0, 512, "old", 2));
        PausedWriter paused;
        recorder.setBeforeClaimForTests (&PausedWriter::pause, &paused);
        ScopedTestThread audio ([&] (ScopedTestThread::StopToken) { write (recorder, hook); });
        const bool entered = paused.entered.try_acquire_for (std::chrono::seconds (5));

        recorder.stop();
        ReplayData old;
        const bool stopped = recorder.tryStoppedSnapshot (old);
        const bool restarted = recorder.start ("<new/>", 96000.0, 128, "new", 3);
        paused.resume.release();
        audio.join();
        recorder.setBeforeClaimForTests (nullptr, nullptr);

        GF_EXPECT (entered && stopped && restarted && old.records.empty());
        const auto current = recorder.snapshot();
        GF_EXPECT (current.pluginVersion == "new" && current.records.empty() && current.numBlocks == 0);
        GF_EXPECT (current.formatVersion == 1 && recorder.isRecording());
        write (recorder, Hook::Chunk);
        recorder.stop();
        ReplayData completed;
        GF_EXPECT (recorder.tryStoppedSnapshot (completed));
        GF_EXPECT (completed.numBlocks == 1 && completed.records.size() == 2);
    }
}

GF_TEST (EventRecorderLifecycle, stopped_chunk_refuses_restart_until_entered_writer_returns)
{
    verifyRestartWaitsForWriter (Hook::Chunk);
}

GF_TEST (EventRecorderLifecycle, stopped_command_refuses_restart_until_entered_writer_returns)
{
    verifyRestartWaitsForWriter (Hook::Command);
}

GF_TEST (EventRecorderLifecycle, stopped_outcome_refuses_restart_until_entered_writer_returns)
{
    verifyRestartWaitsForWriter (Hook::Outcome);
}

GF_TEST (EventRecorderLifecycle, stale_chunk_cannot_enter_the_next_session)
{
    verifyStaleHookDoesNotEnterNextSession (Hook::Chunk);
}

GF_TEST (EventRecorderLifecycle, stale_command_cannot_enter_the_next_session)
{
    verifyStaleHookDoesNotEnterNextSession (Hook::Command);
}

GF_TEST (EventRecorderLifecycle, stale_outcome_cannot_enter_the_next_session)
{
    verifyStaleHookDoesNotEnterNextSession (Hook::Outcome);
}

GF_TEST (EventRecorderLifecycle, stopped_snapshot_waits_for_each_admitted_writer_without_modifying_output)
{
    for (const auto hook : { Hook::Chunk, Hook::Command, Hook::Outcome })
    {
        EventRecorder recorder;
        GF_EXPECT (recorder.start ("<old/>", 48000.0, 512, "old", 2));
        PausedWriter paused;
        recorder.setBeforeWriteForTests (&PausedWriter::pause, &paused);
        ScopedTestThread audio ([&] (ScopedTestThread::StopToken) { write (recorder, hook); });
        const bool entered = paused.entered.try_acquire_for (std::chrono::seconds (5));

        recorder.stop();
        ReplayData snapshot;
        snapshot.pluginVersion = "unchanged";
        const bool captured = recorder.tryStoppedSnapshot (snapshot);
        const auto versionWhileBusy = snapshot.pluginVersion;
        paused.resume.release();
        audio.join();
        recorder.setBeforeWriteForTests (nullptr, nullptr);

        GF_EXPECT (entered && ! captured && versionWhileBusy == "unchanged");
        GF_EXPECT (recorder.tryStoppedSnapshot (snapshot));
        GF_EXPECT (snapshot.pluginVersion == "old" && ! snapshot.records.empty());
        GF_EXPECT (snapshot.records.size() == (hook == Hook::Chunk ? 2u : 5u));
        ReplayData parsed;
        GF_EXPECT (fromFileText (toFileText (snapshot), parsed).wasOk());

        // Subsequent hooks cannot change an already-completed stopped snapshot.
        const auto complete = toFileText (snapshot);
        write (recorder, hook);
        GF_EXPECT (recorder.tryStoppedSnapshot (snapshot));
        GF_EXPECT (toFileText (snapshot) == complete);
    }
}

GF_TEST (EventRecorderLifecycle, stale_active_observation_cannot_write_after_a_completed_stop_snapshot)
{
    for (const auto hook : { Hook::Chunk, Hook::Command, Hook::Outcome })
    {
        EventRecorder recorder;
        GF_EXPECT (recorder.start ("<s/>", 48000.0, 512, "test", 2));
        PausedWriter paused;
        recorder.setBeforeClaimForTests (&PausedWriter::pause, &paused);
        ScopedTestThread audio ([&] (ScopedTestThread::StopToken) { write (recorder, hook); });
        const bool entered = paused.entered.try_acquire_for (std::chrono::seconds (5));

        recorder.stop();
        ReplayData completed;
        const bool captured = recorder.tryStoppedSnapshot (completed);
        paused.resume.release();
        audio.join();
        recorder.setBeforeClaimForTests (nullptr, nullptr);

        GF_EXPECT (entered && captured && completed.records.empty() && completed.numBlocks == 0);
        ReplayData after;
        GF_EXPECT (recorder.tryStoppedSnapshot (after));
        GF_EXPECT (toFileText (after) == toFileText (completed));
    }
}

GF_TEST (EventRecorderLifecycle, stopped_snapshot_refuses_a_live_session)
{
    EventRecorder recorder;
    GF_EXPECT (recorder.start ("<s/>", 48000.0, 512, "test", 2));
    ReplayData output;
    output.pluginVersion = "unchanged";
    GF_EXPECT (! recorder.tryStoppedSnapshot (output));
    GF_EXPECT (output.pluginVersion == "unchanged");
    recorder.stop();
    GF_EXPECT (recorder.tryStoppedSnapshot (output));
    GF_EXPECT (output.pluginVersion == "test" && output.records.empty());
}

GF_TEST (EventRecorderLifecycle, active_claims_and_complete_recipe_groups_never_allocate_on_the_audio_thread)
{
    EventRecorder recorder;
    GF_EXPECT (recorder.start ("<s/>", 48000.0, 512, "test", 2));
    long allocations = -1;
    {
        AllocGuard guard;
        for (int block = 0; block < 256; ++block)
        {
            write (recorder, Hook::Command);
            write (recorder, Hook::Chunk);
            write (recorder, Hook::Outcome);
        }
        allocations = guard.count();
    }
    GF_EXPECT (allocations == 0 && recorder.isRecording());
    recorder.stop();
    ReplayData complete, parsed;
    GF_EXPECT (recorder.tryStoppedSnapshot (complete));
    GF_EXPECT (complete.numBlocks == 256 && complete.records.size() == 2562);
    GF_EXPECT (fromFileText (toFileText (complete), parsed).wasOk());
}
