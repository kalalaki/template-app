#pragma once
#include "esp_err.h"
#include <vector>
#include <stdint.h>


class SD_card{
private:
    /* data */
public:
    SD_card(/* args */);
    //~SD_card();

    esp_err_t s_example_write_file(const char *path, char *data);
    esp_err_t s_example_read_file(const char *path);
    
    /**
     * 保存音频数据为 WAV 文件
     * @param filename WAV 文件名（如 "/sdcard/record.wav"）
     * @param audio_data 音频数据（16-bit PCM）
     * @param num_samples 样本数
     * @param sample_rate 采样率（如 16000）
     * @param num_channels 通道数（1=单声道）
     * @return ESP_OK 成功，其他值表示失败
     */
    esp_err_t save_wav_file(const char *filename, const std::vector<uint16_t> &audio_data,
                           uint32_t sample_rate, uint16_t num_channels = 1);
};

