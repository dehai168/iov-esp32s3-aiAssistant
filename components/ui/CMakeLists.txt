idf_component_register(
    SRCS
        "ui_manager.c"
        "qr_code.c"
        "qr_generator.c"
        "qrcodegen.c"
        "gif_player.c"
        "ui_wifi_select.c"
        "ui_password_input.c"
        "ui_wifi_status.c"
        "ui_main_page.c"
        "ui_avatar.c"
        "avatar_image_rgb565.c"
    INCLUDE_DIRS "include" "."
    REQUIRES drivers system network
)
