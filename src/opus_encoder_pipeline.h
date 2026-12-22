#ifndef OPUS_ENCODER_PIPELINE_H
#define OPUS_ENCODER_PIPELINE_H

#include "common.h"
#include "enums.h"
#include "miniaudio.h"

#include <opus/opus.h>
#include <functional>
#include <vector>

/// Encodes incoming audio to Opus packets.
///
/// The pipeline resamples the input to 48 kHz (if needed), converts it to
/// interleaved 16-bit PCM and feeds it to the Opus encoder in 20 ms frames.
/// Each produced packet is delivered through the [onPacket] callback.
class OpusEncoderPipeline {
public:
  OpusEncoderPipeline();
  ~OpusEncoderPipeline();

  /// Initialize the pipeline for the given capture format.
  CaptureErrors init(ma_format inputFormat, ma_uint32 inputChannels,
                       ma_uint32 inputSampleRate);

  /// Push a chunk of captured audio into the pipeline.
  ///
  /// Allocates nothing: the audio thread calls it. A chunk is converted in
  /// pieces of at most kMaxPieceFrames frames, for which init() reserves the
  /// buffers.
  void push(const void *input, ma_uint32 frameCount);

  /// Flush the remaining audio, padding with silence if necessary.
  ///
  /// [tailFrames] frames of silence, at 48 kHz, are encoded after the audio.
  /// The encoder is late by lookahead() frames: with that many the last of
  /// the audio comes out of a decoder.
  void flush(int tailFrames = 0);

  /// The delay of the encoder, in frames at 48 kHz: what a decoder gives
  /// before the first frame of the audio.
  int lookahead() const { return lookahead_; }

  /// The frames at 48 kHz given to the encoder since init(), without the
  /// silence flush() adds.
  ma_uint64 frames() const { return frames_; }

  /// Release the encoder and resampler.
  void reset();

  /// Called for every encoded Opus packet.
  std::function<void(const unsigned char *packet, int packetSize)> onPacket;

  /// The largest packet onPacket is given, in bytes.
  static constexpr int kMaxPacketBytes = 4000;

private:
  static constexpr ma_uint32 OUTPUT_SAMPLE_RATE = 48000;
  static constexpr int FRAME_SIZE_MS = 20;
  /// The most input frames converted at once by push().
  static constexpr ma_uint32 kMaxPieceFrames = 1024;

  int opusFrameSize() const {
    return (OUTPUT_SAMPLE_RATE * FRAME_SIZE_MS) / 1000;
  }

  void pushPiece(const void *input, ma_uint32 frameCount);
  void encodeAvailableFrames();

  ma_format inputFormat_;
  ma_uint32 channels_;
  ma_uint32 inputSampleRate_;

  OpusEncoder *encoder_;
  ma_resampler resampler_;
  bool resamplerInitialized_;
  bool needResample_;
  int lookahead_;
  ma_uint64 frames_;

  std::vector<opus_int16> formatBuffer_;
  std::vector<opus_int16> resampleBuffer_;
  std::vector<opus_int16> opusBuffer_;
  std::vector<unsigned char> packetBuffer_;
};

#endif // OPUS_ENCODER_PIPELINE_H
