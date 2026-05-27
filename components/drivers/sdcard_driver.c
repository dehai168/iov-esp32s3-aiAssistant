#include "sdcard_driver.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "board_config.h"
#include "driver_common.h"
#include "driver/sdmmc_default_configs.h"
#include "driver/sdmmc_host.h"
#include "esp_check.h"
#include "esp_vfs_fat.h"
#include "esp_log.h"
#include "sdmmc_cmd.h"

static sdmmc_card_t *s_card;

static const char *TAG = "sdcard";
static sdcard_state_t s_state = {
    .mounted = false,
    .mount_point = "/sdcard",
};

static void sdcard_probe_write_access(void)
{
    char probe_path[64];
    FILE *file = NULL;

    int written = snprintf(probe_path, sizeof(probe_path), "%s/%s", s_state.mount_point, "PROBE.TMP");
    if ((written <= 0) || ((size_t)written >= sizeof(probe_path))) {
        ESP_LOGW(TAG, "skip write probe, probe path truncated");
        return;
    }

    file = fopen(probe_path, "wb");
    if (file == NULL) {
        ESP_LOGW(TAG, "SD card write probe failed for %s (errno=%d)", probe_path, errno);
        return;
    }
    (void)fwrite("OK", 1, 2, file);
    (void)fclose(file);
    (void)remove(probe_path);
    ESP_LOGI(TAG, "SD card write probe OK: %s", s_state.mount_point);
}

static esp_err_t sdcard_try_mount(const board_config_t *board, int width, int max_freq_khz)
{
    esp_vfs_fat_sdmmc_mount_config_t mount_cfg = {
        .format_if_mount_failed = false,
        .max_files = 5,
        .allocation_unit_size = 16 * 1024,
        .disk_status_check_enable = false,
    };
    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    sdmmc_slot_config_t slot_cfg = SDMMC_SLOT_CONFIG_DEFAULT();

    host.max_freq_khz = max_freq_khz;
    slot_cfg.width = width;
    slot_cfg.clk = board->sd.clk;
    slot_cfg.cmd = board->sd.cmd;
    slot_cfg.d0 = board->sd.d0;
    slot_cfg.d1 = board->sd.d1;
    slot_cfg.d2 = board->sd.d2;
    slot_cfg.d3 = board->sd.d3;
    slot_cfg.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

    ESP_LOGI(TAG,
             "trying SD card mount: width=%d freq=%d clk=%d cmd=%d d0=%d d1=%d d2=%d d3=%d",
             width,
             max_freq_khz,
             board->sd.clk,
             board->sd.cmd,
             board->sd.d0,
             board->sd.d1,
             board->sd.d2,
             board->sd.d3);

    return esp_vfs_fat_sdmmc_mount(s_state.mount_point, &host, &slot_cfg, &mount_cfg, &s_card);
}

esp_err_t sdcard_init(void)
{
    const board_config_t *board = board_config_get();
    const int required_pins[] = {
        board->sd.clk,
        board->sd.cmd,
        board->sd.d0,
    };
    ESP_RETURN_ON_ERROR(board_require_pins(TAG, required_pins, sizeof(required_pins) / sizeof(required_pins[0])), TAG, "sd card pins not ready");

    if (!s_state.mounted) {
        esp_err_t err = sdcard_try_mount(board, 4, SDMMC_FREQ_DEFAULT);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "4-bit SD mount failed: %s, retrying 1-bit low-speed", esp_err_to_name(err));
            err = sdcard_try_mount(board, 1, SDMMC_FREQ_PROBING);
        }
        ESP_RETURN_ON_ERROR(err, TAG, "sdmmc mount failed");
        s_state.mounted = true;
        sdcard_probe_write_access();
    }

    ESP_LOGI(TAG,
             "SD card mounted at %s, clk=%d cmd=%d d0=%d d1=%d d2=%d d3=%d cs=%d",
             s_state.mount_point,
             board->sd.clk,
             board->sd.cmd,
             board->sd.d0,
             board->sd.d1,
             board->sd.d2,
             board->sd.d3,
             board->sd.cs);
    return ESP_OK;
}

esp_err_t sdcard_read_file(const char *path, void *buffer, size_t buffer_size, size_t *bytes_read)
{
    FILE *file = NULL;
    ESP_RETURN_ON_FALSE(s_state.mounted, ESP_ERR_INVALID_STATE, TAG, "sdcard not mounted");
    ESP_RETURN_ON_FALSE(path != NULL, ESP_ERR_INVALID_ARG, TAG, "path is null");
    ESP_RETURN_ON_FALSE(buffer != NULL, ESP_ERR_INVALID_ARG, TAG, "buffer is null");
    ESP_RETURN_ON_FALSE(buffer_size > 0U, ESP_ERR_INVALID_SIZE, TAG, "buffer size is zero");

    file = fopen(path, "rb");
    if (file == NULL) {
        if (bytes_read != NULL) {
            *bytes_read = 0U;
        }
        return ESP_ERR_NOT_FOUND;
    }

    size_t read_size = fread(buffer, 1, buffer_size, file);
    fclose(file);

    if (bytes_read != NULL) {
        *bytes_read = read_size;
    }
    return ESP_OK;
}

bool sdcard_file_exists(const char *path)
{
    if ((!s_state.mounted) || (path == NULL)) {
        return false;
    }

    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return false;
    }

    fclose(file);
    return true;
}

esp_err_t sdcard_list_files(const char *path)
{
    DIR *dir = NULL;
    struct dirent *entry = NULL;
    ESP_RETURN_ON_FALSE(path != NULL, ESP_ERR_INVALID_ARG, TAG, "path is null");

    dir = opendir(path);
    ESP_RETURN_ON_FALSE(dir != NULL, ESP_ERR_NOT_FOUND, TAG, "directory not found");

    while ((entry = readdir(dir)) != NULL) {
        ESP_LOGI(TAG, "file: %s/%s", path, entry->d_name);
    }
    closedir(dir);
    return ESP_OK;
}

const sdcard_state_t *sdcard_get_state(void)
{
    return &s_state;
}
