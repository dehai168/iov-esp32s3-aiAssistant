# API Reference

## System

- `event_bus_init()`: initialize event queue and subscription table
- `event_bus_publish()`: enqueue an application event
- `event_bus_dispatch_once()`: dispatch one event to subscribers

## Drivers

- `lcd_init()`, `lcd_write_frame()`, `lcd_set_brightness()`
- `rgb_led_init()`, `rgb_set_color()`, `rgb_blink()`, `rgb_breathing()`
- `es8311_init()`, `es8311_set_sample_rate()`, `es8311_set_mic_gain()`, `es8311_set_volume()`
  Note: register-level init, sample-rate setup, DAC volume control, mute control, and ADC PGA gain control are implemented for the current 256fs MCLK assumption
- `es7210_init()`, `es7210_set_mic_gain()`
  Note: ES7210 dual-mic ADC bring-up now follows Espressif's `esp_codec_dev` codec path and assumes the current board-level `DIN=11` routing inference
- `i2s_mic_init()`, `i2s_speaker_init()`, `i2s_read_mic_data()`, `i2s_write_speaker_data()`
  Note: speaker output uses ESP-IDF standard mode, microphone capture uses ESP-IDF TDM mode for the ES7210 path
- `sdcard_init()`, `sdcard_read_file()`, `sdcard_file_exists()`

## Network

- `wifi_init()`, `wifi_scan()`, `wifi_connect()`, `wifi_disconnect()`
- `nvs_save_wifi_config()`, `nvs_load_wifi_config()`, `nvs_clear_wifi_config()`
- `ws_connect()`, `ws_send_message()`, `ws_disconnect()`
- `http_client_get()`, `http_client_post()`

## UI

- `ui_init()`, `ui_register_page()`, `ui_switch_page()`, `ui_update_display()`
- `qr_generate_wifi_config()`, `gif_load()`, `gif_play()`

## Audio

- `audio_capture_start()`, `audio_capture_stop()`, `audio_get_buffer()`
  Note: capture now pulls real PCM data through `i2s_read_mic_data()` and reports live level based on sampled amplitude
- `aec_process()`
- `audio_encode_to_opus()`, `audio_decode_from_opus()`
- `audio_playback_start()`, `audio_playback_write()`
- `audio_pipeline_start()`, `audio_pipeline_process()`, `audio_pipeline_stop()`

## AI

- `ai_factory_get_default()`
- `douyin_init()`, `douyin_start_session()`, `douyin_send_audio()`, `douyin_end_session()`
- `process_ai_response()`
- `session_start()`, `session_end()`, `session_get_state()`
