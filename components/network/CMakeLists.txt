idf_component_register(
    SRCS
        "wifi_manager.c"
        "provisioning_server.c"
        "nvs_config.c"
        "api_config.c"
        "wifi_state_utils.c"
        "websocket_client.c"
        "http_client.c"
        "ota_manager.c"
    INCLUDE_DIRS "include"
    REQUIRES config nvs_flash system esp_wifi esp_event esp_netif lwip esp_http_server espressif__esp_websocket_client
)
