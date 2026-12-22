// Every control of SWITCHYARD, as Logic sees it.
//
// IMPORTANT: these ids, their order, ranges and menu lists were fixed in the first build (0.1.0) and must never
// change. Saved projects and automation refer to them. Anything new goes at the END with a higher ParameterID version
// (0.2.0 added six with version 2; the next would be 3). The check program holds a golden copy of each version's list.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <yard/Engine.h>

namespace SyParams
{
    // [0] = horizontal, [1] = vertical
    inline constexpr const char* clockIds[2]      = { "hClock", "vClock" };
    inline constexpr const char* directionIds[2]  = { "hDirection", "vDirection" };
    inline constexpr const char* jumpIds[2]       = { "hJump", "vJump" };
    inline constexpr const char* jumpLengthIds[2] = { "hJumpLength", "vJumpLength" };
    inline constexpr const char* jumpNowIds[2]    = { "hJumpNow", "vJumpNow" };     // pressed = on; not kept in projects
    juce::String pitchId (int step);                                                // step1 .. step16
    juce::String gateId (int step);                                                 // gate1 .. gate16
    inline constexpr const char* send      = "send";
    inline constexpr const char* cv        = "cv";
    inline constexpr const char* lowest    = "lowest";
    inline constexpr const char* range     = "range";
    inline constexpr const char* key       = "key";
    inline constexpr const char* scale     = "scale";
    inline constexpr const char* length    = "length";
    inline constexpr const char* velocity  = "velocity";
    inline constexpr const char* sameStep  = "sameStep";
    inline constexpr const char* base      = "base";
    inline constexpr const char* start     = "start";
    inline constexpr const char* jumpRule  = "jumpRule";

    // added in 0.2.0, after the 54 above
    inline constexpr const char* scale28   = "scale28";                             // 0: the old Scale menu; 1..28
    inline constexpr const char* resetEvery  = "reset";
    inline constexpr const char* resetButton = "resetNow";                          // as Jump Now: not kept in projects
    inline constexpr const char* chanceIds[2] = { "hChance", "vChance" };
    inline constexpr const char* seed      = "seed";
    inline constexpr int kSeedMax = 999;

    inline constexpr int kLowestMin = 12, kLowestMax = 84;                          // C-1 .. C5

    juce::String noteName (int note);                                               // Logic's names: 60 = C3

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // Reads the current values, for the engine and the panel. The places are looked up once, so reading is quick.
    class Reader
    {
    public:
        explicit Reader (juce::AudioProcessorValueTreeState&);
        yard::Settings read() const;
        bool jumpNow (int axis) const { return now[axis]->load() > 0.5f; }
        bool resetNow() const { return resetNowV->load() > 0.5f; }
    private:
        using Value = std::atomic<float>*;
        Value clock[2], direction[2], jump[2], jumpLength[2], now[2], pitch[16], gate[16];
        Value sendV, cvV, lowestV, rangeV, keyV, scaleV, lengthV, velocityV, sameStepV, baseV, startV, jumpRuleV;
        Value scale28V, resetV, resetNowV, chance[2], seedV;
    };
}
