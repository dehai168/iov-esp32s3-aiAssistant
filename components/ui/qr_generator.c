#include "qr_generator.h"

#include <string.h>

#include "esp_log.h"
#include "qrcodegen.h"

static const char *TAG = "qr_generator";

#define QR_ENCODE_MAX_VERSION 10

static uint8_t s_qrcode[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_ENCODE_MAX_VERSION)];
static uint8_t s_temp_buffer[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_ENCODE_MAX_VERSION)];

int qr_generate(qr_code_t *qr, const uint8_t *text, size_t text_len)
{
    char payload[256];

    if ((qr == NULL) || (text == NULL) || (text_len == 0U) || (text_len >= sizeof(payload))) {
        return -1;
    }

    memcpy(payload, text, text_len);
    payload[text_len] = '\0';

    if (!qrcodegen_encodeText(payload,
                              s_temp_buffer,
                              s_qrcode,
                              qrcodegen_Ecc_MEDIUM,
                              1,
                              QR_ENCODE_MAX_VERSION,
                              qrcodegen_Mask_AUTO,
                              true)) {
        ESP_LOGE(TAG, "encode failed for payload: %s", payload);
        return -1;
    }

    qr->size = qrcodegen_getSize(s_qrcode);
    ESP_LOGI(TAG, "encoded QR size=%d payload=%s", qr->size, payload);
    return 0;
}

int qr_get_module(const qr_code_t *qr, int row, int col)
{
    if ((qr == NULL) || (row < 0) || (col < 0) || (row >= qr->size) || (col >= qr->size)) {
        return 0;
    }

    return qrcodegen_getModule(s_qrcode, col, row) ? 1 : 0;
}
