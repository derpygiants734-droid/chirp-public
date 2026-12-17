#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"
#define MA_NO_DEVICE_IO
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_GENERATION
#define MA_NO_ENCODING
#define MA_NO_FLAC
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#undef STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"
int decode(const void *bytes, size_t size, double start, double seconds, void *samples) {
  ma_decoder decoder;
  ma_decoder_config config = ma_decoder_config_init(ma_format_s16, 1, 44100);
  if (ma_decoder_init_memory(bytes, size, &config, &decoder) != MA_SUCCESS)
    return 0;
  ma_uint64 frames = 0;
  if (!start || ma_decoder_seek_to_pcm_frame(&decoder, (ma_uint64)(start * 44100)) == MA_SUCCESS)
    ma_decoder_read_pcm_frames(&decoder, samples, (ma_uint64)(seconds * 44100), &frames);
  ma_decoder_uninit(&decoder);
  return (int)frames * 2;
}
// Waveform overview for the Add sound view: the sample count at 8 kHz, then 1024 peak levels.
// Decoding happens on this PC. Nothing is sent anywhere.
int analyze(const void *bytes, size_t size, unsigned char *peaks, unsigned *count) {
  ma_decoder decoder;
  ma_decoder_config config = ma_decoder_config_init(ma_format_s16, 1, 8000);
  if (ma_decoder_init_memory(bytes, size, &config, &decoder) != MA_SUCCESS)
    return 0;
  enum { step = 80, limit = 3600 * 8000 / step };
  unsigned char *levels = (unsigned char *)malloc(limit);
  short chunk[step];
  ma_uint64 total = 0, got = 0;
  int n = 0;
  while (levels && n < limit &&
         ma_decoder_read_pcm_frames(&decoder, chunk, step, &got) == MA_SUCCESS && got) {
    int high = 0;
    for (ma_uint64 i = 0; i < got; i++) {
      int v = chunk[i] < 0 ? -chunk[i] : chunk[i];
      if (v > high)
        high = v;
    }
    levels[n++] = (unsigned char)(high >> 7);
    total += got;
    if (got < step)
      break;
  }
  ma_decoder_uninit(&decoder);
  if (!levels || n < 5) {
    free(levels);
    return 0;
  }
  for (int i = 0; i < 1024; i++) {
    int a = (int)((long long)i * n / 1024), b = (int)((long long)(i + 1) * n / 1024);
    unsigned char high = 0;
    for (int j = a; j < (b > a ? b : a + 1) && j < n; j++)
      if (levels[j] > high)
        high = levels[j];
    peaks[i] = high;
  }
  free(levels);
  *count = (unsigned)total;
  return 1;
}
