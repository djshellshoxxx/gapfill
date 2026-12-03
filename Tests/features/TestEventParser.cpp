#include "../TestFramework.h"
#include "features/events/EventRecorder.h"

#include <limits>

using namespace gapfill;
using namespace gapfill::events;
using namespace gftest;

GF_TEST (EventsCodec, record_block_indexes_cannot_wrap_past_the_declared_block_count)
{
    ReplayData data;
    data.initialState = "<s/>";
    data.numBlocks = 1;
    data.records.push_back ({ (std::uint8_t) RecType::BlockSize, 0, 0, 0, 0, 512, 0 });

    for (const int version : { 1, 2, 3 })
    {
        data.formatVersion = version;
        for (const std::uint32_t block : { 2u, 0x7fffffffu, 0x80000000u, 0xffffffffu })
        {
            data.records[0].block = block;
            ReplayData output;
            output.initialState = "retained state";
            output.numBlocks = 7;
            output.records.push_back ({ (std::uint8_t) RecType::Command,
                                        (std::uint8_t) CommandType::Preview, 0, 7, 0, 0, 0 });
            const auto result = fromFileText (toFileText (data), output);
            GF_EXPECT_MSG (result.failed(), "format " + juce::String (version)
                                            + ", block " + juce::String ((juce::int64) block));
            GF_EXPECT (result.getErrorMessage().contains ("past the recorded block count"));
            GF_EXPECT (output.initialState == "retained state" && output.numBlocks == 7
                       && output.records.size() == 1 && output.records[0].block == 7);
        }
    }
}

GF_TEST (EventsCodec, terminal_commands_keep_the_inclusive_recorded_block_bound)
{
    ReplayData data;
    data.initialState = "<s/>";
    data.records.push_back ({ (std::uint8_t) RecType::Command,
                             (std::uint8_t) CommandType::Preview, 0, 0, 0, 0, 0 });
    for (const int version : { 1, 2, 3 })
    {
        data.formatVersion = version;
        for (const int blocks : { 0, 1, std::numeric_limits<int>::max() })
        {
            // Commands are stamped for the upcoming block, including a final
            // admitted command when no further audio callback is processed.
            data.numBlocks = blocks;
            data.records[0].block = (std::uint32_t) blocks;
            ReplayData parsed;
            GF_EXPECT (fromFileText (toFileText (data), parsed).wasOk());
            GF_EXPECT (parsed.numBlocks == blocks && parsed.records.size() == 1
                       && parsed.records[0].block == (std::uint32_t) blocks);
        }
    }
}
