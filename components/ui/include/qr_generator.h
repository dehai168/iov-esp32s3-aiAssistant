#pragma once

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// QR码版本（1-10）
#define QR_MAX_VERSION 10
#define QR_MAX_SIZE (10 * 4 + 17)  // 版本10的最大大小

typedef struct {
    uint8_t data[QR_MAX_SIZE * QR_MAX_SIZE];
    int size;
    int version;
} qr_code_t;

/**
 * @brief 生成 QR 码
 * @param qr 输出的 QR 码数据结构
 * @param text 输入的文本数据
 * @param text_len 文本长度
 * @return 0 成功, -1 失败
 */
int qr_generate(qr_code_t *qr, const uint8_t *text, size_t text_len);

/**
 * @brief 获取 QR 码模块值
 * @param qr QR 码数据结构
 * @param row 行索引
 * @param col 列索引
 * @return 1 为黑色（应该绘制），0 为白色
 */
int qr_get_module(const qr_code_t *qr, int row, int col);

#ifdef __cplusplus
}
#endif
