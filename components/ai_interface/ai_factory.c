#include "ai_factory.h"

#include "douyin_api.h"

static esp_err_t ai_default_init(ai_client_t *client)
{
    (void)client;
    return douyin_init(NULL);
}

static esp_err_t ai_default_start(ai_client_t *client)
{
    (void)client;
    return douyin_start_session();
}

static esp_err_t ai_default_send(ai_client_t *client, const uint8_t *buffer, size_t len)
{
    (void)client;
    return douyin_send_audio(buffer, len);
}

static esp_err_t ai_default_poll(ai_client_t *client)
{
    (void)client;
    return douyin_receive_response();
}

static esp_err_t ai_default_end(ai_client_t *client)
{
    (void)client;
    return douyin_end_session();
}

static const ai_client_ops_t s_default_ops = {
    .init = ai_default_init,
    .start_session = ai_default_start,
    .send_audio = ai_default_send,
    .poll = ai_default_poll,
    .end_session = ai_default_end,
};

static ai_client_t s_default_client = {
    .name = "doubao-default",
    .ops = &s_default_ops,
    .ctx = NULL,
};

ai_client_t *ai_factory_get_default(void)
{
    return &s_default_client;
}
