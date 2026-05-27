#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define UI_AVATAR_URL "https://lf-flow-web-cdn.doubao.com/obj/flow-doubao/doubao/web/doubao_avatar.png"

esp_err_t ui_avatar_init(void);
esp_err_t ui_avatar_show(void);
esp_err_t ui_avatar_refresh_from_url(void);

#ifdef __cplusplus
}
#endif
