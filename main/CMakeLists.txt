idf_component_register(
    SRCS
        "main.c"
        "app_state_machine.c"
        "task_manager.c"
        "device_control.c"
    INCLUDE_DIRS "."
    REQUIRES system config drivers network ui audio ai_interface
)
