#ifndef OPUS_OGG_WRITER_H
#define OPUS_OGG_WRITER_H

#include "enums.h"
#include "miniaudio.h"
#include "opus_encoder_pipeline.h"

#include <ogg/ogg.h>
#include <string>
#include <vector>

namespace WriteAudio {

/// Writes Opus encoded audio into an Ogg Opus file.
class OpusOggWriter {
public:
  OpusOggWriter();
  ~OpusOggWriter();

  CaptureErrors init(const char *path, ma_device_config deviceConfig);
  CaptureErrors write(const void *pFramesIn, ma_uint64 frameCount);
  void close();

  bool isRecording() const;

private:
  void writeHeaderPages();
  void writePacket(const unsigned char *packet, int packetSize);
  void writePendingPacket(bool last);
  void writeOggPage(const ogg_page *page);
  void flushPages(bool endPage = false);

  bool mIsRecording;
  ma_device_config mDeviceConfig;
  OpusEncoderPipeline mPipeline;
  ogg_stream_state mOggStream;
  /// The frames at 48 kHz a decoder has given at the end of the last packet
  /// written, the ones it skips at the start included.
  ogg_int64_t mGranulePos;
  long mPacketNo;
  /// What a decoder skips at the start: the delay of the encoder.
  int mPreSkip;
  /// The last packet of the encoder. It is written when the next one comes,
  /// or by close(), which knows that it is the last and where the audio ends.
  std::vector<unsigned char> mPendingPacket;

#ifndef __EMSCRIPTEN__
  FILE *mFile;
#else
  std::string mFileName;
  std::vector<unsigned char> mData;
#endif
};

} // namespace WriteAudio

#endif // OPUS_OGG_WRITER_H
