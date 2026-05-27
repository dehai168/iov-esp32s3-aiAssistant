idf_component_register(
    SRCS
        "audio_capture.c"
        "aec_processor.c"
        "audio_codec.c"
        "audio_playback.c"
        "audio_pipeline.c"
    INCLUDE_DIRS "include"
    REQUIRES drivers system config
)
