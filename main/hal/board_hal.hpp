#pragma once

#include <cstddef>
#include <cstdint>
#include "driver/gpio.h"
#include "esp_err.h"

struct TouchPoint {
    bool pressed = false;
    int16_t x = 0;
    int16_t y = 0;
};

class BoardHal {
public:
    static BoardHal& instance();

    esp_err_t init();

    // Display geometry (CoreP4X: 480x480, CoreS3: 320x240)
    int screenWidth() const;
    int screenHeight() const;
    bool isSquareLayout() const { return screenWidth() == screenHeight(); }

    // Present an upright (0,0 = top-left) RGB565 framebuffer of size W*H
    void presentFrame(const uint16_t* fb_rgb565);
    void setBacklight(uint8_t percent);
    uint8_t getBacklight() const;

    // Capacitive screen touch (upright coordinates)
    TouchPoint readTouch();

    // Thread-safe shared internal I2C bus (used by Body PY32, Si12T, ST25R3916, IMU, etc.)
    bool i2cProbe(uint8_t addr7);
    esp_err_t i2cWrite(uint8_t addr7, const uint8_t* data, size_t len, uint32_t freq_hz = 100000);
    esp_err_t i2cRead(uint8_t addr7, uint8_t* out, size_t len, uint32_t freq_hz = 100000);
    esp_err_t i2cWriteRead(uint8_t addr7, const uint8_t* tx, size_t tx_len,
                           uint8_t* rx, size_t rx_len, uint32_t freq_hz = 100000);
    esp_err_t i2cWriteReg8(uint8_t addr7, uint8_t reg, uint8_t val, uint32_t freq_hz = 100000);
    esp_err_t i2cReadReg8(uint8_t addr7, uint8_t reg, uint8_t* val, uint32_t freq_hz = 100000);

    // Audio playback (16 kHz, 16-bit interleaved stereo PCM)
    bool audioReady() const;
    esp_err_t writeAudioStereo(const int16_t* stereo_samples, size_t frame_count);
    void setAudioVolume(uint8_t percent);

    // IMU shake detection (returns acceleration magnitude in g, ~1.0 at rest)
    bool readImuAccel(float& ax, float& ay, float& az);

    // StackChan Body servo bus UART pins (CoreP4X: G39/G12, CoreS3: G6/G7)
    gpio_num_t servoTxPin() const;
    gpio_num_t servoRxPin() const;

    // Board identification
    const char* boardName() const;
};
