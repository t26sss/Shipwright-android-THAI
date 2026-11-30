#include <ship/window/Window.h>
#include <algorithm>
#include <unordered_map>
#include <vector>
#include <string>

#include "MessageViewer.h"
#include "soh/SohGui/UIWidgets.hpp"
#include "soh/SohGui/SohGui.hpp"
#include "soh/SohGui/SohMenu.h"
#include "../custom-message/CustomMessageManager.h"
#include "soh/util.h"

extern "C" {
#include <textures/message_static/message_static.h>
#include "functions.h"
#include "macros.h"
#include "message_data_static.h"
}

extern "C" u8 sMessageHasSetSfx;

using namespace UIWidgets;

void MessageViewer::InitElement() {
    CustomMessageManager::Instance->AddCustomMessageTable(TABLE_ID);
    mTableIdBuf = static_cast<char*>(calloc(MAX_STRING_SIZE, sizeof(char)));
    mTextIdBuf = static_cast<char*>(calloc(MAX_STRING_SIZE, sizeof(char)));
    mCustomMessageBuf = static_cast<char*>(calloc(MAX_STRING_SIZE, sizeof(char)));
}

MessageViewer::~MessageViewer() {
    free(mTableIdBuf);
    free(mTextIdBuf);
    free(mCustomMessageBuf);
}

void MessageViewer::DrawElement() {
    ImGui::BeginDisabled(CVarGetInteger(CVAR_SETTING("DisableChanges"), 0));
    ImGui::Text("Table ID");
    ImGui::SameLine();
    PushStyleInput(THEME_COLOR);
    ImGui::InputText("##TableID", mTableIdBuf, MAX_STRING_SIZE, ImGuiInputTextFlags_CallbackCharFilter,
                     UIWidgets::TextFilters::FilterAlphaNum);
    UIWidgets::InsertHelpHoverText("Leave blank for vanilla table");
    ImGui::Text("Text ID");
    ImGui::SameLine();
    switch (mTextIdBase) {
        case DECIMAL:
            ImGui::InputText("##TextID", mTextIdBuf, MAX_STRING_SIZE, ImGuiInputTextFlags_CharsDecimal);
            UIWidgets::InsertHelpHoverText("Decimal Text ID of the message to load. Decimal digits only (0-9).");
            break;
        case HEXADECIMAL:
        default:
            ImGui::InputText("##TextID", mTextIdBuf, MAX_STRING_SIZE, ImGuiInputTextFlags_CharsHexadecimal);
            UIWidgets::InsertHelpHoverText(
                "Hexadecimal Text ID of the message to load. Hexadecimal digits only (0-9/A-F).");
            break;
    }
    PopStyleInput();
    PushStyleCheckbox(THEME_COLOR);
    if (ImGui::RadioButton("Hexadecimal", &mTextIdBase, HEXADECIMAL)) {
        memset(mTextIdBuf, 0, sizeof(char) * MAX_STRING_SIZE);
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("Decimal", &mTextIdBase, DECIMAL)) {
        memset(mTextIdBuf, 0, sizeof(char) * MAX_STRING_SIZE);
    }
    PopStyleCheckbox();
    SohGui::SohMenu::UpdateLanguageMap(SohGui::languages);
    UIWidgets::Combobox("Language", &mLanguage, SohGui::languages,
                        UIWidgets::ComboboxOptions()
                            .Color(THEME_COLOR)
                            .DefaultIndex(0)
                            .Tooltip("Which language to load from the selected text ID"));
    PushStyleButton(THEME_COLOR);
    if (ImGui::Button("Display Message##ExistingMessage")) {
        mDisplayExistingMessageClicked = true;
    }
    ImGui::Text("Custom Message");
    UIWidgets::InsertHelpHoverText("Enter a string using Custom Message Syntax to preview it in-game. "
                                   "Any newline (\\n) characters inserted by the Enter key will be stripped "
                                   "from the output.");
    PushStyleInput(THEME_COLOR);
    ImGui::InputTextMultiline("##CustomMessage", mCustomMessageBuf, MAX_STRING_SIZE);
    PopStyleInput();
    if (ImGui::Button("Display Message##CustomMessage")) {
        mDisplayCustomMessageClicked = true;
    }
    PopStyleButton();
    ImGui::EndDisabled();
}

void MessageViewer::UpdateElement() {
    if (mDisplayExistingMessageClicked) {
        mTableId = std::string(mTableIdBuf);
        switch (mTextIdBase) {
            case DECIMAL:
                mTextId = std::stoi(std::string(mTextIdBuf), nullptr, 10);
                break;
            case HEXADECIMAL:
            default:
                mTextId = std::stoi(std::string(mTextIdBuf), nullptr, 16);
                break;
        }
        DisplayExistingMessage();
        mDisplayExistingMessageClicked = false;
    }
    if (mDisplayCustomMessageClicked) {
        mCustomMessageString = std::string(mCustomMessageBuf);
        std::erase(mCustomMessageString, '\n');
        DisplayCustomMessage();
        mDisplayCustomMessageClicked = false;
    }
}

void MessageViewer::DisplayExistingMessage() const {
    MessageDebug_StartTextBox(mTableId.c_str(), mTextId, mLanguage);
}

void MessageViewer::DisplayCustomMessage() const {
    MessageDebug_DisplayCustomMessage(mCustomMessageString.c_str());
}

extern "C" MessageTableEntry* sNesMessageEntryTablePtr;
extern "C" MessageTableEntry* sGerMessageEntryTablePtr;
extern "C" MessageTableEntry* sFraMessageEntryTablePtr;
extern "C" MessageTableEntry* sJpnMessageEntryTablePtr;
extern "C" MessageTableEntry* sStaffMessageEntryTablePtr;

extern "C" MessageTableEntry* sThaMessageEntryTablePtr;
extern "C" uint8_t gThaiMode;

// THAI: converts UTF-8 Thai text typed in the Custom Message box into message codes of the Thai language
// (the JPN text engine uses 16-bit codes). Returns the length in bytes.
static const std::unordered_map<uint32_t, uint16_t> sThaiCharCodes = {
    { 0x0E01, 0x8D5B }, { 0x0E02, 0x8DE8 }, { 0x0E03, 0x8EC0 }, { 0x0E04, 0x8D6A }, { 0x0E05, 0x8EC1 },
    { 0x0E06, 0x8EBE }, { 0x0E07, 0x8B41 }, { 0x0E08, 0x8C61 }, { 0x0E09, 0x8E8B }, { 0x0E0A, 0x8F60 },
    { 0x0E0B, 0x8F6E }, { 0x0E0C, 0x9046 }, { 0x0E0D, 0x9040 }, { 0x0E0E, 0x8E8E }, { 0x0E0F, 0x8E8F },
    { 0x0E10, 0x8C48 }, { 0x0E11, 0x8F95 }, { 0x0E12, 0x9140 }, { 0x0E13, 0x9141 }, { 0x0E14, 0x8E44 },
    { 0x0E15, 0x8E57 }, { 0x0E16, 0x8D7C }, { 0x0E17, 0x8E91 }, { 0x0E18, 0x8D46 }, { 0x0E19, 0x8F43 },
    { 0x0E1A, 0x8E68 }, { 0x0E1B, 0x8E76 }, { 0x0E1C, 0x8DC9 }, { 0x0E1D, 0x8DD2 }, { 0x0E1E, 0x8F7D },
    { 0x0E1F, 0x8F8D }, { 0x0E20, 0x8EA5 }, { 0x0E21, 0x8DD7 }, { 0x0E22, 0x8D88 }, { 0x0E23, 0x8C4A },
    { 0x0E24, 0x8D97 }, { 0x0E25, 0x8D98 }, { 0x0E26, 0x8EC2 }, { 0x0E27, 0x8B4A }, { 0x0E28, 0x8E85 },
    { 0x0E29, 0x8F5B }, { 0x0E2A, 0x8DAE }, { 0x0E2B, 0x8EA8 }, { 0x0E2C, 0x9047 }, { 0x0E2D, 0x8C6F },
    { 0x0E2E, 0x8C82 }, { 0x0E2F, 0x8DF0 }, { 0x0E30, 0x8B46 }, { 0x0E32, 0x8B52 }, { 0x0E40, 0x8A42 },
    { 0x0E41, 0x8DC7 }, { 0x0E42, 0x8C45 }, { 0x0E43, 0x8C46 }, { 0x0E44, 0x8C47 }, { 0x0E46, 0x8D53 },
    // above/below vowels and tone marks (overlay glyphs, they do not advance the cursor)
    { 0x0E34, 0x9640 }, { 0x0E35, 0x9641 }, { 0x0E36, 0x9642 }, { 0x0E37, 0x9643 }, { 0x0E38, 0x9644 },
    { 0x0E39, 0x9645 }, { 0x0E31, 0x9646 }, { 0x0E47, 0x9647 }, { 0x0E48, 0x9648 }, { 0x0E49, 0x9649 },
    { 0x0E4A, 0x964A }, { 0x0E4B, 0x964B }, { 0x0E4C, 0x964C }, { 0x0E4D, 0x964D },
    // punctuation
    { ' ', 0x8140 }, { '!', 0x8840 }, { '\'', 0x8842 }, { ',', 0x8940 }, { '.', 0x8941 }, { ':', 0x8942 },
    { '(', 0x8A40 }, { ')', 0x8A41 }, { '-', 0x8DC8 }, { '"', 0x8B40 }, { '?', 0x8148 },
};

// THAI: consonant+vowel/tone combinations that the font has as ready-made glyphs (the dialogue uses these)
static const std::unordered_map<std::u16string, uint16_t> sThaiComposite = {
    { u"\u0E01\u0E31\u0E49", 0x8D5D }, { u"\u0E01\u0E35\u0E48", 0x8D61 }, { u"\u0E02\u0E31\u0E49", 0x8EB6 },
    { u"\u0E02\u0E35\u0E48", 0x8EB8 }, { u"\u0E02\u0E36\u0E49", 0x8EBA }, { u"\u0E02\u0E38\u0E48", 0x8DEB },
    { u"\u0E02\u0E39\u0E48", 0x8DEC }, { u"\u0E04\u0E31\u0E48", 0x8D6C }, { u"\u0E04\u0E38\u0E49", 0x8D72 },
    { u"\u0E04\u0E39\u0E48", 0x8D74 }, { u"\u0E07\u0E31\u0E49", 0x8D41 }, { u"\u0E08\u0E34\u0E49", 0x8C63 },
    { u"\u0E08\u0E34\u0E4B", 0x8C64 }, { u"\u0E08\u0E39\u0E48", 0x8C69 }, { u"\u0E09\u0E35\u0E48", 0x8E4C },
    { u"\u0E09\u0E37\u0E49", 0x8E4F }, { u"\u0E0A\u0E31\u0E48", 0x9441 }, { u"\u0E0A\u0E31\u0E49", 0x8F62 },
    { u"\u0E0A\u0E35\u0E48", 0x9442 }, { u"\u0E0A\u0E37\u0E48", 0x8F66 }, { u"\u0E0B\u0E34\u0E48", 0x8F64 },
    { u"\u0E0B\u0E35\u0E48", 0x8F71 }, { u"\u0E0B\u0E36\u0E48", 0x8F73 }, { u"\u0E14\u0E31\u0E48", 0x8E46 },
    { u"\u0E15\u0E31\u0E49", 0x8E59 }, { u"\u0E15\u0E31\u0E4B", 0x8E5A }, { u"\u0E15\u0E35\u0E49", 0x8E5E },
    { u"\u0E16\u0E31\u0E48", 0x8D7E }, { u"\u0E17\u0E31\u0E48", 0x8E93 }, { u"\u0E17\u0E31\u0E49", 0x8E94 },
    { u"\u0E17\u0E34\u0E49", 0x8E96 }, { u"\u0E17\u0E35\u0E48", 0x8E98 }, { u"\u0E17\u0E38\u0E48", 0x8E9C },
    { u"\u0E18\u0E38\u0E4C", 0x8D4B }, { u"\u0E19\u0E31\u0E48", 0x8F45 }, { u"\u0E19\u0E31\u0E49", 0x8F46 },
    { u"\u0E19\u0E35\u0E49", 0x8F4C }, { u"\u0E19\u0E36\u0E48", 0x8F4E }, { u"\u0E19\u0E38\u0E48", 0x8F53 },
    { u"\u0E1A\u0E34\u0E4A", 0x8E6B }, { u"\u0E1A\u0E35\u0E48", 0x8F41 }, { u"\u0E1A\u0E35\u0E49", 0x8E6D },
    { u"\u0E1B\u0E31\u0E48", 0x8E79 }, { u"\u0E1B\u0E31\u0E4A", 0x8E7B }, { u"\u0E1B\u0E38\u0E48", 0x8E7E },
    { u"\u0E1C\u0E39\u0E49", 0x8DCF }, { u"\u0E1D\u0E31\u0E48", 0x8DD4 }, { u"\u0E1E\u0E35\u0E48", 0x8F83 },
    { u"\u0E1E\u0E36\u0E48", 0x8F84 }, { u"\u0E1E\u0E37\u0E48", 0x8F86 }, { u"\u0E1E\u0E37\u0E49", 0x8F87 },
    { u"\u0E1E\u0E38\u0E48", 0x8F89 }, { u"\u0E1F\u0E37\u0E49", 0x8F91 }, { u"\u0E21\u0E31\u0E48", 0x8DD9 },
    { u"\u0E21\u0E38\u0E48", 0x8DE2 }, { u"\u0E21\u0E39\u0E48", 0x8DE4 }, { u"\u0E22\u0E35\u0E48", 0x8D8C },
    { u"\u0E22\u0E38\u0E48", 0x8D91 }, { u"\u0E22\u0E39\u0E48", 0x8D92 }, { u"\u0E23\u0E31\u0E39", 0x8B4F },
    { u"\u0E23\u0E31\u0E49", 0x8D4F }, { u"\u0E23\u0E35\u0E48", 0x8C4E }, { u"\u0E23\u0E35\u0E4A", 0x8E40 },
    { u"\u0E23\u0E36\u0E48", 0x8D51 }, { u"\u0E23\u0E37\u0E48", 0x8D52 }, { u"\u0E23\u0E38\u0E48", 0x8C52 },
    { u"\u0E23\u0E39\u0E48", 0x8C54 }, { u"\u0E23\u0E39\u0E49", 0x8C55 }, { u"\u0E25\u0E31\u0E48", 0x8D9A },
    { u"\u0E25\u0E34\u0E49", 0x8D9D }, { u"\u0E25\u0E35\u0E48", 0x8D9F }, { u"\u0E25\u0E35\u0E49", 0x8DA0 },
    { u"\u0E25\u0E37\u0E48", 0x8DA3 }, { u"\u0E25\u0E38\u0E48", 0x8DA5 }, { u"\u0E27\u0E38\u0E48", 0x8B4D },
    { u"\u0E2A\u0E31\u0E48", 0x8DB0 }, { u"\u0E2A\u0E34\u0E49", 0x8DB3 }, { u"\u0E2A\u0E35\u0E48", 0x8DB5 },
    { u"\u0E2A\u0E37\u0E48", 0x8DB8 }, { u"\u0E2A\u0E37\u0E49", 0x8DB9 }, { u"\u0E2A\u0E38\u0E49", 0x8DA6 },
    { u"\u0E2A\u0E39\u0E48", 0x8DBC }, { u"\u0E2A\u0E39\u0E49", 0x8DBD }, { u"\u0E2B\u0E35\u0E48", 0x8EAC },
    { u"\u0E2B\u0E38\u0E48", 0x8EB0 }, { u"\u0E2D\u0E31\u0E49", 0x8C71 }, { u"\u0E2D\u0E37\u0E48", 0x8C76 },
    { u"\u0E2D\u0E38\u0E48", 0x8C78 }, { u"\u0E2D\u0E38\u0E49", 0x8C79 }, { u"\u0E2D\u0E39\u0E49", 0x8C7B },
    { u"\u0E01\u0E31", 0x8D5C }, { u"\u0E01\u0E34", 0x8D5E }, { u"\u0E01\u0E35", 0x8D60 },
    { u"\u0E01\u0E37", 0x8D63 }, { u"\u0E01\u0E38", 0x9440 }, { u"\u0E01\u0E39", 0x8D64 },
    { u"\u0E01\u0E47", 0x8D65 }, { u"\u0E01\u0E48", 0x8D66 }, { u"\u0E01\u0E49", 0x8D67 },
    { u"\u0E01\u0E4C", 0x8D68 }, { u"\u0E02\u0E31", 0x8EB5 }, { u"\u0E02\u0E34", 0x8DE9 },
    { u"\u0E02\u0E35", 0x8EB7 }, { u"\u0E02\u0E37", 0x8EBB }, { u"\u0E02\u0E38", 0x8DEA },
    { u"\u0E02\u0E47", 0x8EBC }, { u"\u0E02\u0E48", 0x8DED }, { u"\u0E02\u0E49", 0x8EBD },
    { u"\u0E02\u0E4C", 0x8DEE }, { u"\u0E02\u0E4D", 0x8DEF }, { u"\u0E04\u0E31", 0x8D6B },
    { u"\u0E04\u0E34", 0x8D6D }, { u"\u0E04\u0E35", 0x8D6E }, { u"\u0E04\u0E36", 0x8D6F },
    { u"\u0E04\u0E37", 0x8D70 }, { u"\u0E04\u0E38", 0x8D71 }, { u"\u0E04\u0E39", 0x8D73 },
    { u"\u0E04\u0E48", 0x8D75 }, { u"\u0E04\u0E49", 0x8D76 }, { u"\u0E04\u0E4C", 0x8D77 },
    { u"\u0E06\u0E48", 0x8EBF }, { u"\u0E07\u0E31", 0x8D40 }, { u"\u0E07\u0E34", 0x8C42 },
    { u"\u0E07\u0E37", 0x8C44 }, { u"\u0E07\u0E38", 0x8B42 }, { u"\u0E07\u0E48", 0x8B43 },
    { u"\u0E07\u0E49", 0x8B44 }, { u"\u0E07\u0E4D", 0x8B45 }, { u"\u0E08\u0E31", 0x8D79 },
    { u"\u0E08\u0E34", 0x8C62 }, { u"\u0E08\u0E35", 0x8C65 }, { u"\u0E08\u0E36", 0x8D7A },
    { u"\u0E08\u0E37", 0x8C66 }, { u"\u0E08\u0E38", 0x8C67 }, { u"\u0E08\u0E39", 0x8C68 },
    { u"\u0E08\u0E47", 0x8C6A }, { u"\u0E08\u0E48", 0x8C6B }, { u"\u0E08\u0E49", 0x8C6C },
    { u"\u0E08\u0E4A", 0x8D7B }, { u"\u0E08\u0E4D", 0x8C6E }, { u"\u0E09\u0E31", 0x8E8C },
    { u"\u0E09\u0E35", 0x8E8D }, { u"\u0E0A\u0E31", 0x8F61 }, { u"\u0E0A\u0E34", 0x8F63 },
    { u"\u0E0A\u0E35", 0x8F65 }, { u"\u0E0A\u0E38", 0x8F68 }, { u"\u0E0A\u0E39", 0x8F69 },
    { u"\u0E0A\u0E47", 0x8F6A }, { u"\u0E0A\u0E48", 0x8F6B }, { u"\u0E0A\u0E49", 0x8F6C },
    { u"\u0E0A\u0E4C", 0x8F6D }, { u"\u0E0B\u0E31", 0x8F6F }, { u"\u0E0B\u0E34", 0x8F70 },
    { u"\u0E0B\u0E36", 0x8F72 }, { u"\u0E0B\u0E38", 0x8F77 }, { u"\u0E0B\u0E39", 0x8F78 },
    { u"\u0E0B\u0E47", 0x8F79 }, { u"\u0E0B\u0E48", 0x8F7A }, { u"\u0E0B\u0E49", 0x8F7B },
    { u"\u0E0D\u0E34", 0x9041 }, { u"\u0E0D\u0E48", 0x9043 }, { u"\u0E0D\u0E49", 0x9044 },
    { u"\u0E0D\u0E4C", 0x9045 }, { u"\u0E0F\u0E34", 0x8E90 }, { u"\u0E10\u0E35", 0x8C49 },
    { u"\u0E13\u0E35", 0x9142 }, { u"\u0E13\u0E4C", 0x9143 }, { u"\u0E14\u0E31", 0x8E45 },
    { u"\u0E14\u0E34", 0x8E47 }, { u"\u0E14\u0E35", 0x8E4A }, { u"\u0E14\u0E36", 0x8E4D },
    { u"\u0E14\u0E38", 0x8E50 }, { u"\u0E14\u0E39", 0x8E51 }, { u"\u0E14\u0E47", 0x8E52 },
    { u"\u0E14\u0E48", 0x8E53 }, { u"\u0E14\u0E49", 0x8E54 }, { u"\u0E14\u0E4C", 0x8E55 },
    { u"\u0E15\u0E31", 0x8E58 }, { u"\u0E15\u0E34", 0x8E5B }, { u"\u0E15\u0E35", 0x8E5D },
    { u"\u0E15\u0E37", 0x8E5F }, { u"\u0E15\u0E38", 0x8E60 }, { u"\u0E15\u0E39", 0x8E61 },
    { u"\u0E15\u0E47", 0x8E62 }, { u"\u0E15\u0E48", 0x8E63 }, { u"\u0E15\u0E49", 0x8E65 },
    { u"\u0E15\u0E4C", 0x8E66 }, { u"\u0E16\u0E31", 0x8D7D }, { u"\u0E16\u0E34", 0x8D80 },
    { u"\u0E16\u0E36", 0x8D82 }, { u"\u0E16\u0E37", 0x8D83 }, { u"\u0E16\u0E38", 0x8D84 },
    { u"\u0E16\u0E39", 0x8D85 }, { u"\u0E16\u0E49", 0x8D86 }, { u"\u0E17\u0E31", 0x8E92 },
    { u"\u0E17\u0E34", 0x8E95 }, { u"\u0E17\u0E35", 0x8E97 }, { u"\u0E17\u0E36", 0x8E99 },
    { u"\u0E17\u0E37", 0x8E9A }, { u"\u0E17\u0E38", 0x8E9B }, { u"\u0E17\u0E39", 0x8E9D },
    { u"\u0E17\u0E48", 0x8E9F }, { u"\u0E17\u0E49", 0x8EA0 }, { u"\u0E17\u0E4C", 0x8EA1 },
    { u"\u0E18\u0E34", 0x8D47 }, { u"\u0E18\u0E35", 0x8D49 }, { u"\u0E18\u0E38", 0x8D4A },
    { u"\u0E18\u0E48", 0x8D4C }, { u"\u0E18\u0E4C", 0x8D4D }, { u"\u0E19\u0E31", 0x8F44 },
    { u"\u0E19\u0E34", 0x8F47 }, { u"\u0E19\u0E35", 0x8F4A }, { u"\u0E19\u0E36", 0x8F4D },
    { u"\u0E19\u0E37", 0x8F4F }, { u"\u0E19\u0E38", 0x8F52 }, { u"\u0E19\u0E39", 0x8F54 },
    { u"\u0E19\u0E47", 0x8F55 }, { u"\u0E19\u0E48", 0x8F56 }, { u"\u0E19\u0E49", 0x8F57 },
    { u"\u0E19\u0E4C", 0x8F59 }, { u"\u0E19\u0E4D", 0x8F5A }, { u"\u0E1A\u0E31", 0x8E69 },
    { u"\u0E1A\u0E34", 0x8E6A }, { u"\u0E1A\u0E35", 0x8E6C }, { u"\u0E1A\u0E37", 0x8E6E },
    { u"\u0E1A\u0E38", 0x8E6F }, { u"\u0E1A\u0E39", 0x8E70 }, { u"\u0E1A\u0E47", 0x8E71 },
    { u"\u0E1A\u0E48", 0x8E72 }, { u"\u0E1A\u0E49", 0x8E73 }, { u"\u0E1A\u0E4C", 0x8E74 },
    { u"\u0E1B\u0E31", 0x8E77 }, { u"\u0E1B\u0E34", 0x8E7A }, { u"\u0E1B\u0E35", 0x8E7C },
    { u"\u0E1B\u0E47", 0x8E80 }, { u"\u0E1B\u0E48", 0x8E81 }, { u"\u0E1B\u0E49", 0x8E82 },
    { u"\u0E1B\u0E4B", 0x8E84 }, { u"\u0E1C\u0E31", 0x8DCA }, { u"\u0E1C\u0E34", 0x8DCB },
    { u"\u0E1C\u0E35", 0x8DCC }, { u"\u0E1C\u0E37", 0x8DCD }, { u"\u0E1C\u0E48", 0x8DD0 },
    { u"\u0E1C\u0E49", 0x8DD1 }, { u"\u0E1D\u0E31", 0x8DD3 }, { u"\u0E1D\u0E35", 0x8EA3 },
    { u"\u0E1D\u0E36", 0x8EA4 }, { u"\u0E1D\u0E48", 0x8DD5 }, { u"\u0E1D\u0E49", 0x8DD6 },
    { u"\u0E1E\u0E31", 0x8F7E }, { u"\u0E1E\u0E34", 0x8F80 }, { u"\u0E1E\u0E35", 0x8F82 },
    { u"\u0E1E\u0E37", 0x8F85 }, { u"\u0E1E\u0E38", 0x8F88 }, { u"\u0E1E\u0E39", 0x8F8A },
    { u"\u0E1E\u0E48", 0x8F8B }, { u"\u0E1E\u0E49", 0x8F8C }, { u"\u0E1F\u0E31", 0x8F8E },
    { u"\u0E1F\u0E34", 0x8F8F }, { u"\u0E1F\u0E38", 0x8F92 }, { u"\u0E1F\u0E49", 0x8F93 },
    { u"\u0E20\u0E31", 0x8EA6 }, { u"\u0E20\u0E39", 0x8EA7 }, { u"\u0E21\u0E31", 0x8DD8 },
    { u"\u0E21\u0E34", 0x8DDB }, { u"\u0E21\u0E35", 0x8DDD }, { u"\u0E21\u0E36", 0x8DDE },
    { u"\u0E21\u0E37", 0x8DDF }, { u"\u0E21\u0E38", 0x8DE1 }, { u"\u0E21\u0E39", 0x8DE3 },
    { u"\u0E21\u0E47", 0x8DE5 }, { u"\u0E21\u0E48", 0x8DE6 }, { u"\u0E21\u0E49", 0x8DE7 },
    { u"\u0E22\u0E31", 0x8D89 }, { u"\u0E22\u0E34", 0x8D8A }, { u"\u0E22\u0E37", 0x8D8D },
    { u"\u0E22\u0E38", 0x8D90 }, { u"\u0E22\u0E39", 0x8DC5 }, { u"\u0E22\u0E47", 0x8D93 },
    { u"\u0E22\u0E48", 0x8D94 }, { u"\u0E22\u0E49", 0x8D95 }, { u"\u0E22\u0E4C", 0x8D96 },
    { u"\u0E23\u0E31", 0x8D4E }, { u"\u0E23\u0E34", 0x8C4B }, { u"\u0E23\u0E35", 0x8C4D },
    { u"\u0E23\u0E36", 0x8D50 }, { u"\u0E23\u0E37", 0x8C4F }, { u"\u0E23\u0E38", 0x8C51 },
    { u"\u0E23\u0E39", 0x8C53 }, { u"\u0E23\u0E47", 0x8C56 }, { u"\u0E23\u0E48", 0x8C57 },
    { u"\u0E23\u0E49", 0x8C59 }, { u"\u0E23\u0E4C", 0x8C5A }, { u"\u0E25\u0E31", 0x8D99 },
    { u"\u0E25\u0E34", 0x8D9B }, { u"\u0E25\u0E35", 0x8D9E }, { u"\u0E25\u0E36", 0x8DA1 },
    { u"\u0E25\u0E37", 0x8DA2 }, { u"\u0E25\u0E38", 0x8DA4 }, { u"\u0E25\u0E39", 0x8DA7 },
    { u"\u0E25\u0E47", 0x8DA8 }, { u"\u0E25\u0E48", 0x8DA9 }, { u"\u0E25\u0E49", 0x8DAA },
    { u"\u0E25\u0E4C", 0x8DAC }, { u"\u0E27\u0E31", 0x8B4B }, { u"\u0E27\u0E34", 0x8C5C },
    { u"\u0E27\u0E35", 0x8C5E }, { u"\u0E27\u0E38", 0x8B4C }, { u"\u0E27\u0E39", 0x8B4E },
    { u"\u0E27\u0E48", 0x8B50 }, { u"\u0E27\u0E49", 0x8B51 }, { u"\u0E27\u0E4C", 0x8C5F },
    { u"\u0E28\u0E31", 0x8E86 }, { u"\u0E28\u0E34", 0x8E87 }, { u"\u0E28\u0E36", 0x8E88 },
    { u"\u0E28\u0E39", 0x8E89 }, { u"\u0E28\u0E4C", 0x8E8A }, { u"\u0E29\u0E31", 0x8F5C },
    { u"\u0E29\u0E4C", 0x8F5D }, { u"\u0E2A\u0E31", 0x8DAF }, { u"\u0E2A\u0E34", 0x8DB1 },
    { u"\u0E2A\u0E35", 0x8DB4 }, { u"\u0E2A\u0E36", 0x8DB6 }, { u"\u0E2A\u0E37", 0x8DB7 },
    { u"\u0E2A\u0E38", 0x8DBA }, { u"\u0E2A\u0E39", 0x8DBB }, { u"\u0E2A\u0E48", 0x8DBE },
    { u"\u0E2A\u0E49", 0x8DBF }, { u"\u0E2A\u0E4C", 0x8DC0 }, { u"\u0E2A\u0E4D", 0x8DC1 },
    { u"\u0E2B\u0E31", 0x8EA9 }, { u"\u0E2B\u0E34", 0x8EAA }, { u"\u0E2B\u0E35", 0x8EAB },
    { u"\u0E2B\u0E36", 0x8EAD }, { u"\u0E2B\u0E37", 0x8EAE }, { u"\u0E2B\u0E38", 0x8EAF },
    { u"\u0E2B\u0E39", 0x8EB1 }, { u"\u0E2B\u0E47", 0x8EB2 }, { u"\u0E2B\u0E48", 0x8EB3 },
    { u"\u0E2B\u0E49", 0x8EB4 }, { u"\u0E2B\u0E4C", 0x8F5E }, { u"\u0E2D\u0E31", 0x8C70 },
    { u"\u0E2D\u0E34", 0x8C72 }, { u"\u0E2D\u0E35", 0x8C74 }, { u"\u0E2D\u0E36", 0x8DC2 },
    { u"\u0E2D\u0E38", 0x8C77 }, { u"\u0E2D\u0E39", 0x8C7A }, { u"\u0E2D\u0E47", 0x8C7C },
    { u"\u0E2D\u0E48", 0x8C7D }, { u"\u0E2D\u0E49", 0x8C7E }, { u"\u0E2D\u0E4A", 0x8DC3 },
    { u"\u0E2D\u0E4D", 0x8C81 }, { u"\u0E2E\u0E37", 0x8C84 }, { u"\u0E2E\u0E38", 0x8C85 },
    { u"\u0E2E\u0E48", 0x8C87 }, { u"\u0E2E\u0E49", 0x8DC6 },
};

static size_t Thai_Utf8ToMessageBuf(const std::string& text, char* buffer, size_t maxSize) {
    // UTF-8 -> UTF-16 (Thai is all in the BMP)
    std::u16string u;
    for (size_t i = 0; i < text.size();) {
        uint32_t cp = static_cast<uint8_t>(text[i]);
        if (cp >= 0xE0 && i + 2 < text.size()) {
            cp = ((cp & 0x0F) << 12) | ((static_cast<uint8_t>(text[i + 1]) & 0x3F) << 6) |
                 (static_cast<uint8_t>(text[i + 2]) & 0x3F);
            i += 3;
        } else if (cp >= 0xC0 && i + 1 < text.size()) {
            cp = ((cp & 0x1F) << 6) | (static_cast<uint8_t>(text[i + 1]) & 0x3F);
            i += 2;
        } else {
            i += 1;
        }
        u.push_back(static_cast<char16_t>(cp));
    }

    std::vector<uint16_t> codes;
    uint32_t prev = 0;
    size_t i = 0;
    while (i < u.size()) {
        uint32_t cp = u[i];
        // 1) ready-made glyph for the longest matching consonant+marks combination
        bool done = false;
        for (size_t len = 3; len >= 2 && !done; len--) {
            if (i + len <= u.size()) {
                auto it = sThaiComposite.find(u.substr(i, len));
                if (it != sThaiComposite.end()) {
                    codes.push_back(it->second);
                    prev = u[i + len - 1];
                    i += len;
                    done = true;
                }
            }
        }
        if (done) {
            continue;
        }
        i++;

        if (cp == '\n') {
            codes.push_back(0x000A); // new line
            prev = cp;
            continue;
        }
        if (cp == '\r') {
            continue;
        }
        if (cp == 0x0E33) { // sara am = nikhahit (overlay) + sara aa
            codes.push_back(0x964D);
            codes.push_back(0x8B52);
            prev = cp;
            continue;
        }
        uint16_t code = 0;
        if (cp >= '0' && cp <= '9') {
            code = static_cast<uint16_t>(0x824F + (cp - '0')); // digits use the normal full-width digit glyphs
        } else {
            auto it = sThaiCharCodes.find(cp);
            if (it == sThaiCharCodes.end()) {
                continue; // unknown character: skipped instead of crashing
            }
            code = it->second;
            // a tone mark above an upper vowel uses the raised tone-mark glyph
            bool upperVowel = (prev == 0x0E31 || prev == 0x0E34 || prev == 0x0E35 || prev == 0x0E36 ||
                               prev == 0x0E37 || prev == 0x0E47);
            if (upperVowel && cp >= 0x0E48 && cp <= 0x0E4C) {
                code = static_cast<uint16_t>(0x964E + (cp - 0x0E48));
            }
        }
        codes.push_back(code);
        prev = cp;
    }
    codes.push_back(0x8170); // end of message

    size_t bytes = std::min(codes.size() * sizeof(uint16_t), maxSize & ~static_cast<size_t>(1));
    memcpy(buffer, codes.data(), bytes);
    return bytes;
}

void FindMessage(PlayState* play, const uint16_t textId, const uint8_t language) {
    const char* foundSeg;
    const char* nextSeg;
    MessageTableEntry* messageTableEntry = sNesMessageEntryTablePtr;
    Font* font;

    if (language == LANGUAGE_GER)
        messageTableEntry = sGerMessageEntryTablePtr;
    else if (language == LANGUAGE_FRA)
        messageTableEntry = sFraMessageEntryTablePtr;
    else if (language == LANGUAGE_JPN)
        messageTableEntry = (gThaiMode && sThaMessageEntryTablePtr != nullptr) ? sThaMessageEntryTablePtr
                                                                               : sJpnMessageEntryTablePtr;

    // If PAL languages are not present in the OTR file, default to English
    if (messageTableEntry == nullptr)
        messageTableEntry = sNesMessageEntryTablePtr;

    const char* seg = messageTableEntry->segment;

    while (messageTableEntry->textId != 0xFFFF) {
        font = &play->msgCtx.font;

        if (messageTableEntry->textId == textId) {
            foundSeg = messageTableEntry->segment;
            font->charTexBuf[0] = messageTableEntry->typePos;

            nextSeg = messageTableEntry->segment;
            font->msgOffset = reinterpret_cast<uintptr_t>(messageTableEntry->segment);
            font->msgLength = messageTableEntry->msgSize;
            return;
        }
        messageTableEntry++;
    }

    font = &play->msgCtx.font;
    messageTableEntry = sNesMessageEntryTablePtr;

    foundSeg = messageTableEntry->segment;
    font->charTexBuf[0] = messageTableEntry->typePos;
    messageTableEntry++;
    nextSeg = messageTableEntry->segment;
    font->msgOffset = foundSeg - seg;
    font->msgLength = static_cast<u32>(nextSeg - foundSeg);
}

static const char* msgStaticTbl[] = {
    gDefaultMessageBackgroundTex,
    gSignMessageBackgroundTex,
    gNoteStaffMessageBackgroundTex,
    gFadingMessageBackgroundTex,
    gMessageContinueTriangleTex,
    gMessageEndSquareTex,
    gMessageArrowTex,
};

void MessageDebug_StartTextBox(const char* tableId, uint16_t textId, uint8_t language) {
    if (language == LANGUAGE_THA) {
        language = LANGUAGE_JPN; // Thai runs on the JPN text engine
    }
    PlayState* play = gPlayState;
    static int16_t messageStaticIndices[] = { 0, 1, 3, 2 };
    const auto player = GET_PLAYER(gPlayState);
    player->actor.flags |= ACTOR_FLAG_TALK;
    MessageContext* msgCtx = &play->msgCtx;
    msgCtx->ocarinaAction = 0xFFFF;
    Font* font = &msgCtx->font;
    sMessageHasSetSfx = 0;
    for (u32 i = 0; i < FONT_CHAR_TEX_SIZE * 120; i += FONT_CHAR_TEX_SIZE) {
        gSPInvalidateTexCache(play->state.gfxCtx->polyOpa.p++, reinterpret_cast<uintptr_t>(&font->charTexBuf[i]));
    }
    R_TEXT_CHAR_SCALE = 75;
    R_TEXT_LINE_SPACING = 12;
    R_TEXT_INIT_XPOS = 65;
    if (language == LANGUAGE_JPN) {
        R_TEXT_CHAR_SCALE = 88;
        R_TEXT_LINE_SPACING = 18;
        R_TEXT_INIT_XPOS = 65;
    }
    char* buffer = font->msgBuf;
    msgCtx->textId = textId;
    if (strlen(tableId) == 0) {
        FindMessage(play, textId, language);
        msgCtx->msgLength = static_cast<int32_t>(font->msgLength);
        const uintptr_t src = font->msgOffset;
        memcpy(font->msgBuf, reinterpret_cast<void const*>(src), font->msgLength);
    } else {
        constexpr size_t maxBufferSize = sizeof(font->msgBuf);
        const CustomMessage messageEntry = CustomMessageManager::Instance->RetrieveMessage(tableId, textId);
        font->charTexBuf[0] = (messageEntry.GetTextBoxType() << 4) | messageEntry.GetTextBoxPosition();
        if (language == LANGUAGE_JPN && std::string(tableId) == MessageViewer::TABLE_ID) {
            // THAI: custom text typed in the viewer, converted to Thai message codes
            font->msgLength = static_cast<u32>(
                Thai_Utf8ToMessageBuf(messageEntry.GetForLanguage(LANGUAGE_ENG), buffer, maxBufferSize));
        } else {
            font->msgLength = static_cast<u32>(SohUtils::CopyStringToCharBuffer(
                buffer, messageEntry.GetForLanguage(std::min<uint8_t>(language, LANGUAGE_FRA)), maxBufferSize));
        }
        msgCtx->msgLength = static_cast<int32_t>(font->msgLength);
    }
    msgCtx->textBoxProperties = font->charTexBuf[0];
    msgCtx->textBoxType = msgCtx->textBoxProperties >> 4;
    msgCtx->textBoxPos = msgCtx->textBoxProperties & 0xF;
    const int16_t textBoxType = msgCtx->textBoxType;
    // "Text Box Type"
    osSyncPrintf("吹き出し種類＝%d\n", msgCtx->textBoxType);
    if (textBoxType < TEXTBOX_TYPE_NONE_BOTTOM) {
        const char* textureName = msgStaticTbl[messageStaticIndices[textBoxType]];
        memcpy(msgCtx->textboxSegment, textureName, strlen(textureName) + 1);
        if (textBoxType == TEXTBOX_TYPE_BLACK) {
            msgCtx->textboxColorRed = 0;
            msgCtx->textboxColorGreen = 0;
            msgCtx->textboxColorBlue = 0;
        } else if (textBoxType == TEXTBOX_TYPE_WOODEN) {
            msgCtx->textboxColorRed = 70;
            msgCtx->textboxColorGreen = 50;
            msgCtx->textboxColorBlue = 30;
        } else if (textBoxType == TEXTBOX_TYPE_BLUE) {
            msgCtx->textboxColorRed = 0;
            msgCtx->textboxColorGreen = 10;
            msgCtx->textboxColorBlue = 50;
        } else {
            msgCtx->textboxColorRed = 255;
            msgCtx->textboxColorGreen = 0;
            msgCtx->textboxColorBlue = 0;
        }
        if (textBoxType == TEXTBOX_TYPE_WOODEN) {
            msgCtx->textboxColorAlphaTarget = 230;
        } else if (textBoxType == TEXTBOX_TYPE_OCARINA) {
            msgCtx->textboxColorAlphaTarget = 180;
        } else {
            msgCtx->textboxColorAlphaTarget = 170;
        }
        msgCtx->textboxColorAlphaCurrent = 0;
    }
    msgCtx->choiceNum = msgCtx->textboxEndType = 0;
    msgCtx->textUnskippable = msgCtx->msgBufPos = msgCtx->unk_E3D0 = msgCtx->textDrawPos = 0;
    msgCtx->talkActor = &player->actor;
    msgCtx->msgMode = MSGMODE_TEXT_START;
    msgCtx->stateTimer = 0;
    msgCtx->textDelayTimer = 0;
    msgCtx->ocarinaMode = OCARINA_MODE_00;
}

void MessageDebug_DisplayCustomMessage(const char* customMessage) {
    CustomMessageManager::Instance->ClearMessageTable(MessageViewer::TABLE_ID);
    CustomMessageManager::Instance->CreateMessage(MessageViewer::TABLE_ID, 0,
                                                  CustomMessage(customMessage, customMessage, customMessage));
    // When the game is running in the JPN/Thai text engine, show the custom text with it
    MessageDebug_StartTextBox(MessageViewer::TABLE_ID, 0, gSaveContext.language == LANGUAGE_JPN ? LANGUAGE_JPN : 0);
}
