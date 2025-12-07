#include "driver/i2s_std.h"
#include "esp_err.h"
#include "driver/gpio.h"
#include "driver/i2s_types.h"
#include <vector>
#include "no_audio_codec.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "math.h"

/* mic输入管脚配置 */
/* mic的L/R接地，表示只在i2s帧的左声道传输数据 */
#define Input_I2S_BCLK         GPIO_NUM_5    //时钟引脚
#define Input_I2S_WS          GPIO_NUM_6     //字选择引脚
#define Input_I2S_DIN         GPIO_NUM_7     //数据输入引脚

/* I2S放大器输出配置 */
/* SD(SD_MODE)引脚是用来选择芯片输出哪个声道的音频数据，置高选择左声道 */
/* GAIN设置输出增益，接gnd可获得12dB增益 */
/* spk接在I2S放大器上 */
#define Output_I2S_BCLK         GPIO_NUM_2    //时钟引脚
#define Output_I2S_WS          GPIO_NUM_1     //字选择引脚
#define Output_I2S_DOUT        GPIO_NUM_42     //数据输出引脚

/* 一个opus帧的时长（传输的最小单元） */
#define OPUS_FRAME_DURATION_MS 60

/* 这两个参数固定住 */
#define InPUT_SAMPLE_RATE     16000
#define OUTPUT_SAMPLE_RATE    16000

    
// constructor，创建tx/rx通道并初始化，采用标准模式配置I2S外设,后续可以再调整
NoAudioCodecSimplex ::NoAudioCodecSimplex(uint32_t input_rate,uint32_t output_rate,gpio_num_t in_bclk,
                    gpio_num_t in_ws,gpio_num_t in_din,
                    gpio_num_t out_bclk,gpio_num_t out_ws,
                    gpio_num_t out_dout)
{
    // 存储输入输出采样率
    input_sample_rate = input_rate;
    output_sample_rate = output_rate;

    // 注册输入输出通道，选择用哪个外设
    i2s_chan_config_t rx_chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    ESP_ERROR_CHECK(i2s_new_channel(&rx_chan_cfg, NULL, &rx_chan));
    i2s_chan_config_t tx_chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);
    ESP_ERROR_CHECK(i2s_new_channel(&tx_chan_cfg, &tx_chan, NULL));

    // 初始化输入通道
    i2s_std_config_t rx_std_cfg = {
        /* 这里需要一个i2s_std_clk_config_t类型的结构体 */
        /* 可由宏I2S_STD_CLK_DEFAULT_CONFIG得到 */
        /* blck、ws的频率由采样率计算得到 */
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(input_sample_rate),

        /* 同上，这里在配置声道格式，可查看其所需具体的结构体形式 */
        /* 尽管INMP411数据是24位的,但我们采用32位的data_bit_width存储 */
        /* slot_mode选择接收单声道数据,左掩码即只接收左声道，另一声道忽略 */
        /* 关于data_bit_width、slot_bit_width、ws_width的关系可以参考： */
        /* https://docs.espressif.com/projects/esp-idf/zh_CN/stable/esp32/api-reference/peripherals/i2s.html#_CPPv419i2s_mclk_multiple_t */
        .slot_cfg ={            
            .data_bit_width = I2S_DATA_BIT_WIDTH_32BIT,
            .slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO,
            .slot_mode = I2S_SLOT_MODE_MONO,
            .slot_mask = I2S_STD_SLOT_LEFT,
            .ws_width = I2S_DATA_BIT_WIDTH_32BIT,
            .ws_pol = false,
            .bit_shift = true,
            #ifdef   I2S_HW_VERSION_2
                .left_align = true,
                .big_endian = false,
                .bit_order_lsb = false
            #endif
        },
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = in_bclk,
            .ws   = in_ws,
            .dout = I2S_GPIO_UNUSED,
            .din  = in_din,
            .invert_flags = {
                .mclk_inv = 0,
                .bclk_inv = 0,
                .ws_inv   = 0,
            },
        },
    };
    /* 以上述配置初始化rx通道 */
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx_chan, &rx_std_cfg));

    //接下来初始化输出通道，与上述配置相同流程相同
    i2s_std_config_t tx_std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(output_sample_rate),
        .slot_cfg ={
            .data_bit_width = I2S_DATA_BIT_WIDTH_32BIT,
            .slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO,
            .slot_mode = I2S_SLOT_MODE_MONO,
            .slot_mask = I2S_STD_SLOT_LEFT,
            .ws_width = I2S_DATA_BIT_WIDTH_32BIT,
            .ws_pol = false,
            .bit_shift = true,
            #ifdef   I2S_HW_VERSION_2
                .left_align = true,
                .big_endian = false,
                .bit_order_lsb = false
            #endif
        },
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = out_bclk,
            .ws   = out_ws,
            .dout = out_dout,
            .din  = I2S_GPIO_UNUSED,
            .invert_flags = {
                .mclk_inv = 0,
                .bclk_inv = 0,
                .ws_inv   = 0,
            },
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx_chan, &tx_std_cfg));
}


NoAudioCodecSimplex::~NoAudioCodecSimplex()
{
    if (rx_chan) {
        i2s_channel_disable(rx_chan);
        i2s_del_channel(rx_chan);
    }
    if (tx_chan) {
        i2s_channel_disable(tx_chan);
        i2s_del_channel(tx_chan);
    }
}


// 激活tx/rx通道
void NoAudioCodecSimplex ::NoAudioCodecSimplex:: EnableChannels()
{
    ESP_ERROR_CHECK(i2s_channel_enable(rx_chan));
    ESP_ERROR_CHECK(i2s_channel_enable(tx_chan));
}

// 读取一个opus帧时长的音频数据，返回读取到的样本点数
// 将32位的数据压缩到16位
int NoAudioCodecSimplex :: ReadAudioData(std::vector<uint16_t> &in_buffer)
{
    /* 计算样本点数，以单通道输入为例 */
    int samples = input_sample_rate / 1000 * OPUS_FRAME_DURATION_MS;
    std ::vector<int32_t> bit32_buffer(samples);
    size_t bytes_read;
    if (i2s_channel_read(rx_chan, bit32_buffer.data(), samples * sizeof(int32_t), &bytes_read, portMAX_DELAY) != ESP_OK) {
        printf("I2S read failed\n");
        return 0;
    }
    // 将32位数据限幅到16位存入in_buffer
    samples = bytes_read / sizeof(int32_t);
    for (int i = 0; i < samples; i++) {
        int32_t value = bit32_buffer[i] >> 12;
        in_buffer[i] = (value > INT16_MAX) ? INT16_MAX : (value < -INT16_MAX) ? -INT16_MAX : (int16_t)value;
    }
    return samples;
}

// 将out_buffer中的16位音频数据扩展至32位后写入I2S输出通道，返回写入的样本点数
int NoAudioCodecSimplex :: WriteAudioData(std::vector<uint16_t> &out_buffer)
{
    int samples = out_buffer.size();
    std::vector<int32_t> buffer(samples);

    // output_volume_: 0-100
    // volume_factor_: 0-65536
    int32_t volume_factor = pow(double(output_volume_) / 100.0, 2) * 65536;
    for (int i = 0; i < samples; i++) {
        int64_t temp = int64_t(out_buffer[i]) * volume_factor; // 使用 int64_t 进行乘法运算
        if (temp > INT32_MAX) {
            buffer[i] = INT32_MAX;
        } else if (temp < INT32_MIN) {
            buffer[i] = INT32_MIN;
        } else {
            buffer[i] = static_cast<int32_t>(temp);
        }
    }

    size_t bytes_written;
    ESP_ERROR_CHECK(i2s_channel_write(tx_chan, buffer.data(), samples * sizeof(int32_t), &bytes_written, portMAX_DELAY));
    return bytes_written / sizeof(int32_t);
}