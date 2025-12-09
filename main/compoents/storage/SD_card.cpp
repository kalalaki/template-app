#include "SD_card.h"
#include "wav_utils.h"
#include <string.h>
#include <sys/unistd.h>
#include <sys/stat.h>
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
//#include "sd_test_io.h"
#include "esp_log.h"

static const char *TAG = "sdcard";
#define MOUNT_POINT "/sdcard"
#define EXAMPLE_MAX_CHAR_SIZE    64

#define PIN_NUM_MISO  GPIO_NUM_20
#define PIN_NUM_MOSI  GPIO_NUM_19
#define PIN_NUM_CLK   GPIO_NUM_21
#define PIN_NUM_CS    GPIO_NUM_47

SD_card::SD_card(/* args */)
{
    esp_err_t ret;

    /* mount_config是一个用来配置挂载文件系统的结构体 */
    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files = 5,
        .allocation_unit_size = 16 * 1024
    };

    /* card结构体包含了sd卡的重要信息 */
    /* 注释掉是因为在类中定义了 */
    //sdmmc_card_t *card;
    const char mount_point[] = MOUNT_POINT;
    ESP_LOGI(TAG, "Initializing SD card");

    /* 主机控制器描述符 */
    host = SDSPI_HOST_DEFAULT();
    host.slot = SPI2_HOST; // 使用 SPI2 主机

    /* SPI总线配置结构体 */
    spi_bus_config_t bus_cfg = {
    .mosi_io_num = PIN_NUM_MOSI,
    .miso_io_num = PIN_NUM_MISO,
    .sclk_io_num = PIN_NUM_CLK,
    .quadwp_io_num = -1,
    .quadhd_io_num = -1,
    .max_transfer_sz = 4000,
    };
    /* 初始化spi总线 */
    ret = spi_bus_initialize(SPI2_HOST, &bus_cfg, SDSPI_DEFAULT_DMA);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize bus.");
        return;
    }

    /* SPI设备配置结构体，slot（卡槽） */
    /* 如果有cd(卡检测信号) 或者（WP）写保护信号，需要再添加这些引脚*/
    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_config.gpio_cs = PIN_NUM_CS;
    slot_config.host_id = SPI2_HOST;

    /* 这是 ESP-IDF 用于SPI模式挂载SD卡并连接FAT文件系统的核心函数 */
    ESP_LOGI(TAG, "Mounting filesystem");
    ret = esp_vfs_fat_sdspi_mount(mount_point, &host, &slot_config, &mount_config, &card);
    if (ret != ESP_OK) {
        if (ret == ESP_FAIL) {
            ESP_LOGE(TAG, "Failed to mount filesystem. "
                     "If you want the card to be formatted, set the CONFIG_EXAMPLE_FORMAT_IF_MOUNT_FAILED menuconfig option.");
        } else {
            ESP_LOGE(TAG, "Failed to initialize the card (%s). "
                     "Make sure SD card lines have pull-up resistors in place.", esp_err_to_name(ret));
#ifdef CONFIG_EXAMPLE_DEBUG_PIN_CONNECTIONS
            check_sd_card_pins(&config, pin_count);
#endif
        }
        return;
    }
    ESP_LOGI(TAG, "Filesystem mounted");

    /* 打印一下sd卡的特性 */
    sdmmc_card_print_info(stdout, card);
};

SD_card::~SD_card()
{
    /* 卸载SD卡文件系统 */
    esp_vfs_fat_sdcard_unmount(MOUNT_POINT, card);
    ESP_LOGI(TAG, "Card unmounted");

    /* 释放SPI总线 */
    spi_bus_free(SPI2_HOST);
}

esp_err_t SD_card ::s_example_write_file(const char *path, char *data)
{
    ESP_LOGI(TAG, "Opening file %s", path);
    FILE *f = fopen(path, "w");
    if (f == NULL) {
        ESP_LOGE(TAG, "Failed to open file for writing");
        return ESP_FAIL;
    }
    fprintf(f, data);
    fclose(f);
    ESP_LOGI(TAG, "File written");

    return ESP_OK;
}

esp_err_t SD_card :: s_example_read_file(const char *path)
{
    ESP_LOGI(TAG, "Reading file %s", path);
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        ESP_LOGE(TAG, "Failed to open file for reading");
        return ESP_FAIL;
    }
    char line[EXAMPLE_MAX_CHAR_SIZE];
    fgets(line, sizeof(line), f);
    fclose(f);

    // strip newline
    char *pos = strchr(line, '\n');
    if (pos) {
        *pos = '\0';
    }
    ESP_LOGI(TAG, "Read from file: '%s'", line);

    return ESP_OK;
}

esp_err_t SD_card::save_wav_file(const char *filename, const std::vector<uint16_t> &audio_data,
                                uint32_t sample_rate, uint16_t num_channels)
{
    if (audio_data.empty()) {
        ESP_LOGE(TAG, "Audio data is empty");
        return ESP_ERR_INVALID_ARG;
    }

    // 打开文件
    FILE *f = fopen(filename, "wb");
    if (f == NULL) {
        ESP_LOGE(TAG, "Failed to open file for writing: %s", filename);
        return ESP_FAIL;
    }

    // 计算音频数据大小（字节）
    uint32_t data_len = audio_data.size() * sizeof(uint16_t);
    
    // 写入 WAV 文件头
    wav_write_header(f, sample_rate, 16, num_channels, data_len);
    
    // 写入音频数据
    size_t written = fwrite(audio_data.data(), sizeof(uint16_t), audio_data.size(), f);
    if (written != audio_data.size()) {
        ESP_LOGE(TAG, "Failed to write audio data. Expected %lu, wrote %lu", 
                 audio_data.size(), written);
        fclose(f);
        return ESP_FAIL;
    }

    fclose(f);
    ESP_LOGI(TAG, "WAV file saved successfully: %s (%lu samples, %.1f seconds)", 
             filename, audio_data.size(), (float)audio_data.size() / sample_rate);

    return ESP_OK;
}