#include "opus_encoder_pipeline.h"

#include <algorithm>
#include <cstring>

OpusEncoderPipeline::OpusEncoderPipeline()
    : inputFormat_(ma_format_unknown), channels_(0), inputSampleRate_(0),
      encoder_(nullptr), resamplerInitialized_(false), needResample_(false),
      lookahead_(0), frames_(0) {}

OpusEncoderPipeline::~OpusEncoderPipeline() { reset(); }

void OpusEncoderPipeline::reset() {
  if (encoder_ != nullptr) {
    opus_encoder_destroy(encoder_);
    encoder_ = nullptr;
  }
  if (resamplerInitialized_) {
    ma_resampler_uninit(&resampler_, nullptr);
    resamplerInitialized_ = false;
  }
}

CaptureErrors OpusEncoderPipeline::init(ma_format inputFormat,
                                          ma_uint32 inputChannels,
                                          ma_uint32 inputSampleRate) {
  reset();

  inputFormat_ = inputFormat;
  channels_ = inputChannels;
  inputSampleRate_ = inputSampleRate;

  int opusErr = OPUS_OK;
  encoder_ = opus_encoder_create(
      static_cast<opus_int32>(OUTPUT_SAMPLE_RATE), static_cast<int>(channels_),
      OPUS_APPLICATION_AUDIO, &opusErr);
  if (encoder_ == nullptr || opusErr != OPUS_OK) {
    reset();
    return captureInitFailed;
  }

  opus_encoder_ctl(encoder_, OPUS_SET_BITRATE(64000));

  opus_int32 lookahead = 0;
  if (opus_encoder_ctl(encoder_, OPUS_GET_LOOKAHEAD(&lookahead)) != OPUS_OK ||
      lookahead < 0) {
    lookahead = 0;
  }
  lookahead_ = static_cast<int>(lookahead);
  frames_ = 0;
  opusBuffer_.clear();

  needResample_ = (inputSampleRate_ != OUTPUT_SAMPLE_RATE);
  if (needResample_) {
    ma_resampler_config config = ma_resampler_config_init(
        ma_format_s16, channels_, inputSampleRate_, OUTPUT_SAMPLE_RATE,
        ma_resample_algorithm_linear);
    ma_result result = ma_resampler_init(&config, nullptr, &resampler_);
    if (result != MA_SUCCESS) {
      reset();
      return captureInitFailed;
    }
    resamplerInitialized_ = true;
  }

  // The most frames one piece gives at 48 kHz: the resampler gives the
  // ratio, rounded up, and one more frame when its position comes round.
  const ma_uint64 maxPieceOutput =
      needResample_ ? (static_cast<ma_uint64>(kMaxPieceFrames) *
                           OUTPUT_SAMPLE_RATE +
                       inputSampleRate_ - 1) / inputSampleRate_ + 2
                    : kMaxPieceFrames;
  formatBuffer_.reserve(static_cast<size_t>(kMaxPieceFrames) * channels_);
  resampleBuffer_.reserve(static_cast<size_t>(maxPieceOutput) * channels_);
  // What is left after encoding (less than one Opus frame), and one piece.
  opusBuffer_.reserve(
      (static_cast<size_t>(opusFrameSize()) + maxPieceOutput) * channels_);

  packetBuffer_.resize(kMaxPacketBytes);
  return captureNoError;
}

void OpusEncoderPipeline::push(const void *input, ma_uint32 frameCount) {
  if (encoder_ == nullptr || frameCount == 0) {
    return;
  }
  const size_t frameBytes = ma_get_bytes_per_frame(inputFormat_, channels_);
  const unsigned char *bytes = static_cast<const unsigned char *>(input);
  while (frameCount > 0) {
    const ma_uint32 piece = std::min(frameCount, kMaxPieceFrames);
    pushPiece(bytes, piece);
    bytes += static_cast<size_t>(piece) * frameBytes;
    frameCount -= piece;
  }
}

void OpusEncoderPipeline::pushPiece(const void *input, ma_uint32 frameCount) {
  const ma_uint64 sampleCount =
      static_cast<ma_uint64>(frameCount) * static_cast<ma_uint64>(channels_);
  formatBuffer_.resize(sampleCount);
  ma_pcm_convert(formatBuffer_.data(), ma_format_s16, input, inputFormat_,
                 sampleCount, ma_dither_mode_none);

  if (!needResample_) {
    opusBuffer_.insert(opusBuffer_.end(), formatBuffer_.begin(),
                       formatBuffer_.end());
    frames_ += frameCount;
  } else {
    ma_uint64 inputFrames = frameCount;
    ma_uint64 outputFrames = 0;
    ma_resampler_get_expected_output_frame_count(&resampler_, inputFrames,
                                                 &outputFrames);
    resampleBuffer_.resize(outputFrames * channels_);
    ma_resampler_process_pcm_frames(&resampler_, formatBuffer_.data(),
                                    &inputFrames, resampleBuffer_.data(),
                                    &outputFrames);
    resampleBuffer_.resize(outputFrames * channels_);
    opusBuffer_.insert(opusBuffer_.end(), resampleBuffer_.begin(),
                       resampleBuffer_.end());
    frames_ += outputFrames;
  }

  encodeAvailableFrames();
}

void OpusEncoderPipeline::encodeAvailableFrames() {
  const int frameSize = opusFrameSize();
  const int frameSamples = frameSize * static_cast<int>(channels_);

  // Consumed from the front, and moved once to the start at the end.
  size_t consumed = 0;
  while (opusBuffer_.size() - consumed >= static_cast<size_t>(frameSamples)) {
    const int packetSize = opus_encode(
        encoder_, opusBuffer_.data() + consumed, frameSize,
        packetBuffer_.data(), static_cast<opus_int32>(packetBuffer_.size()));
    if (packetSize > 0 && onPacket) {
      onPacket(packetBuffer_.data(), packetSize);
    }
    consumed += static_cast<size_t>(frameSamples);
  }
  if (consumed > 0) {
    opusBuffer_.erase(opusBuffer_.begin(),
                      opusBuffer_.begin() + static_cast<ptrdiff_t>(consumed));
  }
}

void OpusEncoderPipeline::flush(int tailFrames) {
  if (encoder_ == nullptr) {
    return;
  }

  const int frameSize = opusFrameSize();
  const int frameSamples = frameSize * static_cast<int>(channels_);

  if (tailFrames > 0) {
    opusBuffer_.insert(opusBuffer_.end(),
                       static_cast<size_t>(tailFrames) * channels_, 0);
    encodeAvailableFrames();
  }

  if (!opusBuffer_.empty()) {
    opusBuffer_.resize(frameSamples, 0);
    const int packetSize = opus_encode(
        encoder_, opusBuffer_.data(), frameSize, packetBuffer_.data(),
        static_cast<opus_int32>(packetBuffer_.size()));
    if (packetSize > 0 && onPacket) {
      onPacket(packetBuffer_.data(), packetSize);
    }
    opusBuffer_.clear();
  }
}
