#include "board_hal.hpp"
#include "esp_log.h"

// CoreS3 (ESP32-S3, 320x240) ESP-IDF HAL blueprint.
// All game rules, dual-layout UI (Layout::forScreen(320, 240)), StackChan Body
// drivers (PY32L020, SCS0009, Si12T, ST25R3916), audio synth, and manga face
// renderer automatically target CoreS3 once ILI9342C SPI + FT6336U + AXP2101 +
// AW88298 are wired here.
static const char* TAG = "board_s3";

BoardHal& BoardHal::instance() {
    static BoardHal inst;
    return inst;
}

int BoardHal::screenWidth() const { return 320; }
int BoardHal::screenHeight() const { return 240; }
gpio_num_t BoardHal::servoTxPin() const { return GPIO_NUM_6; } // CoreS3 M5-Bus Pin 21
gpio_num_t BoardHal::servoRxPin() const { return GPIO_NUM_7; } // CoreS3 M5-Bus Pin 22
const char* BoardHal::boardName() const { return "CoreS3"; }
bool BoardHal::audioReady() const { return false; }

esp_err_t BoardHal::init() {
    ESP_LOGW(TAG, "CoreS3 ESP-IDF HAL stub — wire AXP2101/AW9523/ILI9342C/FT6336U/AW88298 here");
    return ESP_OK;
}

void BoardHal::presentFrame(const uint16_t*) {}
void BoardHal::setBacklight(uint8_t) {}
uint8_t BoardHal::getBacklight() const { return 38; }
TouchPoint BoardHal::readTouch() { return {}; }
bool BoardHal::i2cProbe(uint8_t) { return false; }
esp_err_t BoardHal::i2cWrite(uint8_t, const uint8_t*, size_t, uint32_t) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t BoardHal::i2cRead(uint8_t, uint8_t*, size_t, uint32_t) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t BoardHal::i2cWriteRead(uint8_t, const uint8_t*, size_t, uint8_t*, size_t, uint32_t) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t BoardHal::i2cWriteReg8(uint8_t, uint8_t, uint8_t, uint32_t) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t BoardHal::i2cReadReg8(uint8_t, uint8_t, uint8_t, uint32_t) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t BoardHal::writeAudioStereo(const int16_t*, size_t) { return ESP_ERR_NOT_SUPPORTED; }
void BoardHal::setAudioVolume(uint8_t) {}
bool BoardHal::readImuAccel(float&, float&, float&) { return false; }
