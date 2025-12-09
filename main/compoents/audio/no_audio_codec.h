#pragma once
#include "driver/i2s_std.h"
#include "esp_err.h"
#include "driver/gpio.h"
#include "driver/i2s_types.h"
#include <vector>


/* 无音频编解码器，使用数字麦克风及扬声器实现 */
/* 采用单工I2S采集数据音频 */
class NoAudioCodecSimplex {
public:
    uint32_t input_sample_rate;
    uint32_t output_sample_rate;
    uint32_t input_channels;
    uint32_t utput_channels;
    i2s_chan_handle_t rx_chan;
    i2s_chan_handle_t tx_chan;

    int output_volume_ = 10; // 用来改变输出音量

    NoAudioCodecSimplex(uint32_t input_rate,uint32_t output_rate,gpio_num_t in_bclk,
                       gpio_num_t in_ws,gpio_num_t in_din,
                       gpio_num_t out_bclk,gpio_num_t out_ws,
                       gpio_num_t out_dout);

    ~NoAudioCodecSimplex();

    void EnableChannels();

    int ReadAudioData(std::vector<uint16_t> &in_buffer);

    int WriteAudioData(std::vector<uint16_t> &out_buffer);


};