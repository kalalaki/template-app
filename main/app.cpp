#include <stdio.h>
#include "driver/gpio.h"
#include "compoents/led/RGB.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "compoents/audio/no_audio_codec.h"
#include "compoents/storage/SD_card.h"
#include "compoents/storage/wav_utils.h"

/* mic输入管脚配置 */
/* mic的L/R接地，表示只在i2s帧的左声道传输数据 */
#define Input_I2S_BCLK         GPIO_NUM_5    //时钟引脚
#define Input_I2S_WS          GPIO_NUM_6     //字选择引脚
#define Input_I2S_DIN         GPIO_NUM_7     //数据输入引脚

/* I2S放大器输出配置 */
/* spk接在I2S放大器上 */
#define Output_I2S_BCLK         GPIO_NUM_2    //时钟引脚
#define Output_I2S_WS          GPIO_NUM_1     //字选择引脚
#define Output_I2S_DOUT        GPIO_NUM_42     //数据输出引脚

/* 一个opus帧的时长（传输的最小单元） */
#define OPUS_FRAME_DURATION_MS 60

/* 这两个参数固定住 */
#define InPUT_SAMPLE_RATE     16000
#define OUTPUT_SAMPLE_RATE    16000

#define MOUNT_POINT "/sdcard"

static void led_task(void *args)
{
    LED led;
    while(1)
    {
        led.led_blinking();
    }
    vTaskDelete(NULL);
}

static void i2s_task(void *args)
{
    NoAudioCodecSimplex no_codec(InPUT_SAMPLE_RATE,OUTPUT_SAMPLE_RATE,
                                Input_I2S_BCLK,Input_I2S_WS,Input_I2S_DIN,
                                Output_I2S_BCLK,Output_I2S_WS,Output_I2S_DOUT);
    no_codec.EnableChannels();
    while(1)
    {
        std::vector<uint16_t> in_buffer;
        in_buffer.resize(InPUT_SAMPLE_RATE / 1000 * OPUS_FRAME_DURATION_MS);
        int read_samples = no_codec.ReadAudioData(in_buffer);
        printf("Read %d samples from I2S\n", read_samples);
        // 打印前10个样本点
        for (int i = 0; i < 10 && i < read_samples; i++) {
            printf("0x%04x ", in_buffer[i]);
        }
        printf("\n");

        // std::vector<uint16_t> out_buffer;
        // out_buffer.resize(read_samples);
        // // 简单的音频处理：直接复制输入到输出
        // for (int i = 0; i < read_samples; i++) {
        //     out_buffer[i] = in_buffer[i];
        // }
        int written_samples = no_codec.WriteAudioData(in_buffer);
        printf("Wrote %d samples to I2S\n", written_samples);
        // 打印前10个样本点
        for (int i = 0; i < 10 && i < written_samples;i++) {
                printf("0x%04x ", in_buffer[i]);
            }

        vTaskDelay(100 / portTICK_PERIOD_MS);
    }
    vTaskDelete(NULL);
}

/* 流式传输音频数据到sd卡 */
void transfer_AudioData_to_sd_as_wav(SD_card &sd_card, NoAudioCodecSimplex &audio_codec,int seconds,FILE *f)
{
    uint32_t total_sampels = audio_codec.input_sample_rate * seconds;
    uint32_t samples_per_frame = audio_codec.input_sample_rate / 1000 * OPUS_FRAME_DURATION_MS;
    /* 向上取整 */
    uint32_t frames_needed = (total_sampels + samples_per_frame - 1) / samples_per_frame;

    std::vector<uint16_t> audio_buffer(samples_per_frame);
    uint32_t total_written = 0;

    // 先预留 WAV 头位置（44 字节），后续再回写
    fseek(f, 44, SEEK_SET);

    for (uint32_t i = 0; i < frames_needed; i++) {
        int samples_read = audio_codec.ReadAudioData(audio_buffer);
        if (samples_read <= 0){
            printf("Failed to read audio data for frame %ld\n", i);
            break;
        }
        // 直接写入文件
        size_t written = fwrite(audio_buffer.data(), sizeof(uint16_t), samples_read, f);
        total_written += written;
        
        if ((i + 1) % 10 == 0) {
            printf("Streamed: %ld/%ld frames\n", i + 1, frames_needed);
        }
    }
    // 回到文件头，写入正确的 WAV 头
    fseek(f, 0, SEEK_SET);
    wav_write_header(f, audio_codec.input_sample_rate, 16, 1, total_written * sizeof(uint16_t));
    printf("WAV file header written, total samples: %ld\n", total_written);
    fclose(f);
}


static void test_mic(void)
{
    /* 初始化 SD 卡 */
    SD_card sd_card;

    /* 初始化 I2S 音频编解码器 */
    NoAudioCodecSimplex audio_codec(InPUT_SAMPLE_RATE, OUTPUT_SAMPLE_RATE,
                                   Input_I2S_BCLK, Input_I2S_WS, Input_I2S_DIN,
                                   Output_I2S_BCLK, Output_I2S_WS, Output_I2S_DOUT);
    // 检查是否初始化成功
    if (audio_codec.rx_chan == nullptr) {
        printf("ERROR: rx_chan is null\n");
        return;
    }
    audio_codec.EnableChannels();
    
    /* 录制 5 秒音频并保存为 WAV 文件 */

    /* 创建文件 */
    /* 注意文件格式 */
    const char *filename = MOUNT_POINT"/recorded_audio.wav";
    printf("opening file\n");
    FILE *f = fopen(filename, "wd");
    if (f == NULL) {
        printf("Failed to open file for writing: %s\n", filename);
        return;
    }
    transfer_AudioData_to_sd_as_wav(sd_card, audio_codec, 5,f);

    
}
extern "C" void app_main(void)
{
    int count = 0;
    
    /* 可选：启用 LED 和 I2S 环回任务 */
    // xTaskCreate(led_task, "led_task", 2048, NULL, 10, NULL);
    // xTaskCreate(i2s_task, "i2s_task", 8192, NULL, 10, NULL);

    /* 执行录音并保存 WAV 文件的测试 */
    test_mic();

    while(1)
    {
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
}