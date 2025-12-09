#include <stdio.h>
#include "driver/gpio.h"
#include "compoents/led/RGB.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "compoents/audio/no_audio_codec.h"
#include "compoents/storage/SD_card.h"
#include "compoents/storage/wav_utils.h"
#include <sys/stat.h>  // for struct stat / stat()
#include <sys/unistd.h> // for unlink()
#include "esp_log.h"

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

/* SD卡相关参数 */
#define MOUNT_POINT "/sdcard"
#define EXAMPLE_MAX_CHAR_SIZE    64
static const char *TAG = "sdcard";

void print_task_info(void)
{
    char buffer[512];
    vTaskList(buffer);
    printf("Task Name       State   Prio    Stack   Num\n");
    printf("*******************************************\n");
    printf("%s\n", buffer);
}

/* 打酱油的一个任务 */
static void led_task(void *args)
{
    LED led;
    while(1)
    {
        led.led_blinking();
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

/* 从sd卡中流式读取wav文件 */
void play_wav_from_sd(NoAudioCodecSimplex &audio_codec, const char *filename)
{
    printf("Attempting to play file: %s\n", filename);
    FILE *f = fopen(filename, "rb");
    if (f == NULL) {
        printf("Failed to open file for reading: %s\n", filename);
        return;
    }

    // 跳过 WAV 文件头（44字节）
    fseek(f, 44, SEEK_SET);

    // 创建一个与I2S帧大小匹配的缓冲区
    size_t samples_per_frame = audio_codec.output_sample_rate / 1000 * OPUS_FRAME_DURATION_MS;
    std::vector<uint16_t> audio_buffer(samples_per_frame);

    printf("Starting playback...\n");
    while (true) {
        // 从文件读取一帧数据
        size_t samples_read = fread(audio_buffer.data(), sizeof(uint16_t), samples_per_frame, f);
        
        if (samples_read == 0) {
            // 文件读取完毕
            printf("Playback finished.\n");
            break;
        }

        // 如果读取的样本数小于缓冲区大小，调整缓冲区以匹配
        if (samples_read < samples_per_frame) {
            audio_buffer.resize(samples_read);
        }

        // 将音频数据写入I2S进行播放
        audio_codec.WriteAudioData(audio_buffer);
    }

    fclose(f);
}


/* 测试麦克风模块 */
static void test_mic(void)
{
    /* 初始化 SD 卡 */
    SD_card sd_card;
    esp_err_t ret;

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
    
    /* 录制 若干秒音频并保存为 WAV 文件 */
    /* 创建文件 */
    /* 注意文件格式 */
    const char *file_path = MOUNT_POINT"/audio.wav";
    printf("opening file\n");

    FILE *f = fopen(file_path, "wb");
    if (f == NULL) {
        printf("Failed to open file for writing: %s\n", file_path);
        return;
    }
    transfer_AudioData_to_sd_as_wav(sd_card, audio_codec, 15 ,f);
    printf("Audio recording saved to %s\n", file_path);

}

/* 测试扬声器模块 */
static void test_spk(void)
{
    /* 初始化 SD 卡 */
    SD_card sd_card;
    esp_err_t ret;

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

    /* 播放 SD 卡中的 WAV 文件 */
    const char *file_path = MOUNT_POINT"/audio.wav";
    play_wav_from_sd(audio_codec, file_path);

}


extern "C" void app_main(void)
{
    int count = 0;
    
    /* 延时两秒让我接上串口 */
    vTaskDelay(2000 / portTICK_PERIOD_MS);
    /* 可选：启用 LED 和 I2S 环回任务 */
    // xTaskCreate(led_task, "led_task", 2048, NULL, 10, NULL);
    // xTaskCreate(i2s_task, "i2s_task", 8192, NULL, 10, NULL);

    /* 执行录音并保存 WAV 文件的测试 */
    test_mic();

    printf("Waiting 2 seconds before playback...\n");
    vTaskDelay(2000 / portTICK_PERIOD_MS);
    /* 执行播放 WAV 文件的测试 */
    test_spk();
    /* 测试sd卡 */
    //test_SD_card();

    while(1)
    {
        //vTaskDelay(1000 / portTICK_PERIOD_MS);
        /* 打印任务状态 */
        print_task_info();
    }
}