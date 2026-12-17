#include "board_hal.hpp"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include "esp_log.h"
#include "esp_idf_version.h"
#include "esp_heap_caps.h"
#include "esp_ldo_regulator.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_st7102.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char* TAG = "board_p4x";

// CoreP4X Hardware Constants (verified against CoreP4X_SCH_20261112 & M5CoreP4X-UserDemo)
namespace {

constexpr int kScreenW = 480;
constexpr int kScreenH = 480;

constexpr gpio_num_t kI2cSda = GPIO_NUM_11;
constexpr gpio_num_t kI2cScl = GPIO_NUM_9;

constexpr gpio_num_t kI2sMclk = GPIO_NUM_2;
constexpr gpio_num_t kI2sDout = GPIO_NUM_3; // CoreP4X ES8311 DSDIN = LPG3!
constexpr gpio_num_t kI2sWs   = GPIO_NUM_4;
constexpr gpio_num_t kI2sBclk = GPIO_NUM_6;

constexpr gpio_num_t kServoTx = GPIO_NUM_39; // M5-Bus Pin 21
constexpr gpio_num_t kServoRx = GPIO_NUM_12; // M5-Bus Pin 22

// Internal I2C addresses
constexpr uint8_t kAddrEs8311   = 0x18;
constexpr uint8_t kAddrM5Ioe1   = 0x4F;
constexpr uint8_t kAddrCst3530  = 0x58;
constexpr uint8_t kAddrLsm6ds3  = 0x6A;
constexpr uint8_t kAddrM5Pm1    = 0x6E;

// M5IOE1 registers & 0-based pin indices
constexpr uint8_t kIoeRegModeL  = 0x03;
constexpr uint8_t kIoeRegModeH  = 0x04;
constexpr uint8_t kIoeRegOutL   = 0x05;
constexpr uint8_t kIoeRegOutH   = 0x06;
constexpr uint8_t kIoeRegPuL    = 0x09;
constexpr uint8_t kIoeRegPuH    = 0x0A;
constexpr uint8_t kIoeRegPdL    = 0x0B;
constexpr uint8_t kIoeRegPdH    = 0x0C;
constexpr uint8_t kIoeRegDrvL   = 0x13;
constexpr uint8_t kIoeRegDrvH   = 0x14;
constexpr uint8_t kIoeRegPwm1L  = 0x1B;
constexpr uint8_t kIoeRegPwm1H  = 0x1C;
constexpr uint8_t kIoeRegI2cCfg = 0x23;
constexpr uint8_t kIoeRegPwmFrL = 0x25;
constexpr uint8_t kIoeRegPwmFrH = 0x26;

// Run the entire shared internal/M5-Bus I2C bus at 100kHz so both PY32 MCUs
// (M5IOE1 @0x4F and StackChan Body PY32L020 @0x6F) stay 100% glitch-free across cold & warm boots.
constexpr uint32_t kBusI2cFreqHz = 100000;

constexpr uint8_t kPinAuPwrEn   = 0;  // PYG1
constexpr uint8_t kPinSpkPwrEn  = 2;  // PYG3
constexpr uint8_t kPinGrovePwr  = 4;  // PYG5
constexpr uint8_t kPinTpRst     = 7;  // PYG8
constexpr uint8_t kPinLcdBlPwm  = 8;  // PYG9
constexpr uint8_t kPinLcdPwrEn  = 9;  // PYG10
constexpr uint8_t kPinLcdRst    = 10; // PYG11
constexpr uint8_t kPinL3bEn     = 11; // PYG12

// LCD MIPI DSI timing (verified against M5CoreP4X-UserDemo)
constexpr int kDsiLdoChan = 3;
constexpr int kDsiLdoMv   = 2500;
constexpr int kDsiLanes   = 2;
constexpr int kDsiLaneMbps = 700;
constexpr int kDsiDpiMhz   = 24;

// Shared state
i2c_master_bus_handle_t g_i2c_bus = nullptr;
SemaphoreHandle_t g_i2c_mutex = nullptr;

struct CachedI2cDev {
    uint8_t addr = 0;
    uint32_t freq = 0;
    i2c_master_dev_handle_t handle = nullptr;
};
constexpr int kMaxCachedDevs = 16;
CachedI2cDev g_devs[kMaxCachedDevs];

esp_ldo_channel_handle_t g_ldo_mipi = nullptr;
esp_lcd_dsi_bus_handle_t g_dsi_bus = nullptr;
esp_lcd_panel_io_handle_t g_dbi_io = nullptr;
esp_lcd_panel_handle_t g_lcd_panel = nullptr;
SemaphoreHandle_t g_lcd_vsync_sem = nullptr;
uint16_t* g_dpi_fbs[2] = { nullptr, nullptr };
int g_next_fb = 0;

i2s_chan_handle_t g_i2s_tx = nullptr;
bool g_audio_ready = false;
bool g_touch_ready = false;
bool g_imu_ready = false;
bool g_initialized = false;
uint8_t g_backlight_pct = 38;

i2c_master_dev_handle_t getOrAddDevLocked(uint8_t addr7, uint32_t freq_hz) {
    if (!g_i2c_bus) return nullptr;
    for (int i = 0; i < kMaxCachedDevs; ++i) {
        if (g_devs[i].handle && g_devs[i].addr == addr7) {
            return g_devs[i].handle;
        }
    }
    for (int i = 0; i < kMaxCachedDevs; ++i) {
        if (!g_devs[i].handle) {
            i2c_device_config_t cfg = {};
            cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
            cfg.device_address = addr7;
            cfg.scl_speed_hz = freq_hz;
            i2c_master_dev_handle_t h = nullptr;
            if (i2c_master_bus_add_device(g_i2c_bus, &cfg, &h) == ESP_OK) {
                g_devs[i].addr = addr7;
                g_devs[i].freq = freq_hz;
                g_devs[i].handle = h;
                return h;
            }
            return nullptr;
        }
    }
    return nullptr;
}

bool ioeWriteBit(BoardHal& hal, uint8_t reg_l, uint8_t reg_h, uint8_t pin, bool val) {
    uint8_t reg = (pin < 8) ? reg_l : reg_h;
    uint8_t bit = (pin < 8) ? pin : (pin - 8);
    for (int attempt = 0; attempt < 3; ++attempt) {
        uint8_t cur = 0;
        if (hal.i2cReadReg8(kAddrM5Ioe1, reg, &cur, kBusI2cFreqHz) == ESP_OK) {
            if (val) cur |= (1u << bit);
            else cur &= ~(1u << bit);
            if (hal.i2cWriteReg8(kAddrM5Ioe1, reg, cur, kBusI2cFreqHz) == ESP_OK) {
                return true;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    ESP_LOGW(TAG, "M5IOE1 ioeWriteBit failed (reg=0x%02X pin=%u val=%d)", reg, pin, val ? 1 : 0);
    return false;
}

void ioePinMode(BoardHal& hal, uint8_t pin, bool output) {
    ioeWriteBit(hal, kIoeRegModeL, kIoeRegModeH, pin, output);
}

void ioeDriveMode(BoardHal& hal, uint8_t pin, bool open_drain) {
    ioeWriteBit(hal, kIoeRegDrvL, kIoeRegDrvH, pin, open_drain);
}

void ioeDigitalWrite(BoardHal& hal, uint8_t pin, bool high) {
    ioeWriteBit(hal, kIoeRegOutL, kIoeRegOutH, pin, high);
}

// Match official M5IOE1::pinMode(pin, OUTPUT) + digitalWrite(pin, high)
void ioeOutputPushPull(BoardHal& hal, uint8_t pin, bool high) {
    ioeWriteBit(hal, kIoeRegPuL, kIoeRegPuH, pin, false);
    ioeWriteBit(hal, kIoeRegPdL, kIoeRegPdH, pin, false);
    ioeWriteBit(hal, kIoeRegDrvL, kIoeRegDrvH, pin, false); // push-pull
    ioeWriteBit(hal, kIoeRegModeL, kIoeRegModeH, pin, true); // output
    ioeWriteBit(hal, kIoeRegOutL, kIoeRegOutH, pin, high);
}

bool IRAM_ATTR lcdRefreshDoneCb(esp_lcd_panel_handle_t, esp_lcd_dpi_panel_event_data_t*, void* ctx) {
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(static_cast<SemaphoreHandle_t>(ctx), &woken);
    return woken == pdTRUE;
}

esp_err_t initEs8311Audio(BoardHal& hal) {
    // Power up audio rail (push-pull), keep speaker PA off until DAC DC settles
    ioeOutputPushPull(hal, kPinAuPwrEn, true);
    ioeOutputPushPull(hal, kPinSpkPwrEn, false);
    vTaskDelay(pdMS_TO_TICKS(60));

    // Configure I2S0 TX (16 kHz, 16-bit stereo Philips, MCLK = 256 * 16000 = 4.096 MHz)
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan_cfg.dma_desc_num = 6;
    chan_cfg.dma_frame_num = 256;
    chan_cfg.auto_clear = true;
    esp_err_t ret = i2s_new_channel(&chan_cfg, &g_i2s_tx, nullptr);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "i2s_new_channel failed: %s", esp_err_to_name(ret));
        return ret;
    }

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(16000),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = kI2sMclk,
            .bclk = kI2sBclk,
            .ws = kI2sWs,
            .dout = kI2sDout,
            .din = I2S_GPIO_UNUSED,
            .invert_flags = { false, false, false },
        },
    };
    std_cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    ret = i2s_channel_init_std_mode(g_i2s_tx, &std_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "i2s_channel_init_std_mode failed: %s", esp_err_to_name(ret));
        return ret;
    }
    ret = i2s_channel_enable(g_i2s_tx);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "i2s_channel_enable failed: %s", esp_err_to_name(ret));
        return ret;
    }

    // Wait briefly for MCLK to stabilize before programming ES8311
    vTaskDelay(pdMS_TO_TICKS(30));

    if (!hal.i2cProbe(kAddrEs8311)) {
        ESP_LOGW(TAG, "ES8311 (0x18) not responding on I2C");
        return ESP_ERR_NOT_FOUND;
    }

    int err_cnt = 0;
    auto wr = [&](uint8_t reg, uint8_t val) {
        esp_err_t e = hal.i2cWriteReg8(kAddrEs8311, reg, val, kBusI2cFreqHz);
        if (e != ESP_OK) ++err_cnt;
        return e;
    };
    auto rd = [&](uint8_t reg) -> uint8_t {
        uint8_t v = 0xFF;
        hal.i2cReadReg8(kAddrEs8311, reg, &v, kBusI2cFreqHz);
        return v;
    };

    // Exact Espressif esp_codec_dev v1.5.11 ES8311 sequence (es8311_open -> set_fs -> start)
    // Step 1: es8311_open()
    wr(0x0D, 0xFA);
    wr(0x44, 0x08);
    wr(0x44, 0x08); // I2C noise immunity (twice per ES8311 errata)
    wr(0x01, 0x30);
    wr(0x02, 0x00);
    wr(0x03, 0x10);
    wr(0x16, 0x24);
    wr(0x04, 0x10);
    wr(0x05, 0x00);
    wr(0x0B, 0x00);
    wr(0x0C, 0x00);
    wr(0x10, 0x1F); // Analog VREF/VMID setup BEFORE CSM power-on (0x00=0x80)
    wr(0x11, 0x7F);
    wr(0x00, 0x80); // CSM power on, slave mode
    wr(0x01, 0x3F); // MCLK from pad, all clocks enabled
    wr(0x06, 0x03); // SCLK polarity normal, div=4
    wr(0x13, 0x10); // Enable output driver to HP/SPK (HPSW=1)
    wr(0x1B, 0x0A);
    wr(0x1C, 0x6A);
    wr(0x44, 0x58); // Internal DAC reference

    // Step 2: es8311_set_fs(16000 Hz, 16-bit Philips, MCLK=4.096MHz)
    wr(0x09, 0x0C); // SDPIN: 16-bit I2S Philips normal, unmuted
    wr(0x0A, 0x0C); // SDPOUT: 16-bit I2S Philips
    wr(0x02, 0x00); // pre_div=1, pre_multi=1
    wr(0x05, 0x00); // adc_div=1, dac_div=1
    wr(0x03, 0x10); // fs_mode=0, adc_osr=0x10
    wr(0x04, 0x20); // dac_osr=0x20 (for 4.096MHz / 16kHz)
    wr(0x07, 0x00); // lrck_h=0
    wr(0x08, 0xFF); // lrck_l=0xFF
    wr(0x06, 0x03); // bclk_div=4

    // Step 3: es8311_start() + unmute + volume
    wr(0x00, 0x80);
    wr(0x01, 0x3F);
    wr(0x09, 0x0C);
    wr(0x0A, 0x0C);
    wr(0x17, 0xBF);
    wr(0x0E, 0x02); // Analog PGA/modulator enable
    wr(0x12, 0x00); // Enable DAC
    wr(0x14, 0x1A); // Analog bias
    wr(0x0D, 0x01); // System analog power up
    wr(0x15, 0x40);
    wr(0x37, 0x08); // DAC ramp rate
    wr(0x45, 0x00);
    wr(0x31, 0x00); // DAC unmute
    wr(0x32, 0xC8); // Punchy default volume (+4.5 dB)

    // Feed brief silence while enabling speaker PA to avoid pop
    int16_t silence[256] = {};
    size_t written = 0;
    i2s_channel_write(g_i2s_tx, silence, sizeof(silence), &written, pdMS_TO_TICKS(100));
    vTaskDelay(pdMS_TO_TICKS(180));
    ioeOutputPushPull(hal, kPinSpkPwrEn, true);
    vTaskDelay(pdMS_TO_TICKS(40));

    uint8_t ioe_mode = 0, ioe_out = 0, ioe_drv = 0;
    hal.i2cReadReg8(kAddrM5Ioe1, kIoeRegModeL, &ioe_mode, kBusI2cFreqHz);
    hal.i2cReadReg8(kAddrM5Ioe1, kIoeRegOutL,  &ioe_out,  kBusI2cFreqHz);
    hal.i2cReadReg8(kAddrM5Ioe1, kIoeRegDrvL,  &ioe_drv,  kBusI2cFreqHz);

    g_audio_ready = true;
    ESP_LOGI(TAG, "ES8311 audio ready: ID=%02X%02X err=%d R00=%02X R01=%02X R04=%02X R09=%02X R0D=%02X R12=%02X R13=%02X R31=%02X R32=%02X | IOE M=%02X O=%02X D=%02X",
             rd(0xFD), rd(0xFE), err_cnt,
             rd(0x00), rd(0x01), rd(0x04), rd(0x09), rd(0x0D), rd(0x12), rd(0x13), rd(0x31), rd(0x32),
             ioe_mode, ioe_out, ioe_drv);
    return ESP_OK;
}

esp_err_t initLcd(BoardHal& hal) {
    // Power and reset LCD via M5IOE1
    ioePinMode(hal, kPinLcdPwrEn, true);
    ioeDriveMode(hal, kPinLcdPwrEn, false); // push-pull
    ioeDigitalWrite(hal, kPinLcdPwrEn, true);
    vTaskDelay(pdMS_TO_TICKS(30));

    ioePinMode(hal, kPinLcdRst, true);
    ioeDriveMode(hal, kPinLcdRst, true); // open-drain
    ioeDigitalWrite(hal, kPinLcdRst, false);
    vTaskDelay(pdMS_TO_TICKS(100));
    ioeDigitalWrite(hal, kPinLcdRst, true);
    vTaskDelay(pdMS_TO_TICKS(130));

    // MIPI DSI PHY LDO3 = 2500mV
    esp_ldo_channel_config_t ldo_cfg = {};
    ldo_cfg.chan_id = kDsiLdoChan;
    ldo_cfg.voltage_mv = kDsiLdoMv;
    ESP_ERROR_CHECK(esp_ldo_acquire_channel(&ldo_cfg, &g_ldo_mipi));

    esp_lcd_dsi_bus_config_t bus_cfg = {};
    bus_cfg.bus_id = 0;
    bus_cfg.num_data_lanes = kDsiLanes;
    // Leave phy_clk_src = 0 so ESP-IDF picks MIPI_DSI_PHY_PLLREF_CLK_SRC_DEFAULT (XTAL) on P4 rev>=3.0
    bus_cfg.lane_bit_rate_mbps = kDsiLaneMbps;
    ESP_ERROR_CHECK(esp_lcd_new_dsi_bus(&bus_cfg, &g_dsi_bus));

    esp_lcd_dbi_io_config_t dbi_cfg = {};
    dbi_cfg.virtual_channel = 0;
    dbi_cfg.lcd_cmd_bits = 8;
    dbi_cfg.lcd_param_bits = 8;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_dbi(g_dsi_bus, &dbi_cfg, &g_dbi_io));

    esp_lcd_dpi_panel_config_t dpi_cfg = {};
    dpi_cfg.virtual_channel = 0;
    dpi_cfg.dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT;
    dpi_cfg.dpi_clock_freq_mhz = kDsiDpiMhz;
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(6, 0, 0)
    dpi_cfg.in_color_format = LCD_COLOR_FMT_RGB565;
    dpi_cfg.out_color_format = LCD_COLOR_FMT_RGB565;
#else
    dpi_cfg.pixel_format = LCD_COLOR_PIXEL_FORMAT_RGB565;
#endif
    dpi_cfg.num_fbs = 2;
    dpi_cfg.video_timing.h_size = kScreenW;
    dpi_cfg.video_timing.v_size = kScreenH;
    dpi_cfg.video_timing.hsync_pulse_width = 2;
    dpi_cfg.video_timing.hsync_back_porch = 40;
    dpi_cfg.video_timing.hsync_front_porch = 40;
    dpi_cfg.video_timing.vsync_pulse_width = 4;
    dpi_cfg.video_timing.vsync_back_porch = 8;
    dpi_cfg.video_timing.vsync_front_porch = 200;

    st7102_vendor_config_t vendor_cfg = {};
    vendor_cfg.init_cmds = st7102_init_cmds;
    vendor_cfg.init_cmds_size = sizeof(st7102_init_cmds) / sizeof(st7102_init_cmds[0]);
    vendor_cfg.init_in_command_mode = false;
    vendor_cfg.mipi_config.dsi_bus = g_dsi_bus;
    vendor_cfg.mipi_config.dpi_config = &dpi_cfg;

    esp_lcd_panel_dev_config_t dev_cfg = {};
    dev_cfg.reset_gpio_num = GPIO_NUM_NC;
    dev_cfg.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
    dev_cfg.bits_per_pixel = 16;
    dev_cfg.vendor_config = &vendor_cfg;

    ESP_ERROR_CHECK(esp_lcd_new_panel_st7102(g_dbi_io, &dev_cfg, &g_lcd_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(g_lcd_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(g_lcd_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(g_lcd_panel, true));

    g_lcd_vsync_sem = xSemaphoreCreateBinary();
    esp_lcd_dpi_panel_event_callbacks_t cbs = {};
    cbs.on_refresh_done = lcdRefreshDoneCb;
    ESP_ERROR_CHECK(esp_lcd_dpi_panel_register_event_callbacks(g_lcd_panel, &cbs, g_lcd_vsync_sem));

    // Fetch the two native DPI PSRAM framebuffers for zero-copy double-buffered 180-deg flip
    void* fb0 = nullptr;
    void* fb1 = nullptr;
    ESP_ERROR_CHECK(esp_lcd_dpi_panel_get_frame_buffer(g_lcd_panel, 2, &fb0, &fb1));
    g_dpi_fbs[0] = static_cast<uint16_t*>(fb0);
    g_dpi_fbs[1] = static_cast<uint16_t*>(fb1);
    g_next_fb = 1;
    memset(g_dpi_fbs[0], 0, kScreenW * kScreenH * sizeof(uint16_t));
    memset(g_dpi_fbs[1], 0, kScreenW * kScreenH * sizeof(uint16_t));
    esp_lcd_panel_draw_bitmap(g_lcd_panel, 0, 0, kScreenW, kScreenH, g_dpi_fbs[0]);

    hal.setBacklight(38);
    ESP_LOGI(TAG, "ST7102 MIPI DSI 480x480 LCD ready (dual FB zero-copy, BL=38%%)");
    return ESP_OK;
}

void initTouch(BoardHal& hal) {
    ioePinMode(hal, kPinTpRst, true);
    ioeDriveMode(hal, kPinTpRst, true); // open-drain
    ioeDigitalWrite(hal, kPinTpRst, false);
    vTaskDelay(pdMS_TO_TICKS(40));
    ioeDigitalWrite(hal, kPinTpRst, true);
    vTaskDelay(pdMS_TO_TICKS(80));

    g_touch_ready = hal.i2cProbe(kAddrCst3530);
    ESP_LOGI(TAG, "CST3530 touch @0x58: %s", g_touch_ready ? "OK" : "NOT FOUND");
}

void initImu(BoardHal& hal) {
    uint8_t who = 0;
    if (hal.i2cReadReg8(kAddrLsm6ds3, 0x0F, &who, kBusI2cFreqHz) == ESP_OK && (who == 0x6A || who == 0x69)) {
        // CTRL1_XL = 104Hz, +/-4g (0x48)
        hal.i2cWriteReg8(kAddrLsm6ds3, 0x10, 0x48, kBusI2cFreqHz);
        g_imu_ready = true;
        ESP_LOGI(TAG, "LSM6DS3TR-C IMU ready (WHO_AM_I=0x%02X)", who);
    }
}

void scanI2cBus(BoardHal& hal) {
    ESP_LOGI(TAG, "Scanning internal I2C bus (SDA=11, SCL=9)...");
    for (uint8_t a = 0x08; a <= 0x77; ++a) {
        if (hal.i2cProbe(a)) {
            ESP_LOGI(TAG, "  I2C device found: 0x%02X", a);
        }
    }
}

} // namespace

BoardHal& BoardHal::instance() {
    static BoardHal inst;
    return inst;
}

int BoardHal::screenWidth() const { return kScreenW; }
int BoardHal::screenHeight() const { return kScreenH; }
gpio_num_t BoardHal::servoTxPin() const { return kServoTx; }
gpio_num_t BoardHal::servoRxPin() const { return kServoRx; }
const char* BoardHal::boardName() const { return "CoreP4X"; }
bool BoardHal::audioReady() const { return g_audio_ready; }

esp_err_t BoardHal::init() {
    if (g_initialized) return ESP_OK;

    g_i2c_mutex = xSemaphoreCreateMutex();
    if (!g_i2c_mutex) return ESP_ERR_NO_MEM;

    i2c_master_bus_config_t bus_cfg = {};
    bus_cfg.i2c_port = I2C_NUM_0;
    bus_cfg.sda_io_num = kI2cSda;
    bus_cfg.scl_io_num = kI2cScl;
    bus_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    bus_cfg.glitch_ignore_cnt = 7;
    bus_cfg.flags.enable_internal_pullup = true;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &g_i2c_bus));

    // 1. M5IOE1 @0x4F: keep awake @ 100kHz, bring up L3B rail (M5-Bus 3.3V + Body I2C!) & release resets
    if (i2cProbe(kAddrM5Ioe1)) {
        ESP_LOGI(TAG, "M5IOE1 detected @0x%02X", kAddrM5Ioe1);
        i2cWriteReg8(kAddrM5Ioe1, kIoeRegI2cCfg, 0x00, kBusI2cFreqHz); // 100kHz, disable auto-sleep

        ioePinMode(*this, kPinTpRst, true);
        ioeDriveMode(*this, kPinTpRst, true);
        ioeDigitalWrite(*this, kPinTpRst, true);

        ioePinMode(*this, kPinLcdRst, true);
        ioeDriveMode(*this, kPinLcdRst, true);
        ioeDigitalWrite(*this, kPinLcdRst, true);

        // CRITICAL: Enable L3B rail so StackChan Body (0x6F, 0x68, 0x50, 0x41) gets 3.3V & I2C!
        ioePinMode(*this, kPinL3bEn, true);
        ioeDriveMode(*this, kPinL3bEn, false); // push-pull
        ioeDigitalWrite(*this, kPinL3bEn, true);

        // Enable Grove power too
        ioePinMode(*this, kPinGrovePwr, true);
        ioeDriveMode(*this, kPinGrovePwr, false);
        ioeDigitalWrite(*this, kPinGrovePwr, true);
        vTaskDelay(pdMS_TO_TICKS(120));

        uint8_t out_l = 0, out_h = 0;
        i2cReadReg8(kAddrM5Ioe1, kIoeRegOutL, &out_l, kBusI2cFreqHz);
        i2cReadReg8(kAddrM5Ioe1, kIoeRegOutH, &out_h, kBusI2cFreqHz);
        ESP_LOGI(TAG, "M5IOE1 OUT_L=0x%02X OUT_H=0x%02X (L3B_EN=%d)", out_l, out_h, (out_h >> 3) & 1);
    } else {
        ESP_LOGE(TAG, "M5IOE1 not found @0x4F!");
    }

    // 2. M5PM1 @0x6E: disable WDT, enable BOOST_EN (BUS_5V for StackChan Body RGB LEDs!), 180mA charge
    if (i2cProbe(kAddrM5Pm1)) {
        ESP_LOGI(TAG, "M5PM1 detected @0x%02X", kAddrM5Pm1);
        i2cWriteReg8(kAddrM5Pm1, 0x0A, 0x00, 100000); // Disable WDT
        uint8_t pwr_cfg = 0;
        if (i2cReadReg8(kAddrM5Pm1, 0x06, &pwr_cfg, 100000) == ESP_OK) {
            // Enable CHG_EN(0), DCDC_EN(1), LDO_EN(2), BOOST_EN(3); LED off (bit4=0)
            pwr_cfg = (pwr_cfg & ~0x10u) | 0x0Fu;
            i2cWriteReg8(kAddrM5Pm1, 0x06, pwr_cfg, 100000);
        }
        // Set PYG1_CHG_PROG output HIGH -> 180mA gentle charge current
        uint8_t mode = 0, out = 0;
        if (i2cReadReg8(kAddrM5Pm1, 0x10, &mode, 100000) == ESP_OK &&
            i2cReadReg8(kAddrM5Pm1, 0x11, &out, 100000) == ESP_OK) {
            i2cWriteReg8(kAddrM5Pm1, 0x10, mode | 0x02u, 100000);
            i2cWriteReg8(kAddrM5Pm1, 0x11, out | 0x02u, 100000);
        }
        vTaskDelay(pdMS_TO_TICKS(40));
    }

    scanI2cBus(*this);

    // 3. Display + Touch + Audio + IMU
    ESP_ERROR_CHECK(initLcd(*this));
    initTouch(*this);
    initEs8311Audio(*this);
    initImu(*this);

    g_initialized = true;
    return ESP_OK;
}

void BoardHal::setBacklight(uint8_t percent) {
    if (percent > 100) percent = 100;
    g_backlight_pct = percent;
    // PWM frequency = 50000 Hz (little endian)
    uint16_t freq = 50000;
    i2cWriteReg8(kAddrM5Ioe1, kIoeRegPwmFrL, static_cast<uint8_t>(freq & 0xFF), kBusI2cFreqHz);
    i2cWriteReg8(kAddrM5Ioe1, kIoeRegPwmFrH, static_cast<uint8_t>(freq >> 8), kBusI2cFreqHz);

    uint16_t duty12 = static_cast<uint16_t>((static_cast<uint32_t>(percent) * 0x0FFF) / 100);
    uint8_t hi = static_cast<uint8_t>((duty12 >> 8) & 0x0F);
    if (percent > 0) hi |= 0x80u; // PWM enable bit
    i2cWriteReg8(kAddrM5Ioe1, kIoeRegPwm1L, static_cast<uint8_t>(duty12 & 0xFF), kBusI2cFreqHz);
    i2cWriteReg8(kAddrM5Ioe1, kIoeRegPwm1H, hi, kBusI2cFreqHz);
    ioeDriveMode(*this, kPinLcdBlPwm, false); // push-pull
}

uint8_t BoardHal::getBacklight() const {
    return g_backlight_pct;
}

void BoardHal::presentFrame(const uint16_t* fb_rgb565) {
    if (!g_lcd_panel || !g_dpi_fbs[0] || !g_dpi_fbs[1] || !fb_rgb565) return;

    uint16_t* target = g_dpi_fbs[g_next_fb];

    // CoreP4X physical panel is mounted 180 degrees rotated vs upright housing.
    // Fast reverse copy straight into the back DPI framebuffer (~1.5ms on 400MHz ESP32-P4).
    const int n = kScreenW * kScreenH;
    const uint16_t* src = fb_rgb565;
    uint16_t* dst = target + n - 1;
    int i = n;
    while (i >= 4) {
        dst[0]  = src[0];
        dst[-1] = src[1];
        dst[-2] = src[2];
        dst[-3] = src[3];
        src += 4;
        dst -= 4;
        i -= 4;
    }
    while (i-- > 0) {
        *dst-- = *src++;
    }

    // Clear stale vsync token, schedule buffer flip (includes cache msync), then wait for vsync
    if (g_lcd_vsync_sem) {
        xSemaphoreTake(g_lcd_vsync_sem, 0);
    }
    esp_lcd_panel_draw_bitmap(g_lcd_panel, 0, 0, kScreenW, kScreenH, target);
    if (g_lcd_vsync_sem) {
        xSemaphoreTake(g_lcd_vsync_sem, pdMS_TO_TICKS(35));
    }
    g_next_fb ^= 1;
}

TouchPoint BoardHal::readTouch() {
    TouchPoint pt;
    if (!g_touch_ready) return pt;

    // Hardware-level debounce & EMI spike rejection for CST3530 on shared I2C bus:
    // - Require 2 consecutive valid frames to assert press (kills 1-frame EMI ghost taps)
    // - Hold through up to 2 transient missed/empty frames before releasing (kills 1->0->1 bounce!)
    static bool s_pressed = false;
    static int16_t s_x = 0;
    static int16_t s_y = 0;
    static uint8_t s_hit_streak = 0;
    static uint8_t s_miss_streak = 0;

    static const uint8_t kReadCmd[4] = { 0xD0, 0x07, 0x00, 0x00 };
    static const uint8_t kAckCmd[4]  = { 0xD0, 0x00, 0x02, 0xAB };
    uint8_t data[9] = {};

    esp_err_t err = i2cWriteRead(kAddrCst3530, kReadCmd, 4, data, 9, kBusI2cFreqHz);
    if (err != ESP_OK) {
        // Transient I2C busy/NACK: do NOT fabricate a touch release on a single hiccup!
        if (s_pressed && s_miss_streak < 2) {
            s_miss_streak++;
            pt.pressed = true;
            pt.x = s_x;
            pt.y = s_y;
        } else {
            s_pressed = false;
            s_hit_streak = 0;
        }
        return pt;
    }

    const bool bus_glitch = (data[0] == 0xFF && data[1] == 0xFF && data[3] == 0xFF);
    uint8_t finger_num = data[3] & 0x0F;
    uint8_t key_num    = (data[3] >> 4) & 0x0F;
    uint8_t key_state  = (data[8] >> 4) & 0x0F;

    // Only ACK CST3530 when a real report was present so idle polling doesn't disturb scan timing
    if (!bus_glitch && (finger_num > 0 || key_num > 0 || key_state != 0)) {
        i2cWrite(kAddrCst3530, kAckCmd, 4, kBusI2cFreqHz);
    }

    bool raw_valid = !bus_glitch && (finger_num >= 1 && finger_num <= 5) && (key_num == 0) && (key_state != 0);
    if (raw_valid) {
        int x = data[4] | ((static_cast<int>(data[7] & 0x0F)) << 8);
        int y = data[5] | ((static_cast<int>(data[7] & 0xF0)) << 4);
        if (x < 0 || x >= kScreenW || y < 0 || y >= kScreenH) {
            raw_valid = false;
        } else if (s_pressed && (std::abs(x - s_x) > 180 || std::abs(y - s_y) > 180)) {
            // Reject single-frame wild lift-off coordinate teleport
            s_miss_streak++;
            if (s_miss_streak < 2) {
                pt.pressed = true;
                pt.x = s_x;
                pt.y = s_y;
                return pt;
            }
            raw_valid = false;
        } else {
            s_miss_streak = 0;
            if (s_hit_streak < 255) s_hit_streak++;
            s_x = static_cast<int16_t>(x);
            s_y = static_cast<int16_t>(y);
            if (s_hit_streak >= 2) {
                s_pressed = true;
            }
        }
    }

    if (!raw_valid) {
        s_hit_streak = 0;
        if (s_pressed) {
            s_miss_streak++;
            if (s_miss_streak >= 2) {
                s_pressed = false;
                s_miss_streak = 0;
            }
        }
    }

    if (s_pressed) {
        pt.pressed = true;
        pt.x = s_x;
        pt.y = s_y;
    }
    return pt;
}

bool BoardHal::i2cProbe(uint8_t addr7) {
    if (!g_i2c_bus || !g_i2c_mutex) return false;
    xSemaphoreTake(g_i2c_mutex, portMAX_DELAY);
    esp_err_t ret = i2c_master_probe(g_i2c_bus, addr7, 25);
    xSemaphoreGive(g_i2c_mutex);
    return ret == ESP_OK;
}

esp_err_t BoardHal::i2cWrite(uint8_t addr7, const uint8_t* data, size_t len, uint32_t freq_hz) {
    if (!g_i2c_bus || !g_i2c_mutex) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(g_i2c_mutex, portMAX_DELAY);
    i2c_master_dev_handle_t dev = getOrAddDevLocked(addr7, freq_hz);
    esp_err_t ret = dev ? i2c_master_transmit(dev, data, len, 40) : ESP_ERR_NOT_FOUND;
    xSemaphoreGive(g_i2c_mutex);
    return ret;
}

esp_err_t BoardHal::i2cRead(uint8_t addr7, uint8_t* out, size_t len, uint32_t freq_hz) {
    if (!g_i2c_bus || !g_i2c_mutex) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(g_i2c_mutex, portMAX_DELAY);
    i2c_master_dev_handle_t dev = getOrAddDevLocked(addr7, freq_hz);
    esp_err_t ret = dev ? i2c_master_receive(dev, out, len, 40) : ESP_ERR_NOT_FOUND;
    xSemaphoreGive(g_i2c_mutex);
    return ret;
}

esp_err_t BoardHal::i2cWriteRead(uint8_t addr7, const uint8_t* tx, size_t tx_len,
                                 uint8_t* rx, size_t rx_len, uint32_t freq_hz) {
    if (!g_i2c_bus || !g_i2c_mutex) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(g_i2c_mutex, portMAX_DELAY);
    i2c_master_dev_handle_t dev = getOrAddDevLocked(addr7, freq_hz);
    esp_err_t ret = dev ? i2c_master_transmit_receive(dev, tx, tx_len, rx, rx_len, 40) : ESP_ERR_NOT_FOUND;
    xSemaphoreGive(g_i2c_mutex);
    return ret;
}

esp_err_t BoardHal::i2cWriteReg8(uint8_t addr7, uint8_t reg, uint8_t val, uint32_t freq_hz) {
    uint8_t buf[2] = { reg, val };
    return i2cWrite(addr7, buf, 2, freq_hz);
}

esp_err_t BoardHal::i2cReadReg8(uint8_t addr7, uint8_t reg, uint8_t* val, uint32_t freq_hz) {
    return i2cWriteRead(addr7, &reg, 1, val, 1, freq_hz);
}

esp_err_t BoardHal::writeAudioStereo(const int16_t* stereo_samples, size_t frame_count) {
    if (!g_audio_ready || !g_i2s_tx || !stereo_samples || frame_count == 0) {
        return ESP_ERR_INVALID_STATE;
    }
    size_t written = 0;
    esp_err_t ret = i2s_channel_write(g_i2s_tx, stereo_samples, frame_count * 2 * sizeof(int16_t),
                                      &written, pdMS_TO_TICKS(150));
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "i2s_channel_write failed: %s (written=%u)", esp_err_to_name(ret), static_cast<unsigned>(written));
    }
    return ret;
}

void BoardHal::setAudioVolume(uint8_t percent) {
    if (!g_audio_ready) return;
    if (percent > 100) percent = 100;
    if (percent == 0) {
        i2cWriteReg8(kAddrEs8311, 0x31, 0x60, kBusI2cFreqHz); // mute DAC
        ioeOutputPushPull(*this, kPinSpkPwrEn, false);        // power down PA (zero hiss)
        return;
    }
    ioeOutputPushPull(*this, kPinSpkPwrEn, true);
    i2cWriteReg8(kAddrEs8311, 0x31, 0x00, kBusI2cFreqHz);
    // Map 1..100 -> 0x98..0xDE (-19.5 dB .. +15.5 dB: clearly audible across 轻/中/强!)
    uint8_t reg = static_cast<uint8_t>(0x98 + (static_cast<uint32_t>(percent) * (0xDE - 0x98)) / 100);
    i2cWriteReg8(kAddrEs8311, 0x32, reg, kBusI2cFreqHz);
}

bool BoardHal::readImuAccel(float& ax, float& ay, float& az) {
    if (!g_imu_ready) return false;
    uint8_t reg = 0x28; // OUTX_L_XL
    uint8_t raw[6] = {};
    if (i2cWriteRead(kAddrLsm6ds3, &reg, 1, raw, 6, kBusI2cFreqHz) != ESP_OK) return false;
    int16_t rx = static_cast<int16_t>(raw[0] | (raw[1] << 8));
    int16_t ry = static_cast<int16_t>(raw[2] | (raw[3] << 8));
    int16_t rz = static_cast<int16_t>(raw[4] | (raw[5] << 8));
    // +/-4g sensitivity = 0.122 mg/LSB
    ax = rx * 0.000122f;
    ay = ry * 0.000122f;
    az = rz * 0.000122f;
    return true;
}
