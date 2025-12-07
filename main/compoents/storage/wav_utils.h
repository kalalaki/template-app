#pragma once

#include <stdio.h>
#include <stdint.h>
#include <string.h>

// WAV 文件头结构体（标准 PCM WAV 格式）
#pragma pack(1)
typedef struct {
    char riff_header[4];      // "RIFF"
    uint32_t file_size;       // 文件大小 - 8
    char wave_header[4];      // "WAVE"
    char fmt_header[4];       // "fmt "
    uint32_t fmt_chunk_size;  // 通常为 16（PCM）
    uint16_t audio_format;    // 1 = PCM
    uint16_t num_channels;    // 1 = Mono, 2 = Stereo
    uint32_t sample_rate;     // 16000, 44100, 48000 等
    uint32_t byte_rate;       // sample_rate * num_channels * bytes_per_sample
    uint16_t sample_alignment;// num_channels * bytes_per_sample
    uint16_t bits_per_sample; // 16, 24, 32
    char data_header[4];      // "data"
    uint32_t data_size;       // 音频数据的字节数
} WavHeader;
#pragma pack()

/**
 * 写入 WAV 文件头
 * @param f 文件指针
 * @param sample_rate 采样率
 * @param bits_per_sample 每个样本的位数（16、24、32）
 * @param num_channels 通道数（1=单声道，2=立体声）
 * @param data_len 音频数据的总字节数
 */
static inline void wav_write_header(FILE *f, uint32_t sample_rate, 
                                   uint16_t bits_per_sample, uint16_t num_channels, 
                                   uint32_t data_len) {
    WavHeader header;
    
    // 初始化 RIFF 头
    memcpy(header.riff_header, "RIFF", 4);
    header.file_size = 36 + data_len;
    memcpy(header.wave_header, "WAVE", 4);
    
    // fmt 子块
    memcpy(header.fmt_header, "fmt ", 4);
    header.fmt_chunk_size = 16;
    header.audio_format = 1;  // PCM
    header.num_channels = num_channels;
    header.sample_rate = sample_rate;
    header.byte_rate = sample_rate * num_channels * bits_per_sample / 8;
    header.sample_alignment = num_channels * bits_per_sample / 8;
    header.bits_per_sample = bits_per_sample;
    
    // data 子块
    memcpy(header.data_header, "data", 4);
    header.data_size = data_len;
    
    // 写入文件
    fwrite(&header, sizeof(WavHeader), 1, f);
}
