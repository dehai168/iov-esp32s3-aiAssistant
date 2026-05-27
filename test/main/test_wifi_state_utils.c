#include "unity.h"
#include "wifi_state_utils.h"

TEST_CASE("wifi portal status maps connected state", "[wifi]")
{
    wifi_state_t state = {
        .status = WIFI_STATUS_CONNECTED,
        .credentials_available = true,
    };

    TEST_ASSERT_EQUAL_STRING("connected", wifi_portal_status_text(&state));
}

TEST_CASE("wifi portal status maps failed disconnect with credentials", "[wifi]")
{
    wifi_state_t state = {
        .status = WIFI_STATUS_DISCONNECTED,
        .credentials_available = true,
    };

    TEST_ASSERT_EQUAL_STRING("failed", wifi_portal_status_text(&state));
}

TEST_CASE("wifi portal status maps provisioning to idle", "[wifi]")
{
    wifi_state_t state = {
        .status = WIFI_STATUS_PROVISIONING,
        .credentials_available = false,
    };

    TEST_ASSERT_EQUAL_STRING("idle", wifi_portal_status_text(&state));
}

TEST_CASE("wifi json escape escapes quotes and backslashes", "[wifi]")
{
    char escaped[64];

    wifi_json_escape_string("my\"ssid\\name", escaped, sizeof(escaped));
    TEST_ASSERT_EQUAL_STRING("my\\\"ssid\\\\name", escaped);
}
