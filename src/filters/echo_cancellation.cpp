#include "echo_cancellation.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
    /// The echo tail in frames: [lengthMs] at [sampleRate], at least two
    /// Speex frames.
    int tailFrames(unsigned int sampleRate, int frameSize, float lengthMs)
    {
        int length = static_cast<int>((sampleRate * static_cast<unsigned int>(lengthMs)) / 1000);
        if (length < frameSize)
            length = frameSize * 2;
        return length;
    }

    /// 10 ms at [sampleRate], at least 64 frames.
    int speexFrameSize(unsigned int sampleRate)
    {
        return std::max(64, static_cast<int>((sampleRate * 10) / 1000));
    }
} // namespace

const EchoCancellation::ParamInfo EchoCancellation::kParams[ParamCount] = {
    {150.0f, 10.0f, 500.0f}, // FilterLengthMs: the echo tail (default, min, max)
    {1.0f, 0.0f, 1.0f},      // DenoiseEnabled: residual / background denoiser (1 = on, 0 = off)
    {-30.0f, -60.0f, 0.0f},  // DenoiseLevelDb: denoise attenuation in dB
};

EchoCancellation::State::State(unsigned int sampleRate, unsigned int channelCount,
                               const std::array<float, ParamCount> &values)
    : channels(channelCount > 0 ? channelCount : 1),
      frameSize(speexFrameSize(sampleRate)),
      filterLength(tailFrames(sampleRate, frameSize, values[FilterLengthMs])),
      chunkSamples(static_cast<size_t>(frameSize) * channels),
      blockSamples(static_cast<size_t>(kMaxBlockFrames) * channels),
      refLimit(static_cast<size_t>(sampleRate) * channels * 2),
      // What each one holds at most: less than a Speex frame and one block;
      // the 2 s fed, one block and the padding to a frame; less than a Speex
      // frame, and the frames of one block.
      mic(static_cast<unsigned int>(chunkSamples + blockSamples)),
      ref(static_cast<unsigned int>(refLimit + blockSamples + chunkSamples)),
      out(static_cast<unsigned int>(2 * chunkSamples + blockSamples)),
      micBlock(blockSamples),
      refBlock(blockSamples),
      outBlock(blockSamples),
      micChunk(chunkSamples),
      refChunk(chunkSamples),
      chunkOut(chunkSamples),
      channelFrame(static_cast<size_t>(frameSize)),
      zeros(chunkSamples, 0)
{
    if (channels == 1)
    {
        echo = speex_echo_state_init(frameSize, filterLength);
    }
    else
    {
        echo = speex_echo_state_init_mc(frameSize, filterLength, channels, channels);
    }

    int denoise = values[DenoiseEnabled] > 0.5f ? 1 : 0;
    int noiseSuppress = static_cast<int>(values[DenoiseLevelDb]);
    int echoSuppress = static_cast<int>(values[DenoiseLevelDb]);
    int echoSuppressActive = echoSuppress / 2;

    preprocess.resize(channels, nullptr);
    for (unsigned int c = 0; c < channels; ++c)
    {
        preprocess[c] = speex_preprocess_state_init(frameSize, sampleRate);
        if (echo != nullptr)
        {
            speex_preprocess_ctl(preprocess[c], SPEEX_PREPROCESS_SET_ECHO_STATE, echo);
            speex_preprocess_ctl(preprocess[c], SPEEX_PREPROCESS_SET_ECHO_SUPPRESS, &echoSuppress);
            speex_preprocess_ctl(preprocess[c], SPEEX_PREPROCESS_SET_ECHO_SUPPRESS_ACTIVE, &echoSuppressActive);
        }
        speex_preprocess_ctl(preprocess[c], SPEEX_PREPROCESS_SET_DENOISE, &denoise);
        speex_preprocess_ctl(preprocess[c], SPEEX_PREPROCESS_SET_NOISE_SUPPRESS, &noiseSuppress);
    }
}

EchoCancellation::State::~State()
{
    for (auto *state : preprocess)
    {
        if (state != nullptr)
            speex_preprocess_state_destroy(state);
    }
    if (echo != nullptr)
        speex_echo_state_destroy(echo);
}

EchoCancellation::EchoCancellation(unsigned int sampleRate, unsigned int channels)
    : mSampleRate(sampleRate > 0 ? sampleRate : 44100)
{
    for (int param = 0; param < ParamCount; param++)
    {
        mValues[param] = kParams[param].defaultVal;
    }
    mState = std::make_unique<State>(mSampleRate, channels, mValues);
    mChannels.store(mState->channels);
}

EchoCancellation::~EchoCancellation() {}

float EchoCancellation::paramDefault(int param)
{
    if (param < 0 || param >= ParamCount)
        return 0.0f;
    return kParams[param].defaultVal;
}

int EchoCancellation::filterLengthFor(float lengthMs) const
{
    return tailFrames(mSampleRate, speexFrameSize(mSampleRate), lengthMs);
}

int EchoCancellation::getParamCount() const
{
    return ParamCount;
}

float EchoCancellation::getParamMax(int param) const
{
    if (param < 0 || param >= ParamCount)
        return 0.0f;
    return kParams[param].maxVal;
}

float EchoCancellation::getParamMin(int param) const
{
    if (param < 0 || param >= ParamCount)
        return 0.0f;
    return kParams[param].minVal;
}

float EchoCancellation::getParamDef(int param) const
{
    return paramDefault(param);
}

std::string EchoCancellation::getParamName(int param) const
{
    return paramName(param);
}

std::string EchoCancellation::paramName(int param)
{
    if (param < 0 || param >= ParamCount)
        return "Unknown";
    switch (static_cast<Params>(param))
    {
    case FilterLengthMs:
        return "Filter Length (ms)";
    case DenoiseEnabled:
        return "Denoise Enabled";
    case DenoiseLevelDb:
        return "Denoise Level (dB)";
    default:
        return "Unknown";
    }
}

void EchoCancellation::setParamValue(int param, float value)
{
    if (param < 0 || param >= ParamCount || !std::isfinite(value))
        return;
    const ParamInfo &range = kParams[param];
    value = std::clamp(value, range.minVal, range.maxVal);

    if (param == FilterLengthMs)
    {
        // Another tail needs another Speex state: built here, without the
        // lock, which the audio thread waits for, and swapped in with it. As
        // before, what was queued in the old one is dropped.
        std::array<float, ParamCount> values;
        unsigned int channels;
        int currentLength;
        {
            std::lock_guard<FastMutex> lock(mMutex);
            values = mValues;
            channels = mState->channels;
            currentLength = mState->filterLength;
        }
        values[param] = value;
        std::unique_ptr<State> next;
        if (filterLengthFor(value) != currentLength)
            next = std::make_unique<State>(mSampleRate, channels, values);
        {
            std::lock_guard<FastMutex> lock(mMutex);
            mValues[param] = value;
            if (next && mState->channels == channels)
                mState.swap(next);
        }
        // The old state is destroyed here, without the lock.
        return;
    }

    std::lock_guard<FastMutex> lock(mMutex);
    mValues[param] = value;
    if (param == DenoiseEnabled)
    {
        int denoise = value > 0.5f ? 1 : 0;
        for (auto *state : mState->preprocess)
        {
            if (state != nullptr)
                speex_preprocess_ctl(state, SPEEX_PREPROCESS_SET_DENOISE, &denoise);
        }
    }
    else if (param == DenoiseLevelDb)
    {
        int noiseSuppress = static_cast<int>(value);
        int echoSuppress = static_cast<int>(value);
        int echoSuppressActive = echoSuppress / 2;
        for (auto *state : mState->preprocess)
        {
            if (state != nullptr)
            {
                speex_preprocess_ctl(state, SPEEX_PREPROCESS_SET_NOISE_SUPPRESS, &noiseSuppress);
                if (mState->echo != nullptr)
                {
                    speex_preprocess_ctl(state, SPEEX_PREPROCESS_SET_ECHO_SUPPRESS, &echoSuppress);
                    speex_preprocess_ctl(state, SPEEX_PREPROCESS_SET_ECHO_SUPPRESS_ACTIVE, &echoSuppressActive);
                }
            }
        }
    }
}

float EchoCancellation::getParamValue(int param) const
{
    if (param < 0 || param >= ParamCount)
        return 0.0f;
    std::lock_guard<FastMutex> lock(mMutex);
    return mValues[param];
}

void EchoCancellation::feedPlaybackData(const void *pData, ma_uint32 frameCount, unsigned int channels, ma_format format)
{
    if (pData == nullptr || frameCount == 0 || channels == 0)
        return;

    // Converted and mixed to the channels of the filter before the lock is
    // taken: the audio thread waits for it.
    const unsigned int target = mChannels.load();
    const size_t totalInputSamples = static_cast<size_t>(frameCount) * channels;
    std::vector<spx_int16_t> inputS16(totalInputSamples);
    ma_pcm_convert(inputS16.data(), ma_format_s16, pData, format, totalInputSamples, ma_dither_mode_none);

    std::vector<spx_int16_t> mixed;
    const std::vector<spx_int16_t> *reference = &inputS16;
    if (channels != target)
    {
        mixed.resize(static_cast<size_t>(frameCount) * target);
        if (target == 1)
        {
            for (ma_uint32 i = 0; i < frameCount; i++)
            {
                int64_t sum = 0;
                for (unsigned int c = 0; c < channels; c++)
                    sum += inputS16[static_cast<size_t>(i) * channels + c];
                mixed[i] = static_cast<spx_int16_t>(sum / static_cast<int64_t>(channels));
            }
        }
        else if (channels == 1)
        {
            for (ma_uint32 i = 0; i < frameCount; i++)
            {
                for (unsigned int c = 0; c < target; c++)
                    mixed[static_cast<size_t>(i) * target + c] = inputS16[i];
            }
        }
        else
        {
            ma_channel_converter_config config = ma_channel_converter_config_init(
                ma_format_s16, channels, nullptr, target, nullptr, ma_channel_mix_mode_default);
            ma_channel_converter converter;
            if (ma_channel_converter_init(&config, nullptr, &converter) == MA_SUCCESS)
            {
                ma_channel_converter_process_pcm_frames(&converter, mixed.data(), inputS16.data(), frameCount);
                ma_channel_converter_uninit(&converter, nullptr);
            }
            else
            {
                const unsigned int common = std::min(channels, target);
                for (ma_uint32 i = 0; i < frameCount; i++)
                {
                    for (unsigned int c = 0; c < common; c++)
                        mixed[static_cast<size_t>(i) * target + c] = inputS16[static_cast<size_t>(i) * channels + c];
                    for (unsigned int c = common; c < target; c++)
                        mixed[static_cast<size_t>(i) * target + c] = 0;
                }
            }
        }
        reference = &mixed;
    }

    std::lock_guard<FastMutex> lock(mMutex);
    // Made again for other channels meanwhile: this block was mixed for the
    // old ones.
    if (mState->channels != target)
        return;
    // The ring keeps the newest values, and then the last 2 s are kept, as
    // the FIFO did.
    mState->ref.push(reference->data(), static_cast<unsigned int>(reference->size()));
    const size_t size = static_cast<size_t>(mState->ref.size());
    if (size > mState->refLimit)
        mState->ref.drop(static_cast<unsigned int>(size - mState->refLimit));
}

void EchoCancellation::process(void *pInput, ma_uint32 frameCount, unsigned int channels, ma_format format)
{
    processDuplex(pInput, nullptr, frameCount, channels, format);
}

void EchoCancellation::processDuplex(void *pInput, void *pOutput, ma_uint32 frameCount, unsigned int channels, ma_format format)
{
    if (pInput == nullptr || frameCount == 0 || channels == 0)
        return;

    // Destroyed after the lock is released.
    std::unique_ptr<State> replaced;
    std::lock_guard<FastMutex> lock(mMutex);

    if (mState->channels != channels)
    {
        // Not the channels the filter was made for: made again here, at the
        // cost of allocating on the audio thread.
        replaced = std::move(mState);
        mState = std::make_unique<State>(mSampleRate, channels, mValues);
        mChannels.store(mState->channels);
    }

    // A block larger than the buffers, which miniaudio does not deliver, is
    // processed in pieces.
    const size_t frameBytes = ma_get_bytes_per_frame(format, channels);
    auto *input = static_cast<unsigned char *>(pInput);
    auto *output = static_cast<unsigned char *>(pOutput);
    while (frameCount > 0)
    {
        const ma_uint32 frames = std::min(frameCount, kMaxBlockFrames);
        processBlock(*mState, input, output, frames, format);
        input += frames * frameBytes;
        if (output != nullptr)
            output += frames * frameBytes;
        frameCount -= frames;
    }
}

void EchoCancellation::processBlock(State &state, void *pInput, void *pOutput, ma_uint32 frameCount, ma_format format)
{
    const size_t totalSamples = static_cast<size_t>(frameCount) * state.channels;
    const size_t chunkSize = state.chunkSamples;

    // Convert near-end (mic) input to 16-bit PCM
    ma_pcm_convert(state.micBlock.data(), ma_format_s16, pInput, format, totalSamples, ma_dither_mode_none);
    state.mic.push(state.micBlock.data(), static_cast<unsigned int>(totalSamples));

    // If pOutput is provided (native duplex loopback), append to the reference
    if (pOutput != nullptr)
    {
        ma_pcm_convert(state.refBlock.data(), ma_format_s16, pOutput, format, totalSamples, ma_dither_mode_none);
        state.ref.push(state.refBlock.data(), static_cast<unsigned int>(totalSamples));
    }

    // If the reference is shorter than the mic (e.g. silence or no external
    // feed), pad it with silence
    while (state.ref.size() < state.mic.size())
    {
        const size_t missing = static_cast<size_t>(state.mic.size() - state.ref.size());
        state.ref.push(state.zeros.data(), static_cast<unsigned int>(std::min(missing, chunkSize)));
    }

    while (static_cast<size_t>(state.mic.size()) >= chunkSize && static_cast<size_t>(state.ref.size()) >= chunkSize)
    {
        state.mic.pop(state.micChunk.data(), static_cast<unsigned int>(chunkSize));
        state.ref.pop(state.refChunk.data(), static_cast<unsigned int>(chunkSize));
        speex_echo_cancellation(state.echo, state.micChunk.data(), state.refChunk.data(), state.chunkOut.data());

        if (state.channels == 1)
        {
            if (!state.preprocess.empty() && state.preprocess[0] != nullptr)
            {
                speex_preprocess_run(state.preprocess[0], state.chunkOut.data());
            }
        }
        else
        {
            for (unsigned int c = 0; c < state.channels; ++c)
            {
                if (c < state.preprocess.size() && state.preprocess[c] != nullptr)
                {
                    for (int i = 0; i < state.frameSize; ++i)
                    {
                        state.channelFrame[i] = state.chunkOut[i * state.channels + c];
                    }
                    speex_preprocess_run(state.preprocess[c], state.channelFrame.data());
                    for (int i = 0; i < state.frameSize; ++i)
                    {
                        state.chunkOut[i * state.channels + c] = state.channelFrame[i];
                    }
                }
            }
        }

        state.out.push(state.chunkOut.data(), static_cast<unsigned int>(chunkSize));
    }

    // The processed audio first; while there is not enough of it, the mic
    // input as it came.
    const size_t available = state.out.pop(state.outBlock.data(), static_cast<unsigned int>(totalSamples));
    if (available < totalSamples)
    {
        std::copy(state.micBlock.begin() + available, state.micBlock.begin() + totalSamples,
                  state.outBlock.begin() + available);
    }

    ma_pcm_convert(pInput, format, state.outBlock.data(), ma_format_s16, totalSamples, ma_dither_mode_none);
}
