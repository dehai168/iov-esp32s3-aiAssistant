idf_component_register(
    SRCS
        "ai_factory.c"
        "douyin_api.c"
        "douyin_protocol_utils.c"
        "douyin_session_utils.c"
        "rtd_protocol.c"
        "ai_response_handler.c"
        "conversation_manager.c"
    INCLUDE_DIRS "include"
    REQUIRES system network audio config
)
