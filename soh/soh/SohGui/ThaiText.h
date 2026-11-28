#pragma once

#include <algorithm>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>

#include <libultraship/bridge/consolevariablebridge.h>

// Thai UI translation for the Ship of Harkinian menu.
//
//   T("Autosave")  ->  "เซฟอัตโนมัติ" in Thai mode, "Autosave" in English mode
//
// The table lives in ThaiTable.inc as { "English", "ภาษาไทย" } pairs. The English string is the lookup key, so it
// must match the string in the code exactly. Strings that are not in the table are shown unchanged.
//
// T() hands out a pointer into a small per-string buffer that is rewritten in place when the language is applied
// (ThaiSetEnabled). That is why labels stored in static tables before the settings are loaded still switch language.
// The language is the CVar gSettings.UILanguage (0 = English, 1 = Thai) and is applied when the menu is built, so a
// change needs a restart. Define SOH_UI_ENGLISH to compile the translation out completely.
namespace SohGui {

inline const std::unordered_map<std::string, const char*>& ThaiTable() {
    static const std::unordered_map<std::string, const char*> table = {
#include "ThaiTable.inc"
    };
    return table;
}

struct ThaiSlot {
    char* text;          // what T() returns; rewritten in place
    const char* english; // copy of the key
    const char* thai;    // translation (static storage)
};

inline std::unordered_map<std::string, ThaiSlot*>& ThaiSlots() {
    static std::unordered_map<std::string, ThaiSlot*> slots; // slots are intentionally never freed
    return slots;
}

inline std::mutex& ThaiMutex() {
    static std::mutex m;
    return m;
}

inline bool& ThaiEnabledRef() {
    static bool enabled = false;
    return enabled;
}

inline void ThaiApplySlot(const ThaiSlot* slot) {
    std::strcpy(slot->text, (ThaiEnabledRef() && slot->thai != nullptr) ? slot->thai : slot->english);
}

// Switches every string handed out so far (and later ones) to Thai or English.
inline void ThaiSetEnabled(bool enabled) {
    std::lock_guard<std::mutex> lock(ThaiMutex());
    ThaiEnabledRef() = enabled;
    for (auto& entry : ThaiSlots()) {
        ThaiApplySlot(entry.second);
    }
}

// Reads gSettings.UILanguage. Call once when the menu is built (the CVars are loaded by then).
inline void ThaiInitFromConfig() {
    ThaiSetEnabled(CVarGetInteger("gSettings.UILanguage", 0) == 1);
}

inline const char* T(const char* english) {
#ifdef SOH_UI_ENGLISH
    return english;
#else
    std::lock_guard<std::mutex> lock(ThaiMutex());
    auto& slots = ThaiSlots();
    auto found = slots.find(english);
    if (found != slots.end()) {
        return found->second->text;
    }
    const auto& table = ThaiTable();
    auto translation = table.find(english);
    if (translation == table.end()) {
        return english; // not translated
    }
    const size_t englishLength = std::strlen(english);
    const size_t capacity = std::max(englishLength, std::strlen(translation->second)) + 1;
    char* englishCopy = new char[englishLength + 1];
    std::strcpy(englishCopy, english);
    auto* slot = new ThaiSlot{ new char[capacity], englishCopy, translation->second };
    ThaiApplySlot(slot);
    slots.emplace(english, slot);
    return slot->text;
#endif
}

} // namespace SohGui
