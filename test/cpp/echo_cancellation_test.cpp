#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#include "filters/echo_cancellation.h"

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
} // namespace

int main()
{
    testNonFiniteParamsAreIgnored();
    testFiniteParamsClampAndApply();
    return 0;
}
