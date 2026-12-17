#include "player_profile.hpp"
#include "card_db.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {

uint32_t nextRng(uint32_t& s) {
    if (s == 0) s = 0x57AC4C4Au;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

CardShell rollShell(uint32_t& rng, bool guarantee_blue_plus, bool guarantee_epic_plus) {
    uint32_t r = nextRng(rng) % 100u;
    if (guarantee_epic_plus) {
        return (r < 28u) ? CardShell::RED : CardShell::PURPLE;
    }
    if (guarantee_blue_plus) {
        if (r < 12u) return CardShell::RED;
        if (r < 38u) return CardShell::PURPLE;
        return CardShell::BLUE;
    }
    if (r < 6u)  return CardShell::RED;    // 6%  红壳 (限定)
    if (r < 20u) return CardShell::PURPLE; // 14% 紫壳 (史诗)
    if (r < 48u) return CardShell::BLUE;   // 28% 蓝壳 (精良)
    return CardShell::GREEN;               // 52% 绿壳 (标准)
}

static const char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

int b64Encode(const uint8_t* in, size_t len, char* out, size_t out_cap) {
    size_t j = 0;
    for (size_t i = 0; i < len; i += 3) {
        uint32_t v = static_cast<uint32_t>(in[i]) << 16;
        if (i + 1 < len) v |= static_cast<uint32_t>(in[i + 1]) << 8;
        if (i + 2 < len) v |= static_cast<uint32_t>(in[i + 2]);
        if (j + 4 >= out_cap) return -1;
        out[j++] = kB64[(v >> 18) & 0x3F];
        out[j++] = kB64[(v >> 12) & 0x3F];
        out[j++] = (i + 1 < len) ? kB64[(v >> 6) & 0x3F] : '=';
        out[j++] = (i + 2 < len) ? kB64[v & 0x3F] : '=';
    }
    if (j < out_cap) out[j] = '\0';
    return static_cast<int>(j);
}

int b64Val(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

int b64Decode(const char* in, size_t in_len, uint8_t* out, size_t out_cap) {
    size_t j = 0;
    int buf[4];
    int n = 0;
    for (size_t i = 0; i < in_len; ++i) {
        if (in[i] == '=') break;
        int v = b64Val(in[i]);
        if (v < 0) continue;
        buf[n++] = v;
        if (n == 4) {
            if (j + 3 > out_cap) return -1;
            out[j++] = static_cast<uint8_t>((buf[0] << 2) | (buf[1] >> 4));
            out[j++] = static_cast<uint8_t>(((buf[1] & 0x0F) << 4) | (buf[2] >> 2));
            out[j++] = static_cast<uint8_t>(((buf[2] & 0x03) << 6) | buf[3]);
            n = 0;
        }
    }
    if (n >= 2 && j < out_cap) {
        out[j++] = static_cast<uint8_t>((buf[0] << 2) | (buf[1] >> 4));
    }
    if (n >= 3 && j < out_cap) {
        out[j++] = static_cast<uint8_t>(((buf[1] & 0x0F) << 4) | (buf[2] >> 2));
    }
    return static_cast<int>(j);
}

bool extractJsonStr(const char* json, size_t len, const char* key, char* out, size_t out_cap) {
    char pat[16];
    int plen = snprintf(pat, sizeof(pat), "\"%s\":\"", key);
    if (plen <= 0) return false;
    const char* end = json + len;
    const char* p = json;
    while (p + plen < end) {
        if (memcmp(p, pat, static_cast<size_t>(plen)) == 0) {
            p += plen;
            size_t j = 0;
            while (p < end && *p != '"' && j + 1 < out_cap) {
                if (*p == '\\' && p + 1 < end) ++p;
                out[j++] = *p++;
            }
            out[j] = '\0';
            return true;
        }
        ++p;
    }
    return false;
}

int extractJsonInt(const char* json, size_t len, const char* key, int fallback) {
    char pat[16];
    int plen = snprintf(pat, sizeof(pat), "\"%s\":", key);
    if (plen <= 0) return fallback;
    const char* end = json + len;
    const char* p = json;
    while (p + plen < end) {
        if (memcmp(p, pat, static_cast<size_t>(plen)) == 0) {
            p += plen;
            int val = 0;
            bool any = false;
            while (p < end && *p >= '0' && *p <= '9') {
                val = val * 10 + (*p - '0');
                any = true;
                ++p;
            }
            return any ? val : fallback;
        }
        ++p;
    }
    return fallback;
}

} // namespace

void generateStarter5Packs(PlayerProfile& prof, uint32_t seed) {
    uint32_t rng = seed ? seed : 0x57AC1234u;
    prof.collection_count = kCollectionSize;
    prof.deck_count = 0;

    // Pool indices matching kCardDb (0..17 mains, 18..27 spells, 28..30 attachments)
    static const uint8_t kLowMains[]  = { 0, 1, 2, 3, 4, 5, 6, 7 };
    static const uint8_t kMidMains[]  = { 8, 9, 10, 11, 12, 13, 14 };
    static const uint8_t kHighMains[] = { 15, 16, 17 };
    static const uint8_t kSpells[]    = { 18, 19, 20, 21, 22, 23, 24, 25, 26, 27 };
    static const uint8_t kAttach[]    = { 28, 29, 30 };

    int idx = 0;
    for (int pack = 0; pack < kPacksPerInit; ++pack) {
        // Each 10-card pack: 3 low mains, 2 mid mains, 1 high main, 3 spells, 1 attachment
        uint8_t ids[kCardsPerPack];
        ids[0] = kLowMains[nextRng(rng) % sizeof(kLowMains)];
        ids[1] = kLowMains[nextRng(rng) % sizeof(kLowMains)];
        ids[2] = kLowMains[nextRng(rng) % sizeof(kLowMains)];
        ids[3] = kMidMains[nextRng(rng) % sizeof(kMidMains)];
        ids[4] = kMidMains[nextRng(rng) % sizeof(kMidMains)];
        ids[5] = kHighMains[nextRng(rng) % sizeof(kHighMains)];
        ids[6] = kSpells[nextRng(rng) % sizeof(kSpells)];
        ids[7] = kSpells[nextRng(rng) % sizeof(kSpells)];
        ids[8] = kSpells[nextRng(rng) % sizeof(kSpells)];
        ids[9] = kAttach[nextRng(rng) % sizeof(kAttach)];

        for (int c = 0; c < kCardsPerPack; ++c) {
            bool guar_epic = (pack == 4 && c == 5); // Pack 5 slot 6 guarantees Epic/Red highlight!
            bool guar_rare = (c == 5 || c == 3);    // Every pack guarantees at least 2 Blue+ cards!
            CardShell sh = rollShell(rng, guar_rare, guar_epic);
            prof.collection[idx++] = packCardByte(ids[c], sh);
        }
    }

    // Guarantee at least 1 RED legendary in the 50-card starter gift so opening 5 packs feels awesome!
    bool has_red = false;
    for (int i = 0; i < kCollectionSize; ++i) {
        if (unpackCardShell(prof.collection[i]) == CardShell::RED) { has_red = true; break; }
    }
    if (!has_red) {
        int slot = 45; // Pack 5 high-cost hero card
        prof.collection[slot] = packCardByte(unpackCardId(prof.collection[slot]), CardShell::RED);
    }
}

void autoBuildSmartDeck(PlayerProfile& prof) {
    prof.deck_count = 0;
    bool used[kCollectionSize] = {};

    auto pickBest = [&](auto pred, int want) {
        for (int k = 0; k < want && prof.deck_count < kPlayerDeckSize; ++k) {
            int best_i = -1;
            int best_score = -999;
            for (int i = 0; i < prof.collection_count; ++i) {
                if (used[i]) continue;
                uint8_t cid = unpackCardId(prof.collection[i]);
                CardShell sh = unpackCardShell(prof.collection[i]);
                const auto& c = getCardDef(cid);
                if (!pred(c)) continue;
                // Prefer higher rarity shells and avoid too many duplicates
                int dup = 0;
                for (int d = 0; d < prof.deck_count; ++d) {
                    if (unpackCardId(prof.collection[prof.deck[d]]) == cid) ++dup;
                }
                int sc = static_cast<int>(sh) * 10 - dup * 12;
                if (sc > best_score) {
                    best_score = sc;
                    best_i = i;
                }
            }
            if (best_i >= 0) {
                used[best_i] = true;
                prof.deck[prof.deck_count++] = static_cast<uint8_t>(best_i);
            }
        }
    };

    // Balanced 12-card curve: 4 low mains, 3 mid mains, 1 high main, 3 spells, 1 attachment
    pickBest([](const CardDef& c) { return c.kind == CardKind::MAIN && c.cost <= 2; }, 4);
    pickBest([](const CardDef& c) { return c.kind == CardKind::MAIN && c.cost >= 3 && c.cost <= 4; }, 3);
    pickBest([](const CardDef& c) { return c.kind == CardKind::MAIN && c.cost >= 5; }, 1);
    pickBest([](const CardDef& c) { return c.kind == CardKind::SPELL; }, 3);
    pickBest([](const CardDef& c) { return c.kind == CardKind::ATTACHMENT; }, 1);

    // Fill any remaining slot if needed
    for (int i = 0; i < prof.collection_count && prof.deck_count < kPlayerDeckSize; ++i) {
        if (!used[i]) {
            used[i] = true;
            prof.deck[prof.deck_count++] = static_cast<uint8_t>(i);
        }
    }
}

int encodePlayerNdefJson(const PlayerProfile& prof, char* out, size_t out_cap) {
    char col_b64[80] = {};
    char deck_b64[24] = {};
    if (b64Encode(prof.collection, std::min<size_t>(prof.collection_count, kCollectionSize), col_b64, sizeof(col_b64)) < 0) {
        return -1;
    }
    if (b64Encode(prof.deck, std::min<size_t>(prof.deck_count, kPlayerDeckSize), deck_b64, sizeof(deck_b64)) < 0) {
        return -1;
    }

    char safe_name[36] = {};
    size_t nj = 0;
    for (size_t i = 0; prof.name[i] && nj + 2 < sizeof(safe_name); ++i) {
        char ch = prof.name[i];
        if (ch == '"' || ch == '\\') ch = '_';
        safe_name[nj++] = ch;
    }
    if (nj == 0) {
        snprintf(safe_name, sizeof(safe_name), "PLAYER");
    }

    int n = snprintf(out, out_cap,
                     "{\"g\":\"pcg\",\"v\":2,\"n\":\"%s\",\"c\":\"%s\",\"d\":\"%s\",\"w\":%u,\"l\":%u}",
                     safe_name, col_b64, deck_b64,
                     static_cast<unsigned>(prof.wins),
                     static_cast<unsigned>(prof.losses));
    if (n <= 0 || static_cast<size_t>(n) >= out_cap) return -1;
    return n;
}

bool decodePlayerNdefJson(const char* json, size_t len, PlayerProfile& out) {
    if (!json || len < 20) return false;
    char game_str[8] = {};
    if (!extractJsonStr(json, len, "g", game_str, sizeof(game_str)) || strcmp(game_str, "pcg") != 0) {
        return false;
    }

    PlayerProfile tmp;
    if (!extractJsonStr(json, len, "n", tmp.name, sizeof(tmp.name)) || tmp.name[0] == '\0') {
        snprintf(tmp.name, sizeof(tmp.name), "PLAYER");
    }

    char col_b64[96] = {};
    char deck_b64[32] = {};
    if (!extractJsonStr(json, len, "c", col_b64, sizeof(col_b64))) return false;
    int col_n = b64Decode(col_b64, strlen(col_b64), tmp.collection, kCollectionSize);
    if (col_n < kPlayerDeckSize) return false;
    tmp.collection_count = static_cast<uint8_t>(std::min(col_n, kCollectionSize));

    for (int i = 0; i < tmp.collection_count; ++i) {
        uint8_t cid = unpackCardId(tmp.collection[i]);
        if (cid >= kCardCount) {
            tmp.collection[i] = packCardByte(cid % kCardCount, unpackCardShell(tmp.collection[i]));
        }
    }

    if (extractJsonStr(json, len, "d", deck_b64, sizeof(deck_b64))) {
        int dn = b64Decode(deck_b64, strlen(deck_b64), tmp.deck, kPlayerDeckSize);
        if (dn > 0) {
            tmp.deck_count = static_cast<uint8_t>(std::min(dn, kPlayerDeckSize));
            for (int i = 0; i < tmp.deck_count; ++i) {
                if (tmp.deck[i] >= tmp.collection_count) tmp.deck[i] = static_cast<uint8_t>(i % tmp.collection_count);
            }
        }
    }
    if (tmp.deck_count < kPlayerDeckSize) {
        autoBuildSmartDeck(tmp);
    }

    tmp.wins   = static_cast<uint16_t>(extractJsonInt(json, len, "w", 0));
    tmp.losses = static_cast<uint16_t>(extractJsonInt(json, len, "l", 0));
    tmp.loaded = true;
    out = tmp;
    return true;
}
