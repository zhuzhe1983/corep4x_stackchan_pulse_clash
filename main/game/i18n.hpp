#pragma once

#include <cstdint>

enum class Lang : uint8_t {
    ZH = 0, // 简体中文
    EN = 1, // English
    JA = 2, // 日本語
};

constexpr int kLangCount = 3;

namespace i18n {

inline Lang& langStorage() {
    static Lang g_lang = Lang::ZH;
    return g_lang;
}

inline Lang current() {
    return langStorage();
}

inline void set(Lang l) {
    uint8_t v = static_cast<uint8_t>(l);
    langStorage() = (v < kLangCount) ? l : Lang::ZH;
}

inline void cycleNext() {
    uint8_t next = (static_cast<uint8_t>(current()) + 1u) % kLangCount;
    set(static_cast<Lang>(next));
}

inline const char* codeShort(Lang l = current()) {
    switch (l) {
        case Lang::ZH: return "中文";
        case Lang::EN: return "EN";
        case Lang::JA: return "日本語";
    }
    return "中文";
}

// Primary inline translation helper — zero heap allocation, auto-scanned by gen_assets.py!
inline const char* tr(const char* zh, const char* en, const char* ja) {
    switch (current()) {
        case Lang::EN: return en ? en : zh;
        case Lang::JA: return ja ? ja : zh;
        case Lang::ZH:
        default:       return zh;
    }
}

struct TrText {
    const char* zh;
    const char* en;
    const char* ja;

    const char* get() const { return tr(zh, en, ja); }
};

} // namespace i18n

using i18n::tr;
