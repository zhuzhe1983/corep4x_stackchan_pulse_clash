#pragma once

#include <cstdint>
#include <string>
#include "player_profile.hpp"

enum class NfcCardKind : uint8_t {
    NONE = 0,
    PLAYER_CARD,  // Initialized PulseClash Player Card (NTAG215 50-card collection + deck, or NVS UID-bound)
    PULSE_CARD,   // Single-card PulseClash NDEF or NVS-bound card
    BLANK,        // Empty Type-2 tag ready to be initialized!
    OTHER_DATA,   // Type-2 tag containing non-PulseClash data (can overwrite)
    READ_ONLY,    // Non-Type-2 / read-only tag (e.g. MIFARE Classic / transit badge — supports NVS UID profile!)
};

enum class NfcWriteStatus : uint8_t {
    NONE = 0,
    WRITTEN_VERIFIED, // Written to NTAG215 NDEF & byte-for-byte read-back verified!
    BOUND_IN_NVS,     // Read-only / small tag UID bound in NVS with full 50-card player profile!
    WRITE_FAILED,     // Write & fallback failed
};

enum class NfcArmMode : uint8_t {
    NONE = 0,
    SINGLE_CARD,
    PLAYER_PROFILE,
};

struct NfcTagEvent {
    bool valid = false;
    uint8_t uid[10] = {};
    uint8_t uid_len = 0;
    uint8_t sak = 0;
    uint32_t uid_hash = 0;
    char uid_hex[24] = {};
    uint16_t capacity_bytes = 0; // Parsed from Type-2 CC (e.g. 496/504 for NTAG215, 144 for NTAG213)

    NfcCardKind kind = NfcCardKind::NONE;
    NfcWriteStatus write_status = NfcWriteStatus::NONE;
    bool has_pulse_card = false;
    bool has_player_profile = false;
    bool from_uid_binding = false;
    char pulse_card_id[20] = {}; // Single-card RID e.g. "H038"
    PlayerProfile profile;       // Decoded 50-card PlayerProfile when PLAYER_CARD!
};

class NfcSt25r3916 {
public:
    static NfcSt25r3916& instance();

    bool init();
    bool isReady() const { return ready_; }

    // Arm next tap to write a complete NTAG215 Player Profile (name + 50 cards + 12-card deck)
    void armWritePlayerProfile(const PlayerProfile& prof);

    // Legacy single-card arm (also supported)
    void armWriteCard(const char* card_rid);

    void disarmWrite();
    bool isWriteArmed() const { return arm_mode_ != NfcArmMode::NONE; }
    NfcArmMode armMode() const { return arm_mode_; }

    // Clear all NVS UID-to-card & UID-to-profile bindings
    void clearUidBindings();

    // Poll once for an ISO14443A card. Handles normal read OR armed write+verify cleanly!
    NfcTagEvent pollOnce(uint32_t now_ms);

private:
    bool writeReg(uint8_t reg, uint8_t val);
    bool readReg(uint8_t reg, uint8_t& val);
    bool writeRegB(uint8_t reg, uint8_t val);
    bool readRegB(uint8_t reg, uint8_t& val);
    bool modifyReg(uint8_t reg, uint8_t set_mask, uint8_t clear_mask);
    bool directCmd(uint8_t cmd);
    bool clearInterrupts();
    uint32_t readInterrupts();
    int readFifoSize();
    int readFifo(uint8_t* out, int max_len);
    bool setTransmitLength(uint16_t bytes, uint8_t bits = 0);
    bool setNrtMs(uint32_t ms);
    bool configureNfcA();
    bool enableRfField();
    int transceive(const uint8_t* tx, int tx_len, uint8_t* rx, int rx_max,
                   bool with_crc, int min_rx_bytes, int timeout_ms);

    // Type-2 tag read / inspect / write / verify
    bool readType2Pages(uint8_t start_page, uint8_t* out16);
    bool writeType2Page(uint8_t page, const uint8_t data4[4]);
    NfcCardKind inspectType2Tag(char* out_card_id, int out_max, PlayerProfile& out_prof, uint16_t& out_cap_bytes);
    bool writeType2PulseCard(const char* card_rid);
    bool writeType2PlayerProfile(const PlayerProfile& prof);
    NfcCardKind parseNdefMemory(const uint8_t* mem, int len, char* out_card_id, int out_max, PlayerProfile& out_prof);

    // NVS fallback storage (for read-only / non-NTAG215 cards)
    bool lookupUidBinding(uint32_t uid_hash, char* out_id, int out_max);
    bool saveUidBinding(uint32_t uid_hash, const char* card_rid);
    bool lookupUidProfile(uint32_t uid_hash, PlayerProfile& out_prof);
    bool saveUidProfile(uint32_t uid_hash, const PlayerProfile& prof);

    bool ready_ = false;
    uint32_t last_uid_hash_ = 0;
    uint32_t last_tap_ms_ = 0;
    bool tag_present_prev_ = false;
    uint8_t no_tag_streak_ = 0;

    volatile NfcArmMode arm_mode_ = NfcArmMode::NONE;
    char armed_card_rid_[20] = {};
    PlayerProfile armed_profile_;
};
