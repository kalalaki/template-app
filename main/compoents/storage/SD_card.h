#pragma once
#include "esp_err.h"
#include <vector>
#include <stdint.h>
#include "sdmmc_cmd.h"


class SD_card{
private:
    
public:
    /* 我需要在不同函数使用这两个参量，所以把他放在属性中 */
    sdmmc_card_t *card = nullptr;   // 挂载时返回的指针
    sdmmc_host_t host{};            // 如需在析构时 free bus，可保存

    SD_card(/* args */);
    ~SD_card();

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

