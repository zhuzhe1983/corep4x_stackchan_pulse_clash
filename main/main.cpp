#include <cmath>
#include <cstdint>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "board_hal.hpp"
#include "stackchan_body.hpp"
#include "nfc_st25r3916.hpp"
#include "audio_synth.hpp"
#include "app_settings.hpp"
#include "gfx.hpp"
#include "game_ui.hpp"

static const char* TAG = "pulse_clash";

namespace {

enum class HwEventKind : uint8_t {
    NFC_TAG = 0,
    HEAD_PET,
    IMU_SHAKE,
};

struct HwEvent {
    HwEventKind kind;
    NfcTagEvent nfc;
};

QueueHandle_t g_hw_queue = nullptr;

uint32_t millis() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000ULL);
}

// Background task on Core 0: Servo choreography + 12 RGB LEDs + ST25R3916 NFC polling
// (Top Si12T head touch & IMU shake are intentionally disabled to prevent accidental interruptions.)
void hardwareWorkerTask(void*) {
    auto& body = StackChanBody::instance();
    auto& nfc  = NfcSt25r3916::instance();

    uint32_t last_nfc_ms = 0;

    while (true) {
        uint32_t now = millis();

        // 1. Update StackChan Body servos & 12 RGB LED animations
        body.tick(now);

        // 2. Poll ST25R3916 NFC reader every 90ms (~11 Hz snappy tap & write response)
        if (nfc.isReady() && (now - last_nfc_ms >= 90)) {
            last_nfc_ms = now;
            NfcTagEvent tag = nfc.pollOnce(now);
            if (tag.valid) {
                HwEvent ev = {};
                ev.kind = HwEventKind::NFC_TAG;
                ev.nfc = tag;
                xQueueSend(g_hw_queue, &ev, 0);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

} // namespace

extern "C" void app_main(void) {
    ESP_LOGI(TAG, "=== PULSE CLASH · StackChan Hot-Blooded Edition ===");

    // 1. Initialize NVS (used for servo calibration lookup)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    // 2. Initialize Board HAL (CoreP4X or CoreS3)
    auto& hal = BoardHal::instance();
    ESP_ERROR_CHECK(hal.init());
    ESP_LOGI(TAG, "Board: %s (%dx%d)", hal.boardName(), hal.screenWidth(), hal.screenHeight());

    // 3. Initialize Audio Synth (ES8311) & StackChan Body (PY32L020, SCS0009) & NFC (ST25R3916)
    AudioSynth::instance().init();
    StackChanBody::instance().init();
    NfcSt25r3916::instance().init();

    // Load saved user preferences (default: comfortable 38% brightness, gentle servos, mid volume)
    AppSettings::instance().loadAndApply();

    // Play hype boot chime!
    AudioSynth::instance().play(SfxId::TURN_START);

    // 4. Allocate shadow RGB565 canvas in PSRAM
    const int w = hal.screenWidth();
    const int h = hal.screenHeight();
    uint16_t* canvas_buf = static_cast<uint16_t*>(
        heap_caps_aligned_alloc(64, w * h * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!canvas_buf) {
        ESP_LOGE(TAG, "Failed to allocate %dx%d canvas!", w, h);
        return;
    }

    GfxCanvas canvas(canvas_buf, w, h);
    PulseClashUi ui;
    ui.init(w, h);

    // 5. Launch background hardware task on Core 0
    g_hw_queue = xQueueCreate(8, sizeof(HwEvent));
    xTaskCreatePinnedToCore(hardwareWorkerTask, "body_nfc_hw", 6144, nullptr, 3, nullptr, 0);

    // 6. Main 40-50 FPS Game & Manga Render Loop
    ESP_LOGI(TAG, "Entering PulseClash main duel loop!");
    uint32_t frame_count = 0;
    uint32_t fps_t0 = millis();
    bool fps_logged = false;
    while (true) {
        uint32_t frame_start = millis();

        // Drain hardware events (NFC tap, head pet, IMU shake)
        HwEvent hev;
        while (xQueueReceive(g_hw_queue, &hev, 0) == pdTRUE) {
            if (hev.kind == HwEventKind::NFC_TAG) {
                ui.onNfcTag(hev.nfc, frame_start);
            } else if (hev.kind == HwEventKind::HEAD_PET) {
                ui.onHeadPet(frame_start);
            } else if (hev.kind == HwEventKind::IMU_SHAKE) {
                ui.onImuShake(frame_start);
            }
        }

        // Poll capacitive touch
        TouchPoint tp = hal.readTouch();
        ui.onTouch(tp, frame_start);

        // Step game logic & bot AI
        ui.update(frame_start);

        // Render anime duel arena & blit to MIPI DSI display
        ui.render(canvas, frame_start);
        hal.presentFrame(canvas_buf);

        ++frame_count;
        if (!fps_logged && frame_count == 60) {
            uint32_t dt = millis() - fps_t0;
            float fps = (dt > 0) ? (60000.0f / dt) : 0.0f;
            ESP_LOGI(TAG, "Render check: 60 frames in %ums (%.1f FPS), internal_free=%u KiB, psram_free=%u KiB",
                     static_cast<unsigned>(dt), fps,
                     static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
                     static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
            fps_logged = true;
        }

        uint32_t elapsed = millis() - frame_start;
        if (elapsed < 22) {
            vTaskDelay(pdMS_TO_TICKS(22 - elapsed));
        } else {
            vTaskDelay(1);
        }
    }
}
