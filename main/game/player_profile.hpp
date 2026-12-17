#pragma once

#include <cstddef>
#include <cstdint>
#include "i18n.hpp"

// CardputerZero-inspired hardware casing quality tiers (外壳版本)
enum class CardShell : uint8_t {
    GREEN  = 0, // 绿壳 · 标准版 (Common)
    BLUE   = 1, // 蓝壳 · 精良版 (Rare: 主控 +1 耐久)
    PURPLE = 2, // 紫壳 · 史诗版 (Epic: 主控 +1 攻击)
    RED    = 3, // 红壳 · 限定版 (Legendary: 主控 +1 攻击 / +1 耐久)
};

constexpr int kPacksPerInit      = 5;
constexpr int kCardsPerPack      = 10;
constexpr int kCollectionSize    = kPacksPerInit * kCardsPerPack; // 50 cards total!
constexpr int kPlayerDeckSize    = 12;                            // Player chooses 12 from 50
constexpr int kPlayerNameMaxLen  = 16;

inline uint8_t packCardByte(uint8_t card_id, CardShell shell) {
    return static_cast<uint8_t>((card_id & 0x1Fu) | ((static_cast<uint8_t>(shell) & 0x03u) << 5));
}

inline uint8_t unpackCardId(uint8_t packed) {
    return static_cast<uint8_t>(packed & 0x1Fu);
}

inline CardShell unpackCardShell(uint8_t packed) {
    return static_cast<CardShell>((packed >> 5) & 0x03u);
}

inline int shellAtkBonus(CardShell s) {
    return (s == CardShell::PURPLE || s == CardShell::RED) ? 1 : 0;
}

inline int shellHpBonus(CardShell s) {
    return (s == CardShell::BLUE || s == CardShell::RED) ? 1 : 0;
}

inline const char* shellName(CardShell s) {
    switch (s) {
        case CardShell::GREEN:  return tr("绿壳", "GREEN",  "緑シェル");
        case CardShell::BLUE:   return tr("蓝壳", "BLUE",   "青シェル");
        case CardShell::PURPLE: return tr("紫壳", "PURPLE", "紫シェル");
        case CardShell::RED:    return tr("红壳", "RED",    "赤シェル");
    }
    return tr("绿壳", "GREEN", "緑シェル");
}

struct PlayerProfile {
    bool     loaded           = false;
    char     name[kPlayerNameMaxLen + 1] = {};
    uint8_t  collection[kCollectionSize] = {}; // 50 packed cards (id + shell)
    uint8_t  collection_count = 0;
    uint8_t  deck[kPlayerDeckSize]       = {}; // 12 indices (0..49) into collection[]
    uint8_t  deck_count       = 0;
    uint16_t wins             = 0;
    uint16_t losses           = 0;
    uint32_t uid_hash         = 0;

    bool isInDeck(int col_idx) const {
        for (int i = 0; i < deck_count; ++i) {
            if (deck[i] == col_idx) return true;
        }
        return false;
    }

    bool toggleDeckCard(int col_idx) {
        if (col_idx < 0 || col_idx >= collection_count) return false;
        for (int i = 0; i < deck_count; ++i) {
            if (deck[i] == col_idx) {
                for (int j = i; j + 1 < deck_count; ++j) deck[j] = deck[j + 1];
                deck_count--;
                return true;
            }
        }
        if (deck_count < kPlayerDeckSize) {
            deck[deck_count++] = static_cast<uint8_t>(col_idx);
            return true;
        }
        return false;
    }

    void countShells(int out_counts[4]) const {
        out_counts[0] = out_counts[1] = out_counts[2] = out_counts[3] = 0;
        for (int i = 0; i < collection_count; ++i) {
            int s = static_cast<int>(unpackCardShell(collection[i]));
            if (s >= 0 && s < 4) out_counts[s]++;
        }
    }
};

// Generate 5 random starter packs x 10 cards = 50 cards with Green/Blue/Purple/Red shells
void generateStarter5Packs(PlayerProfile& prof, uint32_t seed);

// Auto-pick a strong balanced 12-card deck from the player's 50-card collection
void autoBuildSmartDeck(PlayerProfile& prof);

// Compact NTAG215 NDEF JSON codec (MIME: application/vnd.pulse.player+json)
// Total NDEF footprint: ~175-195 bytes (well inside NTAG215's 504-byte user memory!)
int encodePlayerNdefJson(const PlayerProfile& prof, char* out, size_t out_cap);
bool decodePlayerNdefJson(const char* json, size_t len, PlayerProfile& out);
