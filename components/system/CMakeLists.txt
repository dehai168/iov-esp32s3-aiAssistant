idf_component_register(
    SRCS
        "event_bus.c"
        "logger.c"
        "res_manager.c"
    INCLUDE_DIRS "include"
    REQUIRES freertos esp_timer nvs_flash config drivers
)
