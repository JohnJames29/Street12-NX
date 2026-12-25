/*
 * street12-nx (2026-12-24): FIFA Street's movies (EA .vp6 files, On2 VP6): app/src/cpu/street12_vp6_ffmpeg.cpp.
 * VP6F is VP6 with the picture's rows in the order they are coded. Both and what they select in configure
 * (vp6_decoder_select = "h264chroma hpeldsp huffman videodsp vp3dsp vp56dsp"). config.h includes it after WMV3's.
 */
#undef CONFIG_VP6_DECODER
#define CONFIG_VP6_DECODER 1
#undef CONFIG_VP6F_DECODER
#define CONFIG_VP6F_DECODER 1
#undef CONFIG_H264CHROMA
#define CONFIG_H264CHROMA 1
#undef CONFIG_HPELDSP
#define CONFIG_HPELDSP 1
#undef CONFIG_HUFFMAN
#define CONFIG_HUFFMAN 1
#undef CONFIG_VIDEODSP
#define CONFIG_VIDEODSP 1
#undef CONFIG_VP3DSP
#define CONFIG_VP3DSP 1
#undef CONFIG_VP56DSP
#define CONFIG_VP56DSP 1
