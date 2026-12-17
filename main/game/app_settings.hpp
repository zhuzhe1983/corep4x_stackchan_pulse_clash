#pragma once

#include <algorithm>
#include <cstdint>
#include "nvs.h"
#include "board_hal.hpp"
#include "audio_synth.hpp"
#include "i18n.hpp"
#include "stackchan_body.hpp"

struct AppSettings {
    uint8_t brightness     = 38;       // Default comfortable indoor brightness (12..92%)
    bool    audio_enabled  = true;     // Explicit Sound ON/OFF toggle
    uint8_t volume_level   = 2;        // 1=Low, 2=Mid, 3=High
    bool    servo_enabled  = true;     // Explicit Servo Motion ON/OFF toggle
    uint8_t servo_level    = 1;        // 1=Gentle, 2=Lively
    uint8_t turn_timer_sec = 0;        // 0=OFF, 30=30s
    Lang    language       = Lang::ZH; // 0=中文, 1=EN, 2=日本語

    static AppSettings& instance() {
        static AppSettings s;
        return s;
    }

    void loadAndApply() {
        nvs_handle_t h;
        if (nvs_open("pc_cfg", NVS_READONLY, &h) == ESP_OK) {
            uint8_t v = 0;
            if (nvs_get_u8(h, "bright", &v) == ESP_OK) brightness = std::clamp<uint8_t>(v, 12, 92);
            if (nvs_get_u8(h, "aud_en", &v) == ESP_OK) audio_enabled = (v != 0);
            if (nvs_get_u8(h, "vol", &v) == ESP_OK) {
                if (v == 0) {
                    audio_enabled = false;
                    volume_level = 2;
                } else {
                    volume_level = std::clamp<uint8_t>(v, 1, 3);
                }
            }
            if (nvs_get_u8(h, "srv_en", &v) == ESP_OK) servo_enabled = (v != 0);
            if (nvs_get_u8(h, "servo", &v) == ESP_OK) {
                if (v == 0) {
                    servo_enabled = false;
                    servo_level = 1;
                } else {
                    servo_level = std::clamp<uint8_t>(v, 1, 2);
                }
            }
            if (nvs_get_u8(h, "t_sec", &v) == ESP_OK) {
                turn_timer_sec = (v == 15) ? 15 : ((v >= 25) ? 30 : 0);
            }
            if (nvs_get_u8(h, "lang", &v) == ESP_OK && v < kLangCount) {
                language = static_cast<Lang>(v);
            }
            nvs_close(h);
        }
        applyAll();
    }

    void save() const {
        nvs_handle_t h;
        if (nvs_open("pc_cfg", NVS_READWRITE, &h) == ESP_OK) {
            nvs_set_u8(h, "bright", brightness);
            nvs_set_u8(h, "aud_en", audio_enabled ? 1 : 0);
            nvs_set_u8(h, "vol",    volume_level);
            nvs_set_u8(h, "srv_en", servo_enabled ? 1 : 0);
            nvs_set_u8(h, "servo",  servo_level);
            nvs_set_u8(h, "t_sec",  turn_timer_sec);
            nvs_set_u8(h, "lang",   static_cast<uint8_t>(language));
            nvs_commit(h);
            nvs_close(h);
        }
    }

    void applyAll() const {
        i18n::set(language);
        BoardHal::instance().setBacklight(brightness);
        static constexpr uint8_t kVolMap[4] = { 0, 48, 74, 96 };
        uint8_t vol_pct = audio_enabled ? kVolMap[std::clamp<uint8_t>(volume_level, 1, 3)] : 0;
        BoardHal::instance().setAudioVolume(vol_pct);
        AudioSynth::instance().setMuted(!audio_enabled);
        ServoIntensity sint = servo_enabled
            ? static_cast<ServoIntensity>(std::clamp<uint8_t>(servo_level, 1, 2))
            : ServoIntensity::OFF;
        StackChanBody::instance().setServoIntensity(sint);
    }
};
