#include "nfc_st25r3916.hpp"
#include "board_hal.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char* TAG = "nfc_st25r3916";

namespace {

constexpr uint8_t kAddrSt25 = 0x50; // StackChan Body ST25R3916 I2C address (3.3V supply)

// ST25R3916 Space A registers (verified against official M5Unit-NFC)
constexpr uint8_t kRegIoConf1         = 0x00;
constexpr uint8_t kRegIoConf2         = 0x01;
constexpr uint8_t kRegOpCtrl          = 0x02;
constexpr uint8_t kRegMode            = 0x03;
constexpr uint8_t kRegBitRate         = 0x04;
constexpr uint8_t kRegIso14443A       = 0x05;
constexpr uint8_t kRegPassiveTarget   = 0x08;
constexpr uint8_t kRegAuxDef          = 0x0A;
constexpr uint8_t kRegRxConf1         = 0x0B;
constexpr uint8_t kRegRxConf2         = 0x0C;
constexpr uint8_t kRegRxConf3         = 0x0D;
constexpr uint8_t kRegRxConf4         = 0x0E;
constexpr uint8_t kRegNrt1            = 0x10;
constexpr uint8_t kRegTimerEmv        = 0x12;
constexpr uint8_t kRegMaskMainIrq     = 0x16;
constexpr uint8_t kRegMainIrq         = 0x1A;
constexpr uint8_t kRegErrorIrq        = 0x1C;
constexpr uint8_t kRegPassiveIrq      = 0x1D;
constexpr uint8_t kRegFifoStat1       = 0x1E;
constexpr uint8_t kRegNumTx1          = 0x22;
constexpr uint8_t kRegAntTune1        = 0x26;
constexpr uint8_t kRegAntTune2        = 0x27;
constexpr uint8_t kRegTxDriver        = 0x28;
constexpr uint8_t kRegPtMod           = 0x29;
constexpr uint8_t kRegExtFieldOn      = 0x2A;
constexpr uint8_t kRegExtFieldOff     = 0x2B;
constexpr uint8_t kRegAuxDisplay      = 0x31;
constexpr uint8_t kRegIcIdentity      = 0x3F;

// Space B registers
constexpr uint8_t kRegBEmdSuppress    = 0x05;
constexpr uint8_t kRegBCorrelator1    = 0x0C;
constexpr uint8_t kRegBCorrelator2    = 0x0D;
constexpr uint8_t kRegBResAmMod       = 0x2A;
constexpr uint8_t kRegBRegDisplay     = 0x2C;
constexpr uint8_t kRegBOvershoot1     = 0x30;
constexpr uint8_t kRegBOvershoot2     = 0x31;
constexpr uint8_t kRegBUndershoot1    = 0x32;
constexpr uint8_t kRegBUndershoot2    = 0x33;

// Direct commands
constexpr uint8_t kCmdSetDefault      = 0xC1;
constexpr uint8_t kCmdStopAll         = 0xC2;
constexpr uint8_t kCmdTxWithCrc       = 0xC4;
constexpr uint8_t kCmdTxNoCrc         = 0xC5;
constexpr uint8_t kCmdTxWupa          = 0xC7;
constexpr uint8_t kCmdInitFieldOn     = 0xC8;
constexpr uint8_t kCmdResetRxGain     = 0xD5;
constexpr uint8_t kCmdAdjustRegs      = 0xD6;
constexpr uint8_t kCmdClearFifo       = 0xDB;
constexpr uint8_t kCmdSpaceB          = 0xFB;
constexpr uint8_t kCmdTestAccess      = 0xFC;

constexpr uint8_t kOpReadReg   = 0x40;
constexpr uint8_t kOpWriteFifo = 0x80;
constexpr uint8_t kOpReadFifo  = 0x9F;

constexpr uint32_t kIrqRxs   = 0x20000000u;
constexpr uint32_t kIrqRxe   = 0x10000000u;
constexpr uint32_t kIrqCol   = 0x04000000u;
constexpr uint32_t kIrqNre   = 0x00400000u;
constexpr uint32_t kIrqCrc   = 0x00008000u;
constexpr uint32_t kIrqHard  = 0x00003000u;
constexpr uint32_t kIrqErr   = kIrqCrc | kIrqHard;

constexpr uint32_t kI2cFreqHz     = 100000;
constexpr uint32_t kTapDebounceMs = 1200;

constexpr const char* kPulseMime       = "application/vnd.pulse.card+json";
constexpr const char* kPlayerMime      = "application/vnd.pulse.player+json";
constexpr const char* kNvsNs           = "nfc_bind";
constexpr const char* kNvsProfNs       = "nfc_prof";

uint32_t fnv1a(const uint8_t* data, size_t len) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; ++i) {
        h ^= data[i];
        h *= 16777619u;
    }
    return h;
}

} // namespace

NfcSt25r3916& NfcSt25r3916::instance() {
    static NfcSt25r3916 inst;
    return inst;
}

void NfcSt25r3916::armWritePlayerProfile(const PlayerProfile& prof) {
    armed_profile_ = prof;
    tag_present_prev_ = false;
    last_tap_ms_ = 0;
    arm_mode_ = NfcArmMode::PLAYER_PROFILE;
}

void NfcSt25r3916::armWriteCard(const char* card_rid) {
    if (!card_rid || !card_rid[0]) return;
    snprintf(armed_card_rid_, sizeof(armed_card_rid_), "%s", card_rid);
    // Reset debounce so user can tap the same card immediately to write it!
    tag_present_prev_ = false;
    last_tap_ms_ = 0;
    arm_mode_ = NfcArmMode::SINGLE_CARD;
}

void NfcSt25r3916::disarmWrite() {
    arm_mode_ = NfcArmMode::NONE;
}

void NfcSt25r3916::clearUidBindings() {
    nvs_handle_t h;
    if (nvs_open(kNvsNs, NVS_READWRITE, &h) == ESP_OK) {
        nvs_erase_all(h);
        nvs_commit(h);
        nvs_close(h);
    }
    if (nvs_open(kNvsProfNs, NVS_READWRITE, &h) == ESP_OK) {
        nvs_erase_all(h);
        nvs_commit(h);
        nvs_close(h);
    }
    ESP_LOGI(TAG, "Cleared all NVS NFC UID card & player bindings");
}

bool NfcSt25r3916::lookupUidBinding(uint32_t uid_hash, char* out_id, int out_max) {
    nvs_handle_t h;
    if (nvs_open(kNvsNs, NVS_READONLY, &h) != ESP_OK) return false;
    char key[16];
    snprintf(key, sizeof(key), "u%08lX", static_cast<unsigned long>(uid_hash));
    size_t len = static_cast<size_t>(out_max);
    esp_err_t err = nvs_get_str(h, key, out_id, &len);
    nvs_close(h);
    return (err == ESP_OK && len > 1);
}

bool NfcSt25r3916::saveUidBinding(uint32_t uid_hash, const char* card_rid) {
    nvs_handle_t h;
    if (nvs_open(kNvsNs, NVS_READWRITE, &h) != ESP_OK) return false;
    char key[16];
    snprintf(key, sizeof(key), "u%08lX", static_cast<unsigned long>(uid_hash));
    esp_err_t err = nvs_set_str(h, key, card_rid);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err == ESP_OK;
}

bool NfcSt25r3916::lookupUidProfile(uint32_t uid_hash, PlayerProfile& out_prof) {
    nvs_handle_t h;
    if (nvs_open(kNvsProfNs, NVS_READONLY, &h) != ESP_OK) return false;
    char key[16];
    snprintf(key, sizeof(key), "p%08lX", static_cast<unsigned long>(uid_hash));
    char json[260] = {};
    size_t len = sizeof(json);
    esp_err_t err = nvs_get_str(h, key, json, &len);
    nvs_close(h);
    if (err != ESP_OK || len < 20) return false;
    return decodePlayerNdefJson(json, len - 1, out_prof);
}

bool NfcSt25r3916::saveUidProfile(uint32_t uid_hash, const PlayerProfile& prof) {
    char json[260] = {};
    int n = encodePlayerNdefJson(prof, json, sizeof(json));
    if (n <= 0) return false;
    nvs_handle_t h;
    if (nvs_open(kNvsProfNs, NVS_READWRITE, &h) != ESP_OK) return false;
    char key[16];
    snprintf(key, sizeof(key), "p%08lX", static_cast<unsigned long>(uid_hash));
    esp_err_t err = nvs_set_str(h, key, json);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err == ESP_OK;
}

bool NfcSt25r3916::writeReg(uint8_t reg, uint8_t val) {
    uint8_t buf[2] = { static_cast<uint8_t>(reg & 0x3F), val };
    return BoardHal::instance().i2cWrite(kAddrSt25, buf, 2, kI2cFreqHz) == ESP_OK;
}

bool NfcSt25r3916::readReg(uint8_t reg, uint8_t& val) {
    uint8_t cmd = static_cast<uint8_t>(kOpReadReg | (reg & 0x3F));
    return BoardHal::instance().i2cWriteRead(kAddrSt25, &cmd, 1, &val, 1, kI2cFreqHz) == ESP_OK;
}

bool NfcSt25r3916::writeRegB(uint8_t reg, uint8_t val) {
    uint8_t buf[3] = { kCmdSpaceB, static_cast<uint8_t>(reg & 0x3F), val };
    return BoardHal::instance().i2cWrite(kAddrSt25, buf, 3, kI2cFreqHz) == ESP_OK;
}

bool NfcSt25r3916::readRegB(uint8_t reg, uint8_t& val) {
    uint8_t cmd[2] = { kCmdSpaceB, static_cast<uint8_t>(kOpReadReg | (reg & 0x3F)) };
    return BoardHal::instance().i2cWriteRead(kAddrSt25, cmd, 2, &val, 1, kI2cFreqHz) == ESP_OK;
}

bool NfcSt25r3916::modifyReg(uint8_t reg, uint8_t set_mask, uint8_t clear_mask) {
    uint8_t cur = 0;
    if (!readReg(reg, cur)) return false;
    uint8_t next = static_cast<uint8_t>((cur & ~clear_mask) | set_mask);
    if (next == cur) return true;
    return writeReg(reg, next);
}

bool NfcSt25r3916::directCmd(uint8_t cmd) {
    return BoardHal::instance().i2cWrite(kAddrSt25, &cmd, 1, kI2cFreqHz) == ESP_OK;
}

uint32_t NfcSt25r3916::readInterrupts() {
    auto& hal = BoardHal::instance();
    uint8_t err = 0;
    uint8_t main_timer[2] = {};
    uint8_t passive = 0;

    uint8_t cmd_err = static_cast<uint8_t>(kOpReadReg | kRegErrorIrq);
    uint8_t cmd_mt  = static_cast<uint8_t>(kOpReadReg | kRegMainIrq);
    uint8_t cmd_pas = static_cast<uint8_t>(kOpReadReg | kRegPassiveIrq);

    if (hal.i2cWriteRead(kAddrSt25, &cmd_err, 1, &err, 1, kI2cFreqHz) != ESP_OK) return 0;
    if (hal.i2cWriteRead(kAddrSt25, &cmd_mt,  1, main_timer, 2, kI2cFreqHz) != ESP_OK) return 0;
    if (hal.i2cWriteRead(kAddrSt25, &cmd_pas, 1, &passive, 1, kI2cFreqHz) != ESP_OK) return 0;

    return (static_cast<uint32_t>(main_timer[0]) << 24) |
           (static_cast<uint32_t>(main_timer[1]) << 16) |
           (static_cast<uint32_t>(err) << 8) |
           static_cast<uint32_t>(passive);
}

bool NfcSt25r3916::clearInterrupts() {
    uint8_t cmd = static_cast<uint8_t>(kOpReadReg | kRegMainIrq);
    uint8_t discard[4] = {};
    return BoardHal::instance().i2cWriteRead(kAddrSt25, &cmd, 1, discard, 4, kI2cFreqHz) == ESP_OK;
}

int NfcSt25r3916::readFifoSize() {
    uint8_t cmd = static_cast<uint8_t>(kOpReadReg | kRegFifoStat1);
    uint8_t st[2] = {};
    if (BoardHal::instance().i2cWriteRead(kAddrSt25, &cmd, 1, st, 2, kI2cFreqHz) != ESP_OK) {
        return 0;
    }
    return static_cast<int>(st[0]) | ((static_cast<int>(st[1]) & 0xC0) << 2);
}

int NfcSt25r3916::readFifo(uint8_t* out, int max_len) {
    int avail = readFifoSize();
    if (avail <= 0) return 0;
    int to_read = (avail < max_len) ? avail : max_len;
    uint8_t cmd = kOpReadFifo;
    if (BoardHal::instance().i2cWriteRead(kAddrSt25, &cmd, 1, out, to_read, kI2cFreqHz) != ESP_OK) {
        return -1;
    }
    return to_read;
}

bool NfcSt25r3916::setTransmitLength(uint16_t bytes, uint8_t bits) {
    uint16_t v = static_cast<uint16_t>(((bytes & 0x01FFu) << 3) | (bits & 0x07u));
    uint8_t buf[3] = {
        kRegNumTx1,
        static_cast<uint8_t>(v >> 8),
        static_cast<uint8_t>(v & 0xFF)
    };
    return BoardHal::instance().i2cWrite(kAddrSt25, buf, 3, kI2cFreqHz) == ESP_OK;
}

bool NfcSt25r3916::setNrtMs(uint32_t ms) {
    uint64_t ticks = (static_cast<uint64_t>(ms) * 13560ULL + 63ULL) / 64ULL;
    uint16_t val = static_cast<uint16_t>(std::clamp<uint64_t>(ticks, 1ULL, 0xFFFFULL));
    uint8_t buf[3] = {
        kRegNrt1,
        static_cast<uint8_t>(val >> 8),
        static_cast<uint8_t>(val & 0xFF)
    };
    return BoardHal::instance().i2cWrite(kAddrSt25, buf, 3, kI2cFreqHz) == ESP_OK;
}

bool NfcSt25r3916::enableRfField() {
    uint8_t op = 0;
    if (!readReg(kRegOpCtrl, op)) return false;
    if ((op & 0x48) == 0x48) return true;

    directCmd(kCmdInitFieldOn);
    vTaskDelay(pdMS_TO_TICKS(6));
    return modifyReg(kRegOpCtrl, 0x48, 0x00);
}

bool NfcSt25r3916::configureNfcA() {
    directCmd(kCmdStopAll);
    modifyReg(kRegOpCtrl, 0x00, 0x04);

    writeReg(kRegMode, 0x09);          // ISO14443A initiator | nfc_ar8_auto
    writeReg(kRegBitRate, 0x00);       // 106 kbps TX & RX
    writeReg(kRegIso14443A, 0x00);
    modifyReg(kRegTimerEmv, 0x00, 0x03);
    modifyReg(kRegAuxDef, 0x00, 0x04); // enable correlator

    writeRegB(kRegBOvershoot1, 0x40);
    writeRegB(kRegBOvershoot2, 0x03);
    writeRegB(kRegBUndershoot1, 0x40);
    writeRegB(kRegBUndershoot2, 0x03);
    writeRegB(kRegBCorrelator1, 0x47);
    writeRegB(kRegBCorrelator2, 0x00);

    writeReg(kRegRxConf1, 0x08);
    writeReg(kRegRxConf2, 0x2D);
    writeReg(kRegRxConf3, 0xD8);
    writeReg(kRegRxConf4, 0x22);
    directCmd(kCmdResetRxGain);

    uint8_t mask_zero[5] = { kRegMaskMainIrq, 0x00, 0x00, 0x00, 0x00 };
    BoardHal::instance().i2cWrite(kAddrSt25, mask_zero, 5, kI2cFreqHz);
    clearInterrupts();

    return enableRfField();
}

bool NfcSt25r3916::init() {
    if (!BoardHal::instance().i2cProbe(kAddrSt25)) {
        ESP_LOGW(TAG, "ST25R3916 NFC @0x50 not found");
        return false;
    }

    uint8_t id = 0;
    for (int i = 0; i < 5; ++i) {
        if (readReg(kRegIcIdentity, id) && ((id & 0xF8) == 0x28)) break;
        vTaskDelay(pdMS_TO_TICKS(15));
    }
    if ((id & 0xF8) != 0x28) {
        ESP_LOGW(TAG, "Unexpected ST25R3916 IC identity: 0x%02X", id);
        return false;
    }

    directCmd(kCmdStopAll);
    modifyReg(kRegOpCtrl, 0x00, 0x48);
    vTaskDelay(pdMS_TO_TICKS(2));
    directCmd(kCmdSetDefault);
    const uint8_t errata[3] = { kCmdTestAccess, 0x04, 0x10 };
    BoardHal::instance().i2cWrite(kAddrSt25, errata, sizeof(errata), kI2cFreqHz);

    writeReg(kRegIoConf1, 0x07);
    writeReg(kRegIoConf2, 0x84);       // sup3V=1, io_drv_lvl=1, i2c_thd=100kHz
    writeReg(kRegTxDriver, 0xD0);

    writeRegB(kRegBResAmMod, 0x80);
    modifyReg(kRegIoConf2, 0x20, 0x00); // aat_en
    writeRegB(kRegBResAmMod, 0x00);
    writeReg(kRegExtFieldOn, 0x13);
    writeReg(kRegExtFieldOff, 0x02);
    modifyReg(kRegPassiveTarget, 0x50, 0xF0);
    writeReg(kRegPtMod, 0x5F);
    writeRegB(kRegBEmdSuppress, 0x40);
    writeReg(kRegAntTune1, 0x82);
    writeReg(kRegAntTune2, 0x82);
    modifyReg(kRegOpCtrl, 0x03, 0x00);
    directCmd(kCmdClearFifo);

    uint8_t mask_init[5] = { kRegMaskMainIrq, 0x7F, 0xFF, 0x00, 0xFF };
    BoardHal::instance().i2cWrite(kAddrSt25, mask_init, 5, kI2cFreqHz);
    clearInterrupts();
    modifyReg(kRegOpCtrl, 0x80, 0x00);
    bool osc_ok = false;
    for (int i = 0; i < 30; ++i) {
        uint8_t aux = 0;
        if (readReg(kRegAuxDisplay, aux) && (aux & 0x10)) {
            osc_ok = true;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }

    directCmd(kCmdAdjustRegs);
    vTaskDelay(pdMS_TO_TICKS(6));

    configureNfcA();

    uint8_t op = 0, aux = 0, reg_disp = 0;
    readReg(kRegOpCtrl, op);
    readReg(kRegAuxDisplay, aux);
    readRegB(kRegBRegDisplay, reg_disp);

    ready_ = true;
    ESP_LOGI(TAG, "ST25R3916 NFC ready @0x50 (IC_ID=0x%02X osc=%d OP=0x%02X AUX=0x%02X REG=0x%02X)",
             id, osc_ok ? 1 : 0, op, aux, reg_disp);
    return true;
}

int NfcSt25r3916::transceive(const uint8_t* tx, int tx_len, uint8_t* rx, int rx_max,
                             bool with_crc, int min_rx_bytes, int timeout_ms) {
    setNrtMs(static_cast<uint32_t>(timeout_ms));
    clearInterrupts();
    directCmd(kCmdClearFifo);

    if (tx_len > 0) {
        if (tx_len > 64) return -1;
        uint8_t fbuf[65];
        fbuf[0] = kOpWriteFifo;
        memcpy(fbuf + 1, tx, tx_len);
        if (BoardHal::instance().i2cWrite(kAddrSt25, fbuf, tx_len + 1, kI2cFreqHz) != ESP_OK) {
            return -1;
        }
    }
    setTransmitLength(static_cast<uint16_t>(tx_len), 0);
    directCmd(with_crc ? kCmdTxWithCrc : kCmdTxNoCrc);

    const int64_t deadline_us = esp_timer_get_time() + static_cast<int64_t>(timeout_ms + 5) * 1000LL;
    bool seen_rxs = false;
    while (esp_timer_get_time() < deadline_us) {
        uint32_t irq = readInterrupts();
        if (irq & kIrqRxs) seen_rxs = true;
        if ((irq & kIrqErr) && !(irq & kIrqRxe)) {
            return 0;
        }
        if (irq & kIrqRxe) {
            int n = readFifo(rx, rx_max);
            if (n <= 0) return 0;
            if (with_crc && n >= 2 && min_rx_bytes >= 3) n -= 2;
            return n;
        }
        if (seen_rxs && readFifoSize() >= min_rx_bytes) {
            esp_rom_delay_us(250);
            int n = readFifo(rx, rx_max);
            if (n <= 0) return 0;
            if (with_crc && n >= 2 && min_rx_bytes >= 3) n -= 2;
            return n;
        }
        if ((irq & kIrqNre) && !seen_rxs) {
            return 0;
        }
        esp_rom_delay_us(250);
    }
    return 0;
}

bool NfcSt25r3916::readType2Pages(uint8_t start_page, uint8_t* out16) {
    writeReg(kRegIso14443A, 0x00);
    modifyReg(kRegAuxDef, 0x00, 0x80); // expect 2-byte CRC on response
    uint8_t cmd[2] = { 0x30, start_page };
    uint8_t resp[20] = {};
    int n = transceive(cmd, 2, resp, sizeof(resp), true, 18, 15);
    if (n < 16) return false;
    memcpy(out16, resp, 16);
    return true;
}

bool NfcSt25r3916::writeType2Page(uint8_t page, const uint8_t data4[4]) {
    // ISO14443A Type 2 WRITE (0xA2 page b0 b1 b2 b3) transmits with CRC,
    // and the tag replies with a 4-bit ACK nibble (0x0A) WITHOUT CRC!
    writeReg(kRegIso14443A, 0x00);
    modifyReg(kRegAuxDef, 0x80, 0x00); // no_crc_rx = 1 for 4-bit ACK
    uint8_t cmd[6] = { 0xA2, page, data4[0], data4[1], data4[2], data4[3] };
    uint8_t ack[4] = {};
    int n = transceive(cmd, 6, ack, sizeof(ack), true, 1, 16);
    modifyReg(kRegAuxDef, 0x00, 0x80);
    if (n < 1 || (ack[0] & 0x0F) != 0x0A) {
        ESP_LOGW(TAG, "Type2 WRITE page %u failed (n=%d ack=0x%02X)", page, n, ack[0]);
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(6)); // NTAG21x EEPROM program cycle
    return true;
}

NfcCardKind NfcSt25r3916::parseNdefMemory(const uint8_t* mem, int len,
                                          char* out_card_id, int out_max, PlayerProfile& out_prof) {
    int pos = 0;
    while (pos < len) {
        uint8_t t = mem[pos++];
        if (t == 0x00) continue;
        if (t == 0xFE) break;
        if (pos >= len) break;
        int l = mem[pos++];
        if (l == 0xFF) {
            if (pos + 2 > len) break;
            l = (mem[pos] << 8) | mem[pos + 1];
            pos += 2;
        }
        if (t == 0x03 && l > 0 && pos + l <= len) {
            int r = pos;
            int end = pos + l;
            while (r + 3 <= end) {
                uint8_t hdr = mem[r++];
                uint8_t tnf = hdr & 0x07;
                bool sr = (hdr & 0x10) != 0;
                bool il = (hdr & 0x08) != 0;
                uint8_t type_len = mem[r++];
                uint32_t pay_len = 0;
                if (sr) {
                    if (r >= end) break;
                    pay_len = mem[r++];
                } else {
                    if (r + 4 > end) break;
                    pay_len = (static_cast<uint32_t>(mem[r]) << 24) |
                              (static_cast<uint32_t>(mem[r + 1]) << 16) |
                              (static_cast<uint32_t>(mem[r + 2]) << 8) |
                              static_cast<uint32_t>(mem[r + 3]);
                    r += 4;
                }
                uint8_t id_len = 0;
                if (il) {
                    if (r >= end) break;
                    id_len = mem[r++];
                }
                if (r + type_len + id_len + static_cast<int>(pay_len) > end) break;
                const char* type_ptr = reinterpret_cast<const char*>(mem + r);
                r += type_len + id_len;
                const char* pay_ptr = reinterpret_cast<const char*>(mem + r);
                r += static_cast<int>(pay_len);

                // 1. PulseClash Player Profile Card (NTAG215: Name + 50 cards + 12-card deck!)
                if (tnf == 2 && type_len == strlen(kPlayerMime) &&
                    memcmp(type_ptr, kPlayerMime, type_len) == 0) {
                    if (decodePlayerNdefJson(pay_ptr, pay_len, out_prof)) {
                        return NfcCardKind::PLAYER_CARD;
                    }
                }

                // 2. Single PulseClash Card (legacy/CardputerZero single-card NDEF)
                if (tnf == 2 && type_len == strlen(kPulseMime) &&
                    memcmp(type_ptr, kPulseMime, type_len) == 0) {
                    std::string js(pay_ptr, pay_len);
                    size_t kpos = js.find("\"cardId\"");
                    if (kpos != std::string::npos) {
                        size_t colon = js.find(':', kpos);
                        size_t q1 = (colon != std::string::npos) ? js.find('"', colon + 1) : std::string::npos;
                        size_t q2 = (q1 != std::string::npos) ? js.find('"', q1 + 1) : std::string::npos;
                        if (q1 != std::string::npos && q2 != std::string::npos && q2 > q1 + 1) {
                            std::string cid = js.substr(q1 + 1, q2 - q1 - 1);
                            snprintf(out_card_id, out_max, "%s", cid.c_str());
                            return NfcCardKind::PULSE_CARD;
                        }
                    }
                }
                if (hdr & 0x40) break;
            }
            return NfcCardKind::OTHER_DATA;
        }
        pos += l;
    }
    return NfcCardKind::NONE;
}

NfcCardKind NfcSt25r3916::inspectType2Tag(char* out_card_id, int out_max,
                                          PlayerProfile& out_prof, uint16_t& out_cap_bytes) {
    out_cap_bytes = 0;
    uint8_t hdr16[16] = {};
    if (readType2Pages(0, hdr16)) {
        if (hdr16[12] == 0xE1) {
            out_cap_bytes = static_cast<uint16_t>(hdr16[14]) * 8u;
        }
    }

    // Read up to 64 pages (256 bytes, pages 4..67) stopping early once TLV terminator 0xFE is seen
    uint8_t mem[256] = {};
    int got = 0;
    int expected_end = 0;
    for (uint8_t page = 4; page < 68; page += 4) {
        if (!readType2Pages(page, mem + got)) break;
        got += 16;

        // Fast check on first 16 bytes: if blank or immediate terminator, no need to read further
        if (got == 16) {
            bool all_zero = true;
            for (int i = 0; i < 16; ++i) {
                if (mem[i] != 0x00) { all_zero = false; break; }
            }
            if (all_zero || mem[0] == 0xFE || (mem[0] == 0x03 && mem[1] == 0x00)) {
                return NfcCardKind::BLANK;
            }
            if (mem[0] == 0x03 && mem[1] > 0 && mem[1] < 0xFF) {
                expected_end = 2 + static_cast<int>(mem[1]) + 1; // TLV header + body + 0xFE
            }
        }
        if (expected_end > 0 && got >= expected_end) break;
        if (expected_end == 0 && memchr(mem + got - 16, 0xFE, 16)) break;
    }
    if (got < 4) return NfcCardKind::BLANK;

    NfcCardKind parsed = parseNdefMemory(mem, got, out_card_id, out_max, out_prof);
    if (parsed == NfcCardKind::PLAYER_CARD || parsed == NfcCardKind::PULSE_CARD) {
        return parsed;
    }

    bool all_zero = true;
    for (int i = 0; i < std::min(got, 16); ++i) {
        if (mem[i] != 0x00) { all_zero = false; break; }
    }
    if (all_zero || mem[0] == 0xFE || (mem[0] == 0x03 && mem[1] == 0x00)) {
        return NfcCardKind::BLANK;
    }
    return NfcCardKind::OTHER_DATA;
}

bool NfcSt25r3916::writeType2PlayerProfile(const PlayerProfile& prof) {
    // 1. Inspect Capability Container (Page 3)
    uint8_t hdr16[16] = {};
    uint16_t cap_bytes = 496;
    if (readType2Pages(0, hdr16)) {
        if (hdr16[12] != 0xE1) {
            // Blank NTAG215 without CC yet -> initialize standard NTAG215 CC (E1 10 3E 00 = 496B NDEF)
            const uint8_t cc[4] = { 0xE1, 0x10, 0x3E, 0x00 };
            if (!writeType2Page(3, cc)) {
                ESP_LOGW(TAG, "Failed to write NTAG215 CC at page 3");
            }
        } else {
            cap_bytes = static_cast<uint16_t>(hdr16[14]) * 8u;
        }
    }

    // 2. Encode compact JSON NDEF (application/vnd.pulse.player+json)
    //    ~140B JSON + 36B NDEF/MIME header + 3B TLV = ~180B (fits easily in NTAG215's 496B/504B!)
    char payload[240] = {};
    int pay_len = encodePlayerNdefJson(prof, payload, sizeof(payload));
    if (pay_len <= 0) return false;

    int mime_len = static_cast<int>(strlen(kPlayerMime));
    bool short_rec = (pay_len <= 255);
    int rec_len = (short_rec ? 3 : 6) + mime_len + pay_len;

    uint8_t tlv[288] = {};
    int p = 0;
    tlv[p++] = 0x03; // NDEF Message TLV
    if (rec_len < 0xFF) {
        tlv[p++] = static_cast<uint8_t>(rec_len);
    } else {
        tlv[p++] = 0xFF;
        tlv[p++] = static_cast<uint8_t>((rec_len >> 8) & 0xFF);
        tlv[p++] = static_cast<uint8_t>(rec_len & 0xFF);
    }
    tlv[p++] = short_rec ? 0xD2 : 0xC2; // MB=1, ME=1, CF=0, SR=short_rec, IL=0, TNF=2 (MIME)
    tlv[p++] = static_cast<uint8_t>(mime_len);
    if (short_rec) {
        tlv[p++] = static_cast<uint8_t>(pay_len);
    } else {
        tlv[p++] = 0;
        tlv[p++] = 0;
        tlv[p++] = static_cast<uint8_t>((pay_len >> 8) & 0xFF);
        tlv[p++] = static_cast<uint8_t>(pay_len & 0xFF);
    }
    memcpy(tlv + p, kPlayerMime, mime_len); p += mime_len;
    memcpy(tlv + p, payload, pay_len);      p += pay_len;
    tlv[p++] = 0xFE;                        // Terminator TLV
    while (p % 4 != 0) tlv[p++] = 0x00;

    if (cap_bytes > 0 && p > static_cast<int>(cap_bytes)) {
        ESP_LOGW(TAG, "Tag capacity too small (%uB < %dB needed for 50-card profile); falling back to NVS",
                 cap_bytes, p);
        return false;
    }

    int num_pages = p / 4;
    ESP_LOGI(TAG, "Writing PlayerProfile '%s' (%dB / %d pages) to NTAG215...", prof.name, p, num_pages);
    for (int i = 0; i < num_pages; ++i) {
        uint8_t page = static_cast<uint8_t>(4 + i);
        if (!writeType2Page(page, tlv + i * 4)) {
            return false;
        }
    }

    // 3. Read-back verification!
    char dummy_cid[20] = {};
    PlayerProfile verified;
    uint16_t vcap = 0;
    NfcCardKind vkind = inspectType2Tag(dummy_cid, sizeof(dummy_cid), verified, vcap);
    if (vkind == NfcCardKind::PLAYER_CARD &&
        verified.collection_count == prof.collection_count &&
        memcmp(verified.collection, prof.collection, prof.collection_count) == 0 &&
        verified.deck_count == prof.deck_count &&
        memcmp(verified.deck, prof.deck, prof.deck_count) == 0) {
        ESP_LOGI(TAG, "NTAG215 PlayerProfile write + read-back verify PASSED ('%s', %u cards, %u deck)!",
                 verified.name, verified.collection_count, verified.deck_count);
        return true;
    }
    ESP_LOGW(TAG, "NTAG215 PlayerProfile read-back verification mismatch!");
    return false;
}

bool NfcSt25r3916::writeType2PulseCard(const char* card_rid) {
    // 1. Check Capability Container at page 3 (bytes 12..15 of page 0 read)
    uint8_t hdr16[16] = {};
    if (readType2Pages(0, hdr16)) {
        if (hdr16[12] != 0xE1) {
            const uint8_t cc[4] = { 0xE1, 0x10, 0x3E, 0x00 };
            if (!writeType2Page(3, cc)) {
                ESP_LOGW(TAG, "Failed to initialize CC at page 3 (may be locked)");
            }
        }
    }

    char payload[48];
    int pay_len = snprintf(payload, sizeof(payload), "{\"v\":1,\"cardId\":\"%s\"}", card_rid);
    int mime_len = static_cast<int>(strlen(kPulseMime));
    int rec_len = 3 + mime_len + pay_len;

    uint8_t tlv[96] = {};
    int p = 0;
    tlv[p++] = 0x03;
    tlv[p++] = static_cast<uint8_t>(rec_len);
    tlv[p++] = 0xD2;
    tlv[p++] = static_cast<uint8_t>(mime_len);
    tlv[p++] = static_cast<uint8_t>(pay_len);
    memcpy(tlv + p, kPulseMime, mime_len);  p += mime_len;
    memcpy(tlv + p, payload, pay_len);      p += pay_len;
    tlv[p++] = 0xFE;
    while (p % 4 != 0) tlv[p++] = 0x00;

    int num_pages = p / 4;
    ESP_LOGI(TAG, "Writing PulseClash NDEF '%s' (%d bytes, %d pages)...", card_rid, p, num_pages);

    for (int i = 0; i < num_pages; ++i) {
        uint8_t page = static_cast<uint8_t>(4 + i);
        if (!writeType2Page(page, tlv + i * 4)) {
            return false;
        }
    }

    char verify_id[20] = {};
    PlayerProfile dummy_prof;
    uint16_t dummy_cap = 0;
    NfcCardKind kind = inspectType2Tag(verify_id, sizeof(verify_id), dummy_prof, dummy_cap);
    if (kind == NfcCardKind::PULSE_CARD && strcmp(verify_id, card_rid) == 0) {
        ESP_LOGI(TAG, "Type2 NDEF write + read-back verify PASSED (%s)!", verify_id);
        return true;
    }
    ESP_LOGW(TAG, "Type2 NDEF read-back mismatch (got '%s', expected '%s')", verify_id, card_rid);
    return false;
}

NfcTagEvent NfcSt25r3916::pollOnce(uint32_t now_ms) {
    NfcTagEvent ev;
    if (!ready_) return ev;

    uint8_t op = 0;
    if (!readReg(kRegOpCtrl, op) || (op & 0x48) != 0x48) {
        configureNfcA();
    }

    // 1. WUPA (0x52 short frame)
    directCmd(kCmdStopAll);
    directCmd(kCmdResetRxGain);
    setNrtMs(5);
    writeReg(kRegIso14443A, 0x01);
    modifyReg(kRegAuxDef, 0x80, 0x00);
    clearInterrupts();
    directCmd(kCmdClearFifo);
    setTransmitLength(0, 0);
    directCmd(kCmdTxWupa);

    bool got_atqa = false;
    bool seen_rxs = false;
    const int64_t wupa_deadline = esp_timer_get_time() + 7000LL;
    while (esp_timer_get_time() < wupa_deadline) {
        uint32_t irq = readInterrupts();
        if (irq & kIrqRxs) seen_rxs = true;
        if (irq & (kIrqRxe | kIrqCol)) {
            if (readFifoSize() >= 2) {
                uint8_t atqa[4] = {};
                if (readFifo(atqa, 2) == 2) got_atqa = true;
            }
            break;
        }
        if (seen_rxs && readFifoSize() >= 2) {
            uint8_t atqa[4] = {};
            if (readFifo(atqa, 2) == 2) got_atqa = true;
            break;
        }
        if ((irq & kIrqNre) && !seen_rxs) break;
        esp_rom_delay_us(200);
    }

    if (!got_atqa) {
        if (no_tag_streak_ < 12) ++no_tag_streak_;
        if (no_tag_streak_ >= 6) tag_present_prev_ = false;
        return ev;
    }
    no_tag_streak_ = 0;

    // 2. Anticollision + Select (CL1..CL3)
    uint8_t uid[10] = {};
    int uid_len = 0;
    uint8_t sak = 0;
    bool ok = false;

    for (uint8_t cl = 0; cl < 3; ++cl) {
        uint8_t sel_cmd = static_cast<uint8_t>(0x93 + cl * 2);

        writeReg(kRegIso14443A, 0x01);
        modifyReg(kRegAuxDef, 0x00, 0x80);
        uint8_t anti[2] = { sel_cmd, 0x20 };
        uint8_t rx[8] = {};
        int n = transceive(anti, 2, rx, sizeof(rx), false, 5, 10);
        if (n < 5) break;
        if ((rx[0] ^ rx[1] ^ rx[2] ^ rx[3]) != rx[4]) break;

        writeReg(kRegIso14443A, 0x00);
        modifyReg(kRegAuxDef, 0x00, 0x80);
        uint8_t sel[7] = { sel_cmd, 0x70, rx[0], rx[1], rx[2], rx[3], rx[4] };
        uint8_t sak_rx[6] = {};
        int sn = transceive(sel, 7, sak_rx, sizeof(sak_rx), true, 3, 10);
        if (sn < 1) break;
        sak = sak_rx[0];

        if (rx[0] == 0x88 && uid_len + 3 <= 10) {
            memcpy(uid + uid_len, rx + 1, 3);
            uid_len += 3;
        } else if (uid_len + 4 <= 10) {
            memcpy(uid + uid_len, rx, 4);
            uid_len += 4;
            ok = true;
            break;
        }
    }

    if (ok && uid_len >= 4) {
        uint32_t h = fnv1a(uid, uid_len);
        bool debounced = (h == last_uid_hash_) && (tag_present_prev_ || (now_ms - last_tap_ms_ < kTapDebounceMs));
        tag_present_prev_ = true;

        if (!debounced) {
            ev.valid = true;
            memcpy(ev.uid, uid, uid_len);
            ev.uid_len = static_cast<uint8_t>(uid_len);
            ev.sak = sak;
            ev.uid_hash = h;
            for (int i = 0; i < uid_len && i < 10; ++i) {
                snprintf(ev.uid_hex + i * 2, sizeof(ev.uid_hex) - i * 2, "%02X", uid[i]);
            }

            NfcArmMode mode = arm_mode_;
            if (mode == NfcArmMode::PLAYER_PROFILE) {
                // ARMED PLAYER PROFILE WRITE (Name + 50 cards + 12-card deck -> NTAG215 or NVS fallback!)
                arm_mode_ = NfcArmMode::NONE;
                PlayerProfile prof = armed_profile_;
                prof.uid_hash = h;
                prof.loaded = true;
                bool wrote_ndef = false;
                if (sak == 0x00) {
                    wrote_ndef = writeType2PlayerProfile(prof);
                }
                if (wrote_ndef) {
                    ev.write_status = NfcWriteStatus::WRITTEN_VERIFIED;
                    ev.kind = NfcCardKind::PLAYER_CARD;
                    ev.has_player_profile = true;
                    ev.profile = prof;
                    ev.capacity_bytes = 496;
                } else if (saveUidProfile(h, prof)) {
                    ev.write_status = NfcWriteStatus::BOUND_IN_NVS;
                    ev.kind = NfcCardKind::PLAYER_CARD;
                    ev.has_player_profile = true;
                    ev.from_uid_binding = true;
                    ev.profile = prof;
                } else {
                    ev.write_status = NfcWriteStatus::WRITE_FAILED;
                    ev.kind = (sak == 0x00) ? NfcCardKind::OTHER_DATA : NfcCardKind::READ_ONLY;
                }
            } else if (mode == NfcArmMode::SINGLE_CARD) {
                arm_mode_ = NfcArmMode::NONE;
                bool wrote_ndef = false;
                if (sak == 0x00) {
                    wrote_ndef = writeType2PulseCard(armed_card_rid_);
                }
                if (wrote_ndef) {
                    ev.write_status = NfcWriteStatus::WRITTEN_VERIFIED;
                    ev.kind = NfcCardKind::PULSE_CARD;
                    ev.has_pulse_card = true;
                    snprintf(ev.pulse_card_id, sizeof(ev.pulse_card_id), "%s", armed_card_rid_);
                } else if (saveUidBinding(h, armed_card_rid_)) {
                    ev.write_status = NfcWriteStatus::BOUND_IN_NVS;
                    ev.kind = NfcCardKind::PULSE_CARD;
                    ev.has_pulse_card = true;
                    ev.from_uid_binding = true;
                    snprintf(ev.pulse_card_id, sizeof(ev.pulse_card_id), "%s", armed_card_rid_);
                } else {
                    ev.write_status = NfcWriteStatus::WRITE_FAILED;
                    ev.kind = (sak == 0x00) ? NfcCardKind::OTHER_DATA : NfcCardKind::READ_ONLY;
                }
            } else {
                // NORMAL READ FLOW: Check NTAG215 NDEF (PlayerProfile or SingleCard) -> NVS UID fallback!
                if (sak == 0x00) {
                    ev.kind = inspectType2Tag(ev.pulse_card_id, sizeof(ev.pulse_card_id),
                                              ev.profile, ev.capacity_bytes);
                    if (ev.kind == NfcCardKind::PLAYER_CARD) {
                        ev.has_player_profile = true;
                        ev.profile.uid_hash = h;
                    } else if (ev.kind == NfcCardKind::PULSE_CARD) {
                        ev.has_pulse_card = true;
                    }
                } else {
                    ev.kind = NfcCardKind::READ_ONLY;
                }
                if (!ev.has_player_profile && lookupUidProfile(h, ev.profile)) {
                    ev.has_player_profile = true;
                    ev.from_uid_binding = true;
                    ev.profile.uid_hash = h;
                    ev.kind = NfcCardKind::PLAYER_CARD;
                } else if (!ev.has_player_profile && !ev.has_pulse_card &&
                           lookupUidBinding(h, ev.pulse_card_id, sizeof(ev.pulse_card_id))) {
                    ev.has_pulse_card = true;
                    ev.from_uid_binding = true;
                    ev.kind = NfcCardKind::PULSE_CARD;
                }
            }

            last_uid_hash_ = h;
            last_tap_ms_ = now_ms;
            ESP_LOGI(TAG, "NFC TAP! UID=%s SAK=0x%02X cap=%uB kind=%u write=%u player=%s card=%s",
                     ev.uid_hex, sak, ev.capacity_bytes, static_cast<unsigned>(ev.kind),
                     static_cast<unsigned>(ev.write_status),
                     ev.has_player_profile ? ev.profile.name : "-",
                     ev.has_pulse_card ? ev.pulse_card_id : "-");
        }

        // Send HLTA (0x50 0x00)
        writeReg(kRegIso14443A, 0x00);
        uint8_t hlta[2] = { 0x50, 0x00 };
        uint8_t dummy[4] = {};
        transceive(hlta, 2, dummy, sizeof(dummy), true, 1, 2);
    }

    return ev;
}
