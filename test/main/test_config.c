#include <string.h>

#include "api_config.h"
#include "config.h"
#include "unity.h"

TEST_CASE("default app config validates", "[config]")
{
    const app_config_t *config = app_config_get_default();

    TEST_ASSERT_NOT_NULL(config);
    TEST_ASSERT_EQUAL(APP_CONFIG_VERSION, config->version);
    TEST_ASSERT_EQUAL(ESP_OK, app_config_validate(config));
}

TEST_CASE("invalid brightness is rejected", "[config]")
{
    app_config_t config = *app_config_get_default();

    config.ui.brightness = 101U;
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, app_config_validate(&config));
}

TEST_CASE("api config setter rejects oversize endpoint", "[config]")
{
    app_config_t config = *app_config_get_default();
    ai_config_data_t ai = config.ai;

    memset(ai.endpoint, 'a', sizeof(ai.endpoint) - 1U);
    ai.endpoint[sizeof(ai.endpoint) - 1U] = '\0';

    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_SIZE, api_config_set(&ai));
}

TEST_CASE("api config getter returns default values before override", "[config]")
{
    const ai_config_data_t *ai = api_config_get();

    TEST_ASSERT_NOT_NULL(ai);
    TEST_ASSERT_EQUAL_STRING(app_config_get_default()->ai.endpoint, ai->endpoint);
    TEST_ASSERT_EQUAL_STRING(app_config_get_default()->ai.model, ai->model);
}

TEST_CASE("api config setter stores override values", "[config]")
{
    ai_config_data_t ai = app_config_get_default()->ai;

    strncpy(ai.app_id, "123456789", sizeof(ai.app_id) - 1U);
    ai.app_id[sizeof(ai.app_id) - 1U] = '\0';
    strncpy(ai.api_key, "test-access-key", sizeof(ai.api_key) - 1U);
    ai.api_key[sizeof(ai.api_key) - 1U] = '\0';
    strncpy(ai.connect_id, "unit-test-connect", sizeof(ai.connect_id) - 1U);
    ai.connect_id[sizeof(ai.connect_id) - 1U] = '\0';

    TEST_ASSERT_EQUAL(ESP_OK, api_config_set(&ai));
    const ai_config_data_t *stored = api_config_get();
    TEST_ASSERT_EQUAL_STRING("123456789", stored->app_id);
    TEST_ASSERT_EQUAL_STRING("test-access-key", stored->api_key);
    TEST_ASSERT_EQUAL_STRING("unit-test-connect", stored->connect_id);
}
