#ifndef ECHO_CANCELLATION_H
#define ECHO_CANCELLATION_H

#include "generic_filter.h"
#include <speex/speex_echo.h>
#include <speex/speex_preprocess.h>

#include "../circular_buffer.h"
#include "../fast_mutex.h"
#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <vector>

class EchoCancellation : public GenericFilter
{
public:
    // Enum for filter parameters
    enum Params
    {
        FilterLengthMs,
        DenoiseEnabled,
        DenoiseLevelDb,
        ParamCount // Always keep this last; indicates the number of parameters
    };

    /// The most frames processDuplex() is given at once: the period
    /// Capture::init() asks miniaudio for, which calls back with exactly that
    /// many. Its buffers are sized for it; a larger block is processed in
    /// pieces.
    static constexpr unsigned int kMaxBlockFrames = 1024;

    /// Builds the Speex state for [channels] here, on the calling thread: the
    /// audio thread only uses it.
    explicit EchoCancellation(unsigned int sampleRate, unsigned int channels = 1);
    ~EchoCancellation();

    /// The default of [param], or 0 for an unknown one.
    static float paramDefault(int param);
    /// The name of [param], or "Unknown".
    static std::string paramName(int param);

    int getParamCount() const override;
    float getParamMax(int param) const override;
    float getParamMin(int param) const override;
    float getParamDef(int param) const override;
    std::string getParamName(int param) const override;
    void setParamValue(int param, float value) override;
    float getParamValue(int param) const override;

    void process(void *pInput, ma_uint32 frameCount, unsigned int channels, ma_format format) override;
    /// Allocates nothing, unless [channels] is not the count the filter was
    /// made for: then the state is made again here.
    void processDuplex(void *pInput, void *pOutput, ma_uint32 frameCount, unsigned int channels, ma_format format) override;
    void feedPlaybackData(const void *pData, ma_uint32 frameCount, unsigned int channels, ma_format format);

private:
    struct ParamInfo
    {
        float defaultVal;
        float minVal;
        float maxVal;
    };
    static const ParamInfo kParams[ParamCount];

    /// The Speex state of one configuration and every buffer the audio
    /// thread uses with it, sized when it is built. Built without mMutex
    /// held and swapped in with it.
    struct State
    {
        State(unsigned int sampleRate, unsigned int channels, const std::array<float, ParamCount> &values);
        ~State();
        State(const State &) = delete;
        State &operator=(const State &) = delete;

        const unsigned int channels;
        /// Frames in a Speex frame (10 ms), and of the echo tail.
        const int frameSize;
        const int filterLength;
        /// Samples, all channels: one Speex frame, the largest block, and
        /// the reference kept by feedPlaybackData() (2 s).
        const size_t chunkSamples;
        const size_t blockSamples;
        const size_t refLimit;

        SpeexEchoState *echo = nullptr;
        std::vector<SpeexPreprocessState *> preprocess;

        /// Near end waiting for a whole Speex frame, far end, and processed
        /// audio waiting to be given back.
        CircularBuffer<spx_int16_t> mic;
        CircularBuffer<spx_int16_t> ref;
        CircularBuffer<spx_int16_t> out;

        std::vector<spx_int16_t> micBlock;
        std::vector<spx_int16_t> refBlock;
        std::vector<spx_int16_t> outBlock;
        std::vector<spx_int16_t> micChunk;
        std::vector<spx_int16_t> refChunk;
        std::vector<spx_int16_t> chunkOut;
        std::vector<spx_int16_t> channelFrame;
        std::vector<spx_int16_t> zeros;
    };

    /// The echo tail for [lengthMs], in frames, as State computes it.
    int filterLengthFor(float lengthMs) const;
    void processBlock(State &state, void *pInput, void *pOutput, ma_uint32 frameCount, ma_format format);

    const unsigned int mSampleRate;
    std::array<float, ParamCount> mValues;
    std::unique_ptr<State> mState;
    /// The channels of mState, for feedPlaybackData() to mix the reference
    /// before it takes the lock.
    std::atomic<unsigned int> mChannels;

    /// Held by the audio thread while it uses mState, and by the calls that
    /// read or change the parameters or feed the reference.
    mutable FastMutex mMutex;
};

#endif // ECHO_CANCELLATION_H
