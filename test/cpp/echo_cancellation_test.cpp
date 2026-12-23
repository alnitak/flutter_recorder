// Standalone native tests for the parameters of the Echo Cancellation filter
// (src/filters/echo_cancellation.cpp) and for the way Filters
// (src/filters/filters.cpp) keeps them:
//
//   - a NaN or infinite value changes nothing, even after the filter has
//     started processing;
//   - a finite value is clamped to the range of the parameter;
//   - Filters keeps the last finite value, while the filter is inactive, when
//     it is added and when it is made again for another sample rate.
//
// No audio device. On macOS test/echo_cancellation_test.dart builds and runs
// it with the flags of the build hook and with those of the Android build.
//
// Build and run on macOS from the flutter_recorder repository root, with the
// SpeexDSP of macos/libs:
//
//   c++ -std=c++17 -O2 -Isrc -Imacos/include \
//       test/cpp/echo_cancellation_test.cpp src/filters/filters.cpp \
//       src/filters/echo_cancellation.cpp src/filters/autogain.cpp \
//       macos/libs/libfr_speexdsp.a \
//       -o /tmp/echo_cancellation_test && /tmp/echo_cancellation_test
//
// Add -fsanitize=address,undefined to catch a NaN cast to int.

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#include "filters/echo_cancellation.h"
#include "filters/filters.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace
{
constexpr unsigned int kSampleRate = 48000;

void require(bool condition, const std::string &message)
{
    if (condition)
        return;

    std::cerr << "echo_cancellation_test failed: " << message << std::endl;
    std::exit(1);
}

void testNonFiniteParamsAreIgnored()
{
    EchoCancellation aec(kSampleRate);
    std::vector<float> audio(480, 0.0f);
    aec.process(audio.data(), static_cast<ma_uint32>(audio.size()), 1, ma_format_f32);

    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float posInf = std::numeric_limits<float>::infinity();
    const float negInf = -std::numeric_limits<float>::infinity();

    aec.setParamValue(EchoCancellation::FilterLengthMs, nan);
    require(aec.getParamValue(EchoCancellation::FilterLengthMs) == 150.0f,
            "NaN filter length should leave value unchanged");

    aec.setParamValue(EchoCancellation::FilterLengthMs, posInf);
    require(aec.getParamValue(EchoCancellation::FilterLengthMs) == 150.0f,
            "Inf filter length should leave value unchanged");

    aec.setParamValue(EchoCancellation::DenoiseEnabled, nan);
    require(aec.getParamValue(EchoCancellation::DenoiseEnabled) == 1.0f,
            "NaN denoise enabled should leave value unchanged");

    aec.setParamValue(EchoCancellation::DenoiseLevelDb, nan);
    require(aec.getParamValue(EchoCancellation::DenoiseLevelDb) == -30.0f,
            "NaN denoise level should leave value unchanged");

    aec.setParamValue(EchoCancellation::DenoiseLevelDb, negInf);
    require(aec.getParamValue(EchoCancellation::DenoiseLevelDb) == -30.0f,
            "-Inf denoise level should leave value unchanged");
}

void testFiniteParamsClampAndApply()
{
    EchoCancellation aec(kSampleRate);
    aec.setParamValue(EchoCancellation::FilterLengthMs, 1000.0f);
    require(aec.getParamValue(EchoCancellation::FilterLengthMs) == 500.0f,
            "filter length should clamp to max");

    aec.setParamValue(EchoCancellation::FilterLengthMs, 1.0f);
    require(aec.getParamValue(EchoCancellation::FilterLengthMs) == 10.0f,
            "filter length should clamp to min");

    aec.setParamValue(EchoCancellation::DenoiseLevelDb, -20.0f);
    require(aec.getParamValue(EchoCancellation::DenoiseLevelDb) == -20.0f,
            "denoise level should accept finite in-range value");
}

// Filters stores every value it is given, to hand it to the filter when the
// filter is added or made again for another sample rate. A NaN or infinite
// value must not take the place of the last finite one.
void testFiltersKeepTheLastFiniteValue()
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float posInf = std::numeric_limits<float>::infinity();
    const RecorderFilterType type = echoCancellation;
    const int param = EchoCancellation::FilterLengthMs;

    Filters filters(kSampleRate);

    filters.setFilterParams(type, param, 300.0f);
    filters.setFilterParams(type, param, nan);
    filters.setFilterParams(type, param, posInf);
    require(filters.getFilterParams(type, param) == 300.0f,
            "an inactive filter should keep the last finite value");

    require(filters.addFilter(type) == captureNoError,
            "the filter should be added");
    require(filters.getFilterParams(type, param) == 300.0f,
            "an added filter should get the last finite value");

    filters.setFilterParams(type, param, nan);
    require(filters.getFilterParams(type, param) == 300.0f,
            "an active filter should ignore NaN");

    filters.setFormat(44100, 1);
    require(filters.getFilterParams(type, param) == 300.0f,
            "a filter made again for another sample rate should get the "
            "last finite value");
}

// A playback reference with more than two channels (such as 4-channel or 5.1
// output) must be mixed down to the capture channel count so its samples stay
// frame-aligned with the microphone input instead of being pushed raw.
void testMultichannelPlaybackReference()
{
    constexpr unsigned int kChannelsIn = 4;
    constexpr ma_uint32 kBlock = 480;
    constexpr int kBlocks = 40;
    constexpr float kTwoPi = 6.28318530717958647692f;

    EchoCancellation aec(kSampleRate, 1);
    aec.setParamValue(EchoCancellation::DenoiseEnabled, 0.0f);

    double lastInputEnergy = 0.0;
    double lastOutputEnergy = 0.0;
    for (int b = 0; b < kBlocks; ++b)
    {
        std::vector<float> playback(static_cast<size_t>(kBlock) * kChannelsIn);
        std::vector<float> mic(kBlock);
        for (ma_uint32 i = 0; i < kBlock; ++i)
        {
            const float t = static_cast<float>(b * kBlock + i) / static_cast<float>(kSampleRate);
            const float s = 0.4f * std::sin(kTwoPi * 440.0f * t) +
                            0.3f * std::sin(kTwoPi * 1000.0f * t);
            mic[i] = s;
            for (unsigned int c = 0; c < kChannelsIn; ++c)
                playback[i * kChannelsIn + c] = s;
        }
        aec.feedPlaybackData(playback.data(), kBlock, kChannelsIn, ma_format_f32);
        std::vector<float> processed = mic;
        aec.process(processed.data(), kBlock, 1, ma_format_f32);
        if (b >= kBlocks - 5)
        {
            for (ma_uint32 i = 0; i < kBlock; ++i)
            {
                lastInputEnergy += static_cast<double>(mic[i]) * mic[i];
                lastOutputEnergy += static_cast<double>(processed[i]) * processed[i];
            }
        }
    }
    require(lastOutputEnergy < lastInputEnergy * 0.1,
            "4-channel playback reference should cancel mono echo");
}
} // namespace

int main()
{
    testNonFiniteParamsAreIgnored();
    testFiniteParamsClampAndApply();
    testFiltersKeepTheLastFiniteValue();
    testMultichannelPlaybackReference();
    return 0;
}
