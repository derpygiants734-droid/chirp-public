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
