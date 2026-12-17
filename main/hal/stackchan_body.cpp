#include "stackchan_body.hpp"
#include "board_hal.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include "driver/uart.h"
#include "esp_log.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char* TAG = "stackchan_body";

namespace {

constexpr uint8_t kAddrPy32  = 0x6F; // StackChan Body IO Expander (VM_EN + 12 RGB LEDs)
constexpr uint8_t kAddrSi12t = 0x68; // StackChan Body Top 3-zone Capacitive Touch

// PY32L020 Registers (verified from StackChan-BSP PY32IOExpander.cpp)
constexpr uint8_t kPyRegVer     = 0x02;
constexpr uint8_t kPyRegModeL   = 0x03;
constexpr uint8_t kPyRegModeH   = 0x04;
constexpr uint8_t kPyRegOutL    = 0x05;
constexpr uint8_t kPyRegOutH    = 0x06;
constexpr uint8_t kPyRegPuL     = 0x09;
constexpr uint8_t kPyRegPuH     = 0x0A;
constexpr uint8_t kPyRegPdL     = 0x0B;
constexpr uint8_t kPyRegPdH     = 0x0C;
constexpr uint8_t kPyRegDrvL    = 0x13;
constexpr uint8_t kPyRegDrvH    = 0x14;
constexpr uint8_t kPyRegLedCfg  = 0x24;
constexpr uint8_t kPyRegLedRam  = 0x30;

// SCS0009 UART & protocol (verified from StackChan-BSP SCS.cpp / SCSCL.cpp)
constexpr uart_port_t kServoUart = UART_NUM_1;
constexpr int kServoBaud = 1000000;
constexpr uint8_t kServoYawId   = 1;
constexpr uint8_t kServoPitchId = 2;
constexpr uint8_t kScsInstRead  = 0x02;
constexpr uint8_t kScsInstWrite = 0x03;
constexpr uint8_t kScsRegTorque = 40;
constexpr uint8_t kScsRegGoalPos = 42;
constexpr uint8_t kScsRegPresPos = 56;

bool pyWriteBit(uint8_t reg_l, uint8_t reg_h, uint8_t pin, bool val) {
    auto& hal = BoardHal::instance();
    uint8_t reg = (pin < 8) ? reg_l : reg_h;
    uint8_t bit = (pin < 8) ? pin : (pin - 8);
    uint8_t cur = 0;
    if (hal.i2cReadReg8(kAddrPy32, reg, &cur, 100000) != ESP_OK) return false;
    if (val) cur |= (1u << bit);
    else cur &= ~(1u << bit);
    return hal.i2cWriteReg8(kAddrPy32, reg, cur, 100000) == ESP_OK;
}

uint16_t rgb888To565(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

void hsvToRgb(float h_deg, float s, float v, uint8_t& r, uint8_t& g, uint8_t& b) {
    while (h_deg < 0.0f) h_deg += 360.0f;
    while (h_deg >= 360.0f) h_deg -= 360.0f;
    float c = v * s;
    float x = c * (1.0f - fabsf(fmodf(h_deg / 60.0f, 2.0f) - 1.0f));
    float m = v - c;
    float rf = 0, gf = 0, bf = 0;
    if (h_deg < 60) { rf = c; gf = x; }
    else if (h_deg < 120) { rf = x; gf = c; }
    else if (h_deg < 180) { gf = c; bf = x; }
    else if (h_deg < 240) { gf = x; bf = c; }
    else if (h_deg < 300) { rf = x; bf = c; }
    else { rf = c; bf = x; }
    r = static_cast<uint8_t>(std::clamp((rf + m) * 255.0f, 0.0f, 255.0f));
    g = static_cast<uint8_t>(std::clamp((gf + m) * 255.0f, 0.0f, 255.0f));
    b = static_cast<uint8_t>(std::clamp((bf + m) * 255.0f, 0.0f, 255.0f));
}

} // namespace

StackChanBody& StackChanBody::instance() {
    static StackChanBody inst;
    return inst;
}

esp_err_t StackChanBody::init() {
    initExpander();
    initServos();
    initHeadTouch();
    return ESP_OK;
}

void StackChanBody::initExpander() {
    auto& hal = BoardHal::instance();
    // PY32L020 on StackChan Body may boot slowly after L3B power-on
    for (int attempt = 0; attempt < 6; ++attempt) {
        uint8_t ver = 0;
        if (hal.i2cReadReg8(kAddrPy32, kPyRegVer, &ver, 100000) == ESP_OK && ver != 0 && ver != 0xFF) {
            expander_ok_ = true;
            ESP_LOGI(TAG, "StackChan Body PY32L020 ready @0x6F (ver=0x%02X)", ver);
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(150));
    }
    if (!expander_ok_) {
        ESP_LOGW(TAG, "StackChan Body PY32L020 @0x6F not found (running in screen-only mode)");
        return;
    }

    // Pin 0 (IO1): VM_EN -> servo power boost enable (push-pull HIGH)
    pyWriteBit(kPyRegModeL, kPyRegModeH, 0, true);
    pyWriteBit(kPyRegPdL, kPyRegPdH, 0, false);
    pyWriteBit(kPyRegPuL, kPyRegPuH, 0, true);
    pyWriteBit(kPyRegDrvL, kPyRegDrvH, 0, false); // push-pull
    pyWriteBit(kPyRegOutL, kPyRegOutH, 0, true);
    vTaskDelay(pdMS_TO_TICKS(260));

    // Read StackChan Body INA226 @0x41 bus voltage (BAT+) for telemetry
    uint8_t ina_reg = 0x02;
    uint8_t ina_raw[2] = {};
    if (hal.i2cWriteRead(0x41, &ina_reg, 1, ina_raw, 2, 100000) == ESP_OK) {
        uint16_t raw_v = static_cast<uint16_t>((ina_raw[0] << 8) | ina_raw[1]);
        float vbat = raw_v * 0.00125f;
        ESP_LOGI(TAG, "StackChan Body INA226 @0x41: VBAT=%.2fV", vbat);
    }

    // Pin 13 (IO14): RGB WS2812 data line (12 LEDs)
    pyWriteBit(kPyRegModeL, kPyRegModeH, 13, true);
    pyWriteBit(kPyRegPdL, kPyRegPdH, 13, false);
    pyWriteBit(kPyRegPuL, kPyRegPuH, 13, true);
    pyWriteBit(kPyRegDrvL, kPyRegDrvH, 13, false); // push-pull
    hal.i2cWriteReg8(kAddrPy32, kPyRegLedCfg, 12, 100000);
    vTaskDelay(pdMS_TO_TICKS(60));

    uint8_t boot_rgb[12][3] = {};
    for (int i = 0; i < 12; ++i) {
        boot_rgb[i][0] = 0;
        boot_rgb[i][1] = 80;
        boot_rgb[i][2] = 120;
    }
    pushRgbFrame(boot_rgb);
}

void StackChanBody::initServos() {
    auto& hal = BoardHal::instance();

    uart_config_t ucfg = {};
    ucfg.baud_rate = kServoBaud;
    ucfg.data_bits = UART_DATA_8_BITS;
    ucfg.parity = UART_PARITY_DISABLE;
    ucfg.stop_bits = UART_STOP_BITS_1;
    ucfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    ucfg.source_clk = UART_SCLK_DEFAULT;

    if (uart_driver_install(kServoUart, 256, 256, 0, nullptr, 0) != ESP_OK) {
        ESP_LOGW(TAG, "Servo UART install failed");
        return;
    }
    uart_param_config(kServoUart, &ucfg);
    uart_set_pin(kServoUart, hal.servoTxPin(), hal.servoRxPin(), UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

    // Load NVS zero positions if previously calibrated (matches StackChan-BSP keys)
    nvs_handle_t nvs;
    if (nvs_open("servo", NVS_READONLY, &nvs) == ESP_OK) {
        int32_t z1 = -1, z2 = -1;
        if (nvs_get_i32(nvs, "zero_pos_1", &z1) == ESP_OK && z1 >= 0 && z1 <= 1000) yaw_zero_ = z1;
        if (nvs_get_i32(nvs, "zero_pos_2", &z2) == ESP_OK && z2 >= 0 && z2 <= 1000) pitch_zero_ = z2;
        nvs_close(nvs);
    }

    int p1 = readServoPos(kServoYawId);
    int p2 = readServoPos(kServoPitchId);
    if (p1 < 0 && p2 < 0) {
        vTaskDelay(pdMS_TO_TICKS(120));
        p1 = readServoPos(kServoYawId);
        p2 = readServoPos(kServoPitchId);
    }
    servo_ok_ = (p1 >= 0 || p2 >= 0 || expander_ok_);
    ESP_LOGI(TAG, "SCS0009 Servos (TX=%d RX=%d): yaw_raw=%d (zero=%d) pitch_raw=%d (zero=%d)",
             hal.servoTxPin(), hal.servoRxPin(), p1, yaw_zero_, p2, pitch_zero_);

    if (servo_ok_) {
        // Gentle center look toward player
        moveServos(0.0f, 22.0f, 450);
    }
}

void StackChanBody::initHeadTouch() {
    auto& hal = BoardHal::instance();
    if (!hal.i2cProbe(kAddrSi12t)) {
        ESP_LOGW(TAG, "Si12T top touch @0x68 not found");
        return;
    }
    // Same init sequence as StackChan-BSP Si12T.cpp
    hal.i2cWriteReg8(kAddrSi12t, 0x0A, 0x00, 100000);
    hal.i2cWriteReg8(kAddrSi12t, 0x0B, 0x00, 100000);
    hal.i2cWriteReg8(kAddrSi12t, 0x0C, 0x00, 100000);
    hal.i2cWriteReg8(kAddrSi12t, 0x0D, 0x00, 100000);
    hal.i2cWriteReg8(kAddrSi12t, 0x0E, 0x00, 100000);
    hal.i2cWriteReg8(kAddrSi12t, 0x0F, 0x00, 100000);
    hal.i2cWriteReg8(kAddrSi12t, 0x09, 0x0F, 100000);
    hal.i2cWriteReg8(kAddrSi12t, 0x09, 0x07, 100000);
    hal.i2cWriteReg8(kAddrSi12t, 0x08, 0x22, 100000);
    for (uint8_t r = 0x02; r <= 0x06; ++r) {
        hal.i2cWriteReg8(kAddrSi12t, r, 0x22, 100000);
    }
    touch_ok_ = true;
    ESP_LOGI(TAG, "Si12T 3-zone top touch ready @0x68");
}

HeadTouchState StackChanBody::readHeadTouch() {
    HeadTouchState st;
    if (!touch_ok_) return st;
    uint8_t val = 0;
    if (BoardHal::instance().i2cReadReg8(kAddrSi12t, 0x10, &val, 100000) == ESP_OK) {
        st.left   = ((val >> 0) & 0x03) != 0;
        st.center = ((val >> 2) & 0x03) != 0;
        st.right  = ((val >> 4) & 0x03) != 0;
    }
    return st;
}

void StackChanBody::writeServoPos(uint8_t id, uint16_t raw_pos, uint16_t time_ms) {
    // SCSCL uses BIG-ENDIAN (End = 1)
    uint8_t pkt[13];
    pkt[0] = 0xFF;
    pkt[1] = 0xFF;
    pkt[2] = id;
    pkt[3] = 9; // len = inst(1) + addr(1) + data(6) + chk(1)
    pkt[4] = kScsInstWrite;
    pkt[5] = kScsRegGoalPos;
    pkt[6] = static_cast<uint8_t>(raw_pos >> 8);
    pkt[7] = static_cast<uint8_t>(raw_pos & 0xFF);
    pkt[8] = static_cast<uint8_t>(time_ms >> 8);
    pkt[9] = static_cast<uint8_t>(time_ms & 0xFF);
    pkt[10] = 0; // speed H (0 = max speed controlled by time_ms)
    pkt[11] = 0; // speed L
    uint8_t sum = 0;
    for (int i = 2; i <= 11; ++i) sum += pkt[i];
    pkt[12] = static_cast<uint8_t>(~sum);

    uart_flush_input(kServoUart);
    uart_write_bytes(kServoUart, pkt, sizeof(pkt));
    uart_wait_tx_done(kServoUart, pdMS_TO_TICKS(10));
}

void StackChanBody::writeServoTorque(uint8_t id, bool enable) {
    uint8_t pkt[8];
    pkt[0] = 0xFF;
    pkt[1] = 0xFF;
    pkt[2] = id;
    pkt[3] = 4;
    pkt[4] = kScsInstWrite;
    pkt[5] = kScsRegTorque;
    pkt[6] = enable ? 1 : 0;
    uint8_t sum = pkt[2] + pkt[3] + pkt[4] + pkt[5] + pkt[6];
    pkt[7] = static_cast<uint8_t>(~sum);
    uart_write_bytes(kServoUart, pkt, sizeof(pkt));
    uart_wait_tx_done(kServoUart, pdMS_TO_TICKS(10));
}

int StackChanBody::readServoPos(uint8_t id) {
    uint8_t pkt[8];
    pkt[0] = 0xFF;
    pkt[1] = 0xFF;
    pkt[2] = id;
    pkt[3] = 4;
    pkt[4] = kScsInstRead;
    pkt[5] = kScsRegPresPos;
    pkt[6] = 2;
    uint8_t sum = pkt[2] + pkt[3] + pkt[4] + pkt[5] + pkt[6];
    pkt[7] = static_cast<uint8_t>(~sum);

    uart_flush_input(kServoUart);
    uart_write_bytes(kServoUart, pkt, sizeof(pkt));
    uart_wait_tx_done(kServoUart, pdMS_TO_TICKS(5));

    uint8_t rx[24] = {};
    int n = uart_read_bytes(kServoUart, rx, sizeof(rx), pdMS_TO_TICKS(25));
    // Half-duplex line: skip any TX echo and scan for status response packet (len == 4, id match)
    for (int i = 0; i + 7 < n; ++i) {
        if (rx[i] == 0xFF && rx[i + 1] == 0xFF && rx[i + 2] == id && rx[i + 3] == 4) {
            uint8_t chk = rx[i + 2] + rx[i + 3] + rx[i + 4] + rx[i + 5] + rx[i + 6];
            if (static_cast<uint8_t>(~chk) == rx[i + 7]) {
                // Skip exact TX echo (inst=0x02, addr=0x38, len=0x02)
                if (rx[i + 4] == kScsInstRead && rx[i + 5] == kScsRegPresPos && rx[i + 6] == 2) {
                    continue;
                }
                return (static_cast<int>(rx[i + 5]) << 8) | rx[i + 6];
            }
        }
    }
    ESP_LOGD(TAG, "readServoPos(id=%u) rx_n=%d first=%02X %02X %02X %02X",
             id, n, rx[0], rx[1], rx[2], rx[3]);
    if (n > 0) {
        ESP_LOGI(TAG, "readServoPos(id=%u) unparsed rx_n=%d: %02X %02X %02X %02X %02X %02X %02X %02X",
                 id, n, rx[0], rx[1], rx[2], rx[3], rx[4], rx[5], rx[6], rx[7]);
    }
    return -1;
}

void StackChanBody::moveServos(float yaw_deg, float pitch_deg, uint16_t time_ms) {
    if (!servo_ok_) return;
    // Safe mechanical limits (Pitch must stay inside 5..80 deg to avoid stall!)
    yaw_deg = std::clamp(yaw_deg, -55.0f, 55.0f);
    pitch_deg = std::clamp(pitch_deg, 8.0f, 76.0f);

    cur_yaw_ = yaw_deg;
    cur_pitch_ = pitch_deg;

    // 1 step = 0.3125 deg => steps = deg * 3.2
    int yaw_raw = std::clamp(static_cast<int>(std::lround(yaw_zero_ + yaw_deg * 3.2f)), 80, 920);
    int pitch_raw = std::clamp(static_cast<int>(std::lround(pitch_zero_ + pitch_deg * 3.2f)), 100, 920);

    writeServoPos(kServoYawId, static_cast<uint16_t>(yaw_raw), time_ms);
    vTaskDelay(pdMS_TO_TICKS(2));
    writeServoPos(kServoPitchId, static_cast<uint16_t>(pitch_raw), time_ms);
    torque_on_ = true;
    last_servo_cmd_ms_ = static_cast<uint32_t>(xTaskGetTickCount() * portTICK_PERIOD_MS);
}

void StackChanBody::releaseServoTorque() {
    if (!servo_ok_ || !torque_on_) return;
    writeServoTorque(kServoYawId, false);
    vTaskDelay(pdMS_TO_TICKS(2));
    writeServoTorque(kServoPitchId, false);
    torque_on_ = false;
}

void StackChanBody::playMotion(BodyMotion motion) {
    if (servo_intensity_ == ServoIntensity::OFF) return;
    pending_motion_ = motion;
    has_pending_motion_ = true;
}

void StackChanBody::setAmbientMood(BodyMotion ambient_mood) {
    if (ambient_mood != pending_ambient_ || ambient_mood != ambient_motion_) {
        pending_ambient_ = ambient_mood;
        has_pending_ambient_ = true;
    }
}

void StackChanBody::setServoIntensity(ServoIntensity level) {
    servo_intensity_ = level;
    if (level == ServoIntensity::OFF) {
        has_pending_motion_ = false;
        motion_active_ = false;
        moveServos(0.0f, 22.0f, 280);
    }
}

bool StackChanBody::isMoving(uint32_t now_ms) const {
    if (motion_active_ || has_pending_motion_) return true;
    return (now_ms - last_servo_cmd_ms_) < 650;
}

void StackChanBody::settleToAmbientPose(uint16_t time_ms) {
    // Always settle into ONE calm, upright, easy-to-tap posture and hold completely still!
    float scale = (servo_intensity_ == ServoIntensity::OFF) ? 0.0f
                : (servo_intensity_ == ServoIntensity::GENTLE) ? 0.5f : 1.0f;
    float yaw = 0.0f;
    float pitch = 22.0f;
    switch (ambient_motion_) {
        case BodyMotion::SMUG_SWAY:     yaw =  6.0f * scale; pitch = 22.0f + 3.0f * scale; break;
        case BodyMotion::TENSE_LEAN:    yaw =  0.0f;         pitch = 22.0f - 3.0f * scale; break;
        case BodyMotion::PANIC_TREMBLE: yaw = -5.0f * scale; pitch = 22.0f + 4.0f * scale; break;
        case BodyMotion::DEFEAT_SLUMP:  yaw =  0.0f;         pitch = 22.0f - 5.0f * scale; break;
        default:                        yaw =  0.0f;         pitch = 22.0f; break;
    }
    if (fabsf(cur_yaw_ - yaw) > 1.5f || fabsf(cur_pitch_ - pitch) > 1.5f) {
        moveServos(yaw, pitch, time_ms);
    }
}

void StackChanBody::triggerRgbBurst(RgbEffect burst, uint32_t duration_ms) {
    burst_rgb_ = burst;
    rgb_burst_until_ms_ = static_cast<uint32_t>(xTaskGetTickCount() * portTICK_PERIOD_MS) + duration_ms;
}

void StackChanBody::setAmbientRgb(RgbEffect ambient) {
    ambient_rgb_ = ambient;
}

void StackChanBody::pushRgbFrame(const uint8_t rgb[12][3]) {
    if (!expander_ok_) return;
    auto& hal = BoardHal::instance();
    uint8_t buf[1 + 24];
    buf[0] = kPyRegLedRam;
    for (int i = 0; i < 12; ++i) {
        // Soften LED brightness (~55%) for a sleek desk-instrument glow instead of harsh glare
        uint8_t r = static_cast<uint8_t>((rgb[i][0] * 140) >> 8);
        uint8_t g = static_cast<uint8_t>((rgb[i][1] * 140) >> 8);
        uint8_t b = static_cast<uint8_t>((rgb[i][2] * 140) >> 8);
        uint16_t c = rgb888To565(r, g, b);
        buf[1 + i * 2]     = static_cast<uint8_t>(c & 0xFF);
        buf[1 + i * 2 + 1] = static_cast<uint8_t>(c >> 8);
    }
    hal.i2cWrite(kAddrPy32, buf, sizeof(buf), 100000);
    hal.i2cWriteReg8(kAddrPy32, kPyRegLedCfg, static_cast<uint8_t>(12 | (1u << 6)), 100000);
}

void StackChanBody::tick(uint32_t now_ms) {
    // 1. Update Servo Choreography: finite keyframe bursts that ALWAYS settle rock-solid still!
    if (servo_ok_ && now_ms - last_motion_tick_ms_ >= 20) {
        last_motion_tick_ms_ = now_ms;

        // Apply any queued ambient mood change (only moves once if currently calm)
        if (has_pending_ambient_) {
            has_pending_ambient_ = false;
            BodyMotion next_amb = pending_ambient_;
            if (next_amb != ambient_motion_) {
                ambient_motion_ = next_amb;
                if (!motion_active_) {
                    settleToAmbientPose(320);
                }
            }
        }

        // Start any queued one-shot action
        if (has_pending_motion_) {
            has_pending_motion_ = false;
            active_motion_ = pending_motion_;
            motion_start_ms_ = now_ms;
            motion_step_ = -1;
            motion_active_ = (active_motion_ != BodyMotion::IDLE);
            if (!motion_active_) {
                settleToAmbientPose(260);
            }
        }

        if (motion_active_) {
            uint32_t dt = now_ms - motion_start_ms_;
            float amp = (servo_intensity_ == ServoIntensity::GENTLE) ? 0.52f : 1.0f;
            auto runStep = [&](int step, uint32_t at_ms, float dyaw, float dpitch, uint16_t dur_ms) -> bool {
                if (motion_step_ < step && dt >= at_ms) {
                    motion_step_ = step;
                    moveServos(dyaw * amp, 22.0f + dpitch * amp, dur_ms);
                    return true;
                }
                return false;
            };
            auto finishAt = [&](int final_step, uint32_t at_ms, uint16_t settle_ms) {
                if (motion_step_ < final_step && dt >= at_ms) {
                    motion_step_ = final_step;
                    settleToAmbientPose(settle_ms);
                    motion_active_ = false;
                }
            };

            switch (active_motion_) {
                case BodyMotion::SLAM_TABLE:
                    runStep(0, 0,    0.0f,  8.0f, 150);  // Subtle lift
                    runStep(1, 160,  0.0f, -9.0f, 130);  // Crisp controlled nod down
                    finishAt(2, 320, 240);               // Calm settle!
                    break;

                case BodyMotion::TAUNT_LAUGH:
                    runStep(0, 0,  -12.0f,  5.0f, 170);
                    runStep(1, 200, 12.0f,  3.0f, 170);
                    finishAt(2, 400, 240);
                    break;

                case BodyMotion::DIRECT_HIT:
                    runStep(0, 0,   16.0f, 12.0f, 130);  // Controlled flinch
                    runStep(1, 170, -6.0f,  5.0f, 160);
                    finishAt(2, 360, 240);
                    break;

                case BodyMotion::CARD_PLAY_NOD:
                    runStep(0, 0,    0.0f, -7.0f, 140);
                    finishAt(1, 170, 200);
                    break;

                case BodyMotion::PET_HAPPY:
                    runStep(0, 0,  -10.0f,  4.0f, 160);
                    runStep(1, 190, 10.0f,  4.0f, 160);
                    finishAt(2, 380, 220);
                    break;

                case BodyMotion::PANIC_TREMBLE:
                    runStep(0, 0,   -7.0f,  7.0f, 130);
                    runStep(1, 150,  7.0f,  7.0f, 130);
                    finishAt(2, 310, 220);
                    break;

                case BodyMotion::VICTORY_DANCE:
                    runStep(0, 0,  -16.0f,  8.0f, 180);
                    runStep(1, 210, 16.0f,  8.0f, 180);
                    if (motion_step_ < 2 && dt >= 440) {
                        motion_step_ = 2;
                        moveServos(0.0f, 22.0f, 260);
                        motion_active_ = false;
                    }
                    break;

                case BodyMotion::DEFEAT_SLUMP:
                    runStep(0, 0, 0.0f, -8.0f, 360);
                    if (motion_step_ >= 0 && dt >= 420) {
                        motion_active_ = false;
                    }
                    break;

                default:
                    settleToAmbientPose(240);
                    motion_active_ = false;
                    break;
            }
        }
    }

    // 2. Update 12 RGB LEDs (~25 Hz)
    if (expander_ok_ && now_ms - last_rgb_ms_ >= 40) {
        last_rgb_ms_ = now_ms;
        RgbEffect eff = (now_ms < rgb_burst_until_ms_) ? burst_rgb_ : ambient_rgb_;
        uint8_t leds[12][3] = {};
        float t = now_ms * 0.001f;

        switch (eff) {
            case RgbEffect::SLAM_SHOCKWAVE: {
                float p = 1.0f - static_cast<float>(rgb_burst_until_ms_ - now_ms) / 650.0f;
                p = std::clamp(p, 0.0f, 1.0f);
                float wave = p * 4.0f;
                for (int i = 0; i < 12; ++i) {
                    int pos = i % 6; // two rows of 6
                    float dist = fabsf(pos - 2.5f);
                    float intensity = std::max(0.0f, 1.0f - fabsf(dist - wave) * 0.9f);
                    float flash = (p < 0.25f) ? (1.0f - p * 4.0f) : 0.0f;
                    leds[i][0] = static_cast<uint8_t>(std::min(255.0f, 255.0f * flash + 255.0f * intensity));
                    leds[i][1] = static_cast<uint8_t>(std::min(255.0f, 240.0f * flash + 185.0f * intensity));
                    leds[i][2] = static_cast<uint8_t>(std::min(255.0f, 255.0f * flash + 40.0f  * intensity));
                }
                break;
            }
            case RgbEffect::TAUNT_GOLD: {
                for (int i = 0; i < 12; ++i) {
                    float ph = fmodf(t * 5.0f + i * 0.55f, 2.0f);
                    if (ph < 1.0f) {
                        leds[i][0] = 220; leds[i][1] = 150; leds[i][2] = 0;   // Gold
                    } else {
                        leds[i][0] = 170; leds[i][1] = 20;  leds[i][2] = 230; // Royal purple
                    }
                }
                break;
            }
            case RgbEffect::TENSE_HEARTBEAT: {
                float cyc = fmodf(t * 1.35f, 1.0f);
                float beat = (cyc < 0.14f) ? sinf(cyc / 0.14f * 3.14159f)
                           : (cyc > 0.22f && cyc < 0.36f) ? 0.7f * sinf((cyc - 0.22f) / 0.14f * 3.14159f)
                           : 0.08f;
                for (int i = 0; i < 12; ++i) {
                    leds[i][0] = static_cast<uint8_t>(240 * beat);
                    leds[i][1] = static_cast<uint8_t>(65 * beat);
                    leds[i][2] = static_cast<uint8_t>(10 * beat);
                }
                break;
            }
            case RgbEffect::PANIC_SIREN: {
                int hot = static_cast<int>(t * 14.0f) % 6;
                for (int i = 0; i < 12; ++i) {
                    bool on = ((i % 6) == hot) || (((i % 6) == (hot + 1) % 6));
                    leds[i][0] = on ? 255 : 40;
                    leds[i][1] = on ? 20 : 0;
                    leds[i][2] = 0;
                }
                break;
            }
            case RgbEffect::HIT_STROBE: {
                bool on = ((now_ms / 55) & 1) == 0;
                for (int i = 0; i < 12; ++i) {
                    leds[i][0] = on ? 255 : 10;
                    leds[i][1] = on ? 40 : 0;
                    leds[i][2] = on ? 40 : 0;
                }
                break;
            }
            case RgbEffect::NFC_RING: {
                int head = static_cast<int>(t * 16.0f) % 12;
                for (int i = 0; i < 12; ++i) {
                    int d = (head - i + 12) % 12;
                    float k = (d < 4) ? (1.0f - d * 0.24f) : 0.12f;
                    leds[i][0] = static_cast<uint8_t>(40 * k);
                    leds[i][1] = static_cast<uint8_t>(255 * k);
                    leds[i][2] = static_cast<uint8_t>(220 * k);
                }
                break;
            }
            case RgbEffect::VICTORY_RAINBOW: {
                for (int i = 0; i < 12; ++i) {
                    hsvToRgb(t * 180.0f + i * 30.0f, 1.0f, 0.85f, leds[i][0], leds[i][1], leds[i][2]);
                }
                break;
            }
            case RgbEffect::DEFEAT_DIM: {
                float b = 0.12f + 0.08f * sinf(t * 1.5f);
                for (int i = 0; i < 12; ++i) {
                    leds[i][0] = static_cast<uint8_t>(60 * b);
                    leds[i][1] = static_cast<uint8_t>(80 * b);
                    leds[i][2] = static_cast<uint8_t>(160 * b);
                }
                break;
            }
            case RgbEffect::IDLE_CYBER:
            default: {
                for (int i = 0; i < 12; ++i) {
                    float b = 0.25f + 0.25f * sinf(t * 2.2f + i * 0.5f);
                    leds[i][0] = static_cast<uint8_t>(10 * b);
                    leds[i][1] = static_cast<uint8_t>(210 * b);
                    leds[i][2] = static_cast<uint8_t>(240 * b);
                }
                break;
            }
        }
        pushRgbFrame(leds);
    }
}
