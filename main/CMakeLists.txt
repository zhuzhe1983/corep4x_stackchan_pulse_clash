set(BOARD_SRCS "")
set(BOARD_REQS "")

if(IDF_TARGET STREQUAL "esp32p4")
    list(APPEND BOARD_SRCS "hal/board_p4x.cpp")
    list(APPEND BOARD_REQS "esp_lcd_st7102")
elseif(IDF_TARGET STREQUAL "esp32s3")
    list(APPEND BOARD_SRCS "hal/board_s3_stub.cpp")
endif()

idf_component_register(
    SRCS
        "main.cpp"
        ${BOARD_SRCS}
        "hal/stackchan_body.cpp"
        "hal/nfc_st25r3916.cpp"
        "hal/audio_synth.cpp"
        "game/card_db.cpp"
        "game/player_profile.cpp"
        "game/pulse_engine.cpp"
        "game/bot_mood.cpp"
        "game/assets_gen.cpp"
        "ui/gfx.cpp"
        "ui/ui_sprites_gen.cpp"
        "ui/vector_art.cpp"
        "ui/manga_face.cpp"
        "ui/game_ui.cpp"
    INCLUDE_DIRS
        "."
        "hal"
        "game"
        "ui"
    REQUIRES
        driver
        esp_driver_gpio
        esp_driver_i2c
        esp_driver_i2s
        esp_driver_uart
        esp_lcd
        esp_timer
        nvs_flash
        ${BOARD_REQS}
)

target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-missing-field-initializers)
