#pragma once

// F-D02 Event capture and replay (no audio) - docs/dev/12 F-D02.
//
// Opt-in diagnostics for bug reports and regression: records parameter changes,
// commands, transport snapshots (on change), the block-size sequence and the
// outcome of every evaluated gap, plus (in the file header) the sample rate,
// plugin/state version and the initial parameter state. Never audio, never paths.
//
// Threading: ONE producer (the audio thread) writes fixed 24-byte records into a
// preallocated SPSC ring; the message thread drains the ring into a bounded
// store. Parameter edits are sampled on the audio thread at each block start (a
// diff against the last seen values), which is block-exact and avoids a second
// producer (host automation may call listeners on either thread). While not
// recording, every hook costs one atomic load. A nonblocking ownership claim
// protects start/reset against an already-entered writer. Hooks make one claim
// attempt and never wait; start refuses until a stopped writer has returned.
// The active bit and generation share one atomic token, so a hook admitted to
// an old session cannot publish after a stop/restart boundary.

#include "../../dsp/EngineEvents.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <cstring>
#include <memory>
#include <vector>

namespace gapfill::events
{

enum class RecType : std::uint8_t
{
    None = 0,
    ParamChange = 1,   ///< index = parameter index, p0 = real value (float bits)
    Command = 2,       ///< flags = CommandType, index = Command::index, p0 = velocity
    Transport = 3,     ///< flags bit0 = valid, index = tsNum << 8 | tsDen, p0 = bpm (float bits), pos = ppq * 1e6
    BlockSize = 4,     ///< p0 = host block size in samples (written when it changes)
    Outcome = 5,       ///< flags bit0 = started, index = reason | algo << 8, pos = decision sample, p0/p1 = avail/need ms
    RecipePayload = 6, ///< format2: follows a *Recipe command; pos/p0/p1 hold its portable 16-byte recipe
    RecipeExtras = 7,  ///< format3: three chunks after a marked recipe payload, flags=0/1/2, index=16/16/12
    OutcomeRecipe = 8  ///< format3: complete recipe for a detailed Started outcome, followed by extras
};

inline constexpr std::uint8_t kLastRecType = (std::uint8_t) RecType::OutcomeRecipe;
inline constexpr std::uint8_t kOutcomeHasDetails = 2;

/** Exactly 24 bytes; serialised little-endian field by field (never as raw memory). */
struct Record
{
    std::uint8_t type = 0;
    std::uint8_t flags = 0;
    std::uint16_t index = 0;
    std::uint32_t block = 0;      ///< host block counter since recording started
    std::int64_t pos = 0;
    std::uint32_t p0 = 0;
    std::uint32_t p1 = 0;
};

static_assert (std::is_trivially_copyable_v<Record>);

inline constexpr int kRecordBytes = 24;
inline constexpr int kRingCapacity = 65536;
/** The recording stops here so a saved file always stays below 2 MiB
    (60,000 x 24 B x 4/3 base64 = 1.92 MB plus the header). */
inline constexpr int kRecordCap = 60000;
inline constexpr std::size_t kMaxFileBytes = 2u * 1024u * 1024u;
inline constexpr int kMaxParams = 1024;
inline constexpr int kMaxBlockSamples = 65536;

void toBytes (const Record&, std::uint8_t* out24) noexcept;
Record fromBytes (const std::uint8_t* in24) noexcept;

inline std::uint32_t floatBits (float f) noexcept   { std::uint32_t u; std::memcpy (&u, &f, 4); return u; }
inline float bitsFloat (std::uint32_t u) noexcept   { float f; std::memcpy (&f, &u, 4); return f; }

//==============================================================================
/** Everything a .gfevents file holds. */
struct ReplayData
{
    int formatVersion = 1;
    juce::String pluginVersion;
    int stateVersion = 0;
    double sampleRate = 48000.0;
    int preparedBlockSize = 512;
    int numParams = 0;
    int numBlocks = 0;
    bool incomplete = false;          ///< the recording hit its cap
    juce::String initialState;        ///< the APVTS root as XML text
    std::vector<Record> records;
};

/** Restores a command and its paired payload. Legacy format1 has no recipe payload. */
bool commandAt (const ReplayData&, std::size_t recordIndex, Command&) noexcept;
bool outcomeDetailsAt (const ReplayData&, std::size_t recordIndex, FillRecipe&, gapfill::RecipeExtras&) noexcept;

/** Serialises to the .gfevents text (XML header + base64 records). */
juce::String toFileText (const ReplayData&);

/** Parses and validates; never throws, never trusts sizes. */
juce::Result fromFileText (const juce::String& text, ReplayData& out);

juce::Result saveToFile (const ReplayData&, const juce::File&);
juce::Result loadFromFile (const juce::File&, ReplayData& out);

//==============================================================================
class EventRecorder : public FillEventTap
{
    static_assert (std::atomic<bool>::is_always_lock_free,
                   "EventRecorder ownership must be lock-free on the audio thread");
    static_assert (std::atomic<std::uint64_t>::is_always_lock_free,
                   "EventRecorder session publication must be lock-free on the audio thread");

public:
    EventRecorder();
    ~EventRecorder() override;

    /** Constructor-time / prepare-time (message thread, before the audio thread
        runs): the raw parameter atomics to diff, in the processor's parameter order. */
    void attachParameters (std::vector<std::atomic<float>*> raw);
    int getNumParameters() const noexcept   { return (int) params.size(); }

    //--- message thread ------------------------------------------------------
    /** Begins a recording. Returns false while running or a stopped writer is
        finishing; retry later. The single message-thread controller owns setup. */
    bool start (const juce::String& initialStateXml, double sampleRate, int preparedBlockSize,
                const juce::String& pluginVersion, int stateVersion);
    /** Stops admitting writers immediately. An already-entered writer finishes
        its bounded publication; use tryStoppedSnapshot() before saving. */
    void stop() noexcept;

    bool isRecording() const noexcept       { return (session.load (std::memory_order_relaxed) & kActive) != 0; }
    bool isFull() const noexcept            { return full.load (std::memory_order_relaxed); }

    /** Moves records from the audio ring into the store. Timer / save / stop. */
    void drain();

    int getNumRecords() const noexcept      { return (int) store.size(); }
    std::size_t getEstimatedFileBytes() const noexcept;

    /** Live preview of the published prefix; an in-flight writer may add records. */
    ReplayData snapshot();

    /** Message thread. After stop(), drains and copies the complete recording
        only when its last writer has returned. False leaves output unchanged;
        no thread waits, and the caller may retry on a later message-thread turn. */
    bool tryStoppedSnapshot (ReplayData& output);

    //--- audio thread --------------------------------------------------------
    struct Chunk
    {
        int numSamples = 0;
        bool blockStart = true;        ///< first chunk of a host block
        bool transportValid = false;
        double ppq = 0.0;
        double bpm = 120.0;
        int tsNum = 0, tsDen = 0;
    };

    void onChunk (const Chunk&) noexcept;
    void onCommand (const Command&) noexcept;

    bool wantsAll() const noexcept override   { return isRecording(); }
    void onFillEvent (const FillEvent&) noexcept override;

   #ifdef GAPFILL_UNIT_TESTS
    /** Install before starting the audio worker; unchanged until that worker joins. */
    void setBeforeWriteForTests (void (*callback) (void*), void* context) noexcept
    {
        beforeWriteForTests = callback;
        writeContextForTests = context;
    }

    void setBeforeClaimForTests (void (*callback) (void*), void* context) noexcept
    {
        beforeClaimForTests = callback;
        claimContextForTests = context;
    }
   #endif

private:
    class WriterClaim
    {
    public:
        explicit WriterClaim (std::atomic<bool>& owner) noexcept : claimed (owner)
        {
            bool expected = false;
            ownsWriter = claimed.compare_exchange_strong (expected, true, std::memory_order_acquire);
        }

        ~WriterClaim() { release(); }

        void release() noexcept
        {
            if (ownsWriter)
            {
                ownsWriter = false;
                claimed.store (false, std::memory_order_release);
            }
        }

        explicit operator bool() const noexcept { return ownsWriter; }
        WriterClaim (const WriterClaim&) = delete;
        WriterClaim& operator= (const WriterClaim&) = delete;

    private:
        std::atomic<bool>& claimed;
        bool ownsWriter = false;
    };

    void push (const Record&) noexcept;
    void push (const Record*, int count) noexcept;

    struct Ring;
    std::unique_ptr<Ring> ring;
    std::vector<Record> store;

    std::vector<std::atomic<float>*> params;
    std::vector<float> lastParam;                     // audio thread while recording

    static constexpr std::uint64_t kActive = 1;
    std::atomic<std::uint64_t> session { 0 };          // low bit active; upper bits recording generation
    std::atomic<bool> full { false };
    std::atomic<bool> writerClaimed { false };
    std::atomic<std::uint32_t> produced { 0 };
    std::atomic<std::uint32_t> blockIndex { 0 };
    std::atomic<int> formatVersion { 1 };

    // audio-thread-only state while recording (reset by start() before activation)
    int lastBlockSize = -1;
    bool lastValid = false;
    double lastBpm = 0.0, lastPpq = 0.0;
    int lastTs = -1;
    int lastChunkSamples = 0;

    // header, written by start()
    juce::String headerState, headerVersion;
    int headerStateVersion = 0, headerBlock = 512;
    double headerRate = 48000.0;

   #ifdef GAPFILL_UNIT_TESTS
    void (*beforeWriteForTests) (void*) = nullptr;
    void* writeContextForTests = nullptr;
    void (*beforeClaimForTests) (void*) = nullptr;
    void* claimContextForTests = nullptr;
   #endif
};

} // namespace gapfill::events
