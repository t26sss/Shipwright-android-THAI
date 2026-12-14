#include <ship/window/Window.h>
#include <algorithm>
#include <cstring>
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
// The Thai font stores a consonant together with its vowel/tone marks as ONE glyph, so clusters are looked up
// as (consonant, set of marks). Key = ((base - 0xE00) << 16) | markBitmask.
static const uint32_t sThaiMarkList[] = { 0x0E31, 0x0E34, 0x0E35, 0x0E36, 0x0E37, 0x0E38, 0x0E39,
                                           0x0E47, 0x0E48, 0x0E49, 0x0E4A, 0x0E4B, 0x0E4C, 0x0E4D };

static const std::unordered_map<uint32_t, uint16_t> sThaiClusterCodes = {
    {0x010001,0x8D5C}, {0x010201,0x8D5D}, {0x010002,0x8D5E}, {0x010102,0x8D5F}, {0x010004,0x8D60}, {0x010104,0x8D61},
    {0x010204,0x8D62}, {0x010010,0x8D63}, {0x010020,0x9440}, {0x010040,0x8D64}, {0x010080,0x8D65}, {0x010100,0x8D66},
    {0x010200,0x8D67}, {0x011000,0x8D68}, {0x012000,0x8D69}, {0x020001,0x8EB5}, {0x020201,0x8EB6}, {0x020002,0x8DE9},
    {0x020004,0x8EB7}, {0x020104,0x8EB8}, {0x020204,0x8EB9}, {0x020208,0x8EBA}, {0x020010,0x8EBB}, {0x020020,0x8DEA},
    {0x020120,0x8DEB}, {0x020140,0x8DEC}, {0x020080,0x8EBC}, {0x020100,0x8DED}, {0x020200,0x8EBD}, {0x021000,0x8DEE},
    {0x022000,0x8DEF}, {0x040001,0x8D6B}, {0x040101,0x8D6C}, {0x040002,0x8D6D}, {0x040004,0x8D6E}, {0x040008,0x8D6F},
    {0x040010,0x8D70}, {0x040020,0x8D71}, {0x040220,0x8D72}, {0x040040,0x8D73}, {0x040140,0x8D74}, {0x040100,0x8D75},
    {0x040200,0x8D76}, {0x041000,0x8D77}, {0x042000,0x8D78}, {0x060100,0x8EBF}, {0x070001,0x8D40}, {0x070201,0x8D41},
    {0x070002,0x8C42}, {0x070004,0x8C43}, {0x070008,0x8D42}, {0x070110,0x8C44}, {0x070020,0x8B42}, {0x070100,0x8B43},
    {0x070200,0x8B44}, {0x072000,0x8B45}, {0x080001,0x8D79}, {0x080002,0x8C62}, {0x080202,0x8C63}, {0x080802,0x8C64},
    {0x080004,0x8C65}, {0x080008,0x8D7A}, {0x080010,0x8C66}, {0x080020,0x8C67}, {0x080040,0x8C68}, {0x080140,0x8C69},
    {0x080080,0x8C6A}, {0x080100,0x8C6B}, {0x080200,0x8C6C}, {0x080400,0x8D7B}, {0x080800,0x8C6D}, {0x082000,0x8C6E},
    {0x090001,0x8E8C}, {0x090004,0x8E8D}, {0x0A0001,0x8F61}, {0x0A0101,0x9441}, {0x0A0201,0x8F62}, {0x0A0002,0x8F63},
    {0x0A0202,0x8F64}, {0x0A0004,0x8F65}, {0x0A0104,0x9442}, {0x0A0110,0x8F66}, {0x0A0020,0x8F68}, {0x0A0040,0x8F69},
    {0x0A0080,0x8F6A}, {0x0A0100,0x8F6B}, {0x0A0200,0x8F6C}, {0x0A1000,0x8F6D}, {0x0B0001,0x8F6F}, {0x0B0002,0x8F70},
    {0x0B0104,0x8F71}, {0x0B0008,0x8F72}, {0x0B0108,0x8F73}, {0x0B0208,0x8F74}, {0x0B0110,0x8F75}, {0x0B0020,0x8F77},
    {0x0B0040,0x8F78}, {0x0B0080,0x8F79}, {0x0B0100,0x8F7A}, {0x0B0200,0x8F7B}, {0x0B2200,0x8F7C}, {0x0D0002,0x9041},
    {0x0D0100,0x9043}, {0x0D0200,0x9044}, {0x0D1000,0x9045}, {0x0F0002,0x8E90}, {0x100004,0x8C49}, {0x130004,0x9142},
    {0x131000,0x9143}, {0x140001,0x8E45}, {0x140101,0x8E46}, {0x140002,0x8E47}, {0x140202,0x8E48}, {0x141002,0x8E49},
    {0x140004,0x8E4A}, {0x140104,0x8E4B}, {0x140804,0x8E4C}, {0x140008,0x8E4D}, {0x140110,0x8E4E}, {0x140210,0x8E4F},
    {0x140020,0x8E50}, {0x140040,0x8E51}, {0x140080,0x8E52}, {0x140100,0x8E53}, {0x140200,0x8E54}, {0x141000,0x8E55},
    {0x142000,0x8E56}, {0x150001,0x8E58}, {0x150201,0x8E59}, {0x150801,0x8E5A}, {0x150002,0x8E5B}, {0x150004,0x8E5D},
    {0x150204,0x8E5E}, {0x150110,0x8E5F}, {0x150020,0x8E60}, {0x150040,0x8E61}, {0x150080,0x8E62}, {0x150100,0x8E63},
    {0x152100,0x8E64}, {0x150200,0x8E65}, {0x151000,0x8E66}, {0x152000,0x8E67}, {0x160001,0x8D7D}, {0x160101,0x8D7E},
    {0x160002,0x8D80}, {0x160102,0x8D81}, {0x160008,0x8D82}, {0x160010,0x8D83}, {0x160020,0x8D84}, {0x160200,0x8D86},
    {0x162200,0x8D87}, {0x170001,0x8E92}, {0x170101,0x8E93}, {0x170201,0x8E94}, {0x170002,0x8E95}, {0x170202,0x8E96},
    {0x170004,0x8E97}, {0x170104,0x8E98}, {0x170008,0x8E99}, {0x170010,0x8E9A}, {0x170020,0x8E9B}, {0x170120,0x8E9C},
    {0x170040,0x8E9D}, {0x170100,0x8E9F}, {0x170200,0x8EA0}, {0x171000,0x8EA1}, {0x172000,0x8EA2}, {0x180002,0x8D47},
    {0x181002,0x8D48}, {0x180004,0x8D49}, {0x180020,0x8D4A}, {0x181020,0x8D4B}, {0x180100,0x8D4C}, {0x181000,0x8D4D},
    {0x190001,0x8F44}, {0x190101,0x8F45}, {0x190201,0x8F46}, {0x190002,0x8F47}, {0x190102,0x8F48}, {0x190202,0x8F49},
    {0x190004,0x8F4A}, {0x190104,0x8F4B}, {0x190204,0x8F4C}, {0x190008,0x8F4D}, {0x190108,0x8F4E}, {0x190010,0x8F4F},
    {0x190110,0x8F50}, {0x190210,0x8F51}, {0x190020,0x8F52}, {0x190120,0x8F53}, {0x190040,0x8F54}, {0x190080,0x8F55},
    {0x190100,0x8F56}, {0x190200,0x8F57}, {0x192200,0x8F58}, {0x191000,0x8F59}, {0x192000,0x8F5A}, {0x1A0001,0x8E69},
    {0x1A0002,0x8E6A}, {0x1A0004,0x8E6C}, {0x1A0204,0x8E6D}, {0x1A0020,0x8E6F}, {0x1A0040,0x8E70}, {0x1A0080,0x8E71},
    {0x1A0100,0x8E72}, {0x1A0200,0x8E73}, {0x1A1000,0x8E74}, {0x1A2000,0x8E75}, {0x1B0001,0x8E77}, {0x1B0101,0x8E78},
    {0x1B0201,0x8E79}, {0x1B0002,0x8E7A}, {0x1B0004,0x8E7C}, {0x1B0104,0x8E7D}, {0x1B0110,0x8E6E}, {0x1B0120,0x8E7E},
    {0x1B0080,0x8E80}, {0x1B0100,0x8E81}, {0x1B0200,0x8E82}, {0x1B0400,0x8E83}, {0x1B0800,0x8E84}, {0x1C0001,0x8DCB},
    {0x1C0002,0x8DCA}, {0x1C0004,0x8DCC}, {0x1C0010,0x8DCD}, {0x1C0110,0x8DCE}, {0x1C0240,0x8DCF}, {0x1C0100,0x8DD0},
    {0x1C0200,0x8DD1}, {0x1D0001,0x8DD3}, {0x1D0101,0x8DD4}, {0x1D0100,0x8DD5}, {0x1D0200,0x8DD6}, {0x1E0001,0x8F7E},
    {0x1E0002,0x8F80}, {0x1E0102,0x8F81}, {0x1E0004,0x8F82}, {0x1E0104,0x8F83}, {0x1E0108,0x8F84}, {0x1E0010,0x8F85},
    {0x1E0110,0x8F86}, {0x1E0020,0x8F88}, {0x1E0120,0x8F89}, {0x1E0040,0x8F8A}, {0x1E0100,0x8F8B}, {0x1E0200,0x8F8C},
    {0x1F0001,0x8F8E}, {0x1F0002,0x8F8F}, {0x1F0204,0x8F90}, {0x1F0020,0x8F92}, {0x1F0200,0x8F93}, {0x200001,0x8EA6},
    {0x210001,0x8DD8}, {0x210101,0x8DD9}, {0x210201,0x8DDA}, {0x210002,0x8DDB}, {0x210102,0x8DDC}, {0x210004,0x8DDD},
    {0x210008,0x8DDE}, {0x210010,0x8DDF}, {0x210110,0x8DE0}, {0x210020,0x8DE1}, {0x210120,0x8DE2}, {0x210040,0x8DE3},
    {0x210140,0x8DE4}, {0x210080,0x8DE5}, {0x210100,0x8DE6}, {0x210200,0x8DE7}, {0x220001,0x8D89}, {0x220002,0x8D8A},
    {0x220102,0x8D8B}, {0x220104,0x8D8C}, {0x220008,0x8D8D}, {0x220010,0x8D8E}, {0x220110,0x8D8F}, {0x220020,0x8D90},
    {0x220120,0x8D91}, {0x220140,0x8D92}, {0x220080,0x8D93}, {0x220100,0x8D94}, {0x220200,0x8D95}, {0x221000,0x8D96},
    {0x230001,0x8D4E}, {0x230201,0x8D4F}, {0x230002,0x8C4B}, {0x230102,0x8C4C}, {0x230004,0x8C4D}, {0x230104,0x8C4E},
    {0x230008,0x8D50}, {0x230108,0x8D51}, {0x230010,0x8C4F}, {0x230110,0x8C50}, {0x230210,0x8D52}, {0x230020,0x8C51},
    {0x230120,0x8C52}, {0x230040,0x8C53}, {0x230140,0x8C54}, {0x230240,0x8C55}, {0x230080,0x8C56}, {0x230100,0x8C57},
    {0x232100,0x8C58}, {0x230200,0x8C59}, {0x231000,0x8C5A}, {0x232000,0x8C5B}, {0x240020,0x8D85}, {0x250001,0x8D99},
    {0x250101,0x8D9A}, {0x250002,0x8D9B}, {0x250102,0x8D9C}, {0x250202,0x8D9D}, {0x250004,0x8D9E}, {0x250104,0x8D9F},
    {0x250204,0x8DA0}, {0x250008,0x8DA1}, {0x250010,0x8DA2}, {0x250110,0x8DA3}, {0x250020,0x8DA4}, {0x250120,0x8DA5},
    {0x250220,0x8DA6}, {0x250040,0x8DA7}, {0x250080,0x8DA8}, {0x250100,0x8DA9}, {0x252100,0x8DAB}, {0x250200,0x8DAA},
    {0x251000,0x8DAC}, {0x252000,0x8DAD}, {0x260020,0x8EA7}, {0x270001,0x8B4B}, {0x270020,0x8B4C}, {0x270120,0x8B4D},
    {0x270040,0x8B4E}, {0x270240,0x8B4F}, {0x270100,0x8B50}, {0x270200,0x8B51}, {0x280001,0x8E86}, {0x280002,0x8E87},
    {0x280008,0x8E88}, {0x280040,0x8E89}, {0x281000,0x8E8A}, {0x290001,0x8F5C}, {0x291000,0x8F5D}, {0x2A0001,0x8DAF},
    {0x2A0101,0x8DB0}, {0x2A0002,0x8DB1}, {0x2A0102,0x8DB2}, {0x2A0202,0x8DB3}, {0x2A0004,0x8DB4}, {0x2A0104,0x8DB5},
    {0x2A0008,0x8DB6}, {0x2A0010,0x8DB7}, {0x2A0020,0x8DBA}, {0x2A0040,0x8DBB}, {0x2A0140,0x8DBC}, {0x2A0240,0x8DBD},
    {0x2A0100,0x8DBE}, {0x2A0200,0x8DBF}, {0x2A1000,0x8DC0}, {0x2A2000,0x8DC1}, {0x2B0001,0x8EA9}, {0x2B0002,0x8EAA},
    {0x2B0004,0x8EAB}, {0x2B0104,0x8EAC}, {0x2B0008,0x8EAD}, {0x2B0010,0x8EAE}, {0x2B0020,0x8EAF}, {0x2B0120,0x8EB0},
    {0x2B0040,0x8EB1}, {0x2B0080,0x8EB2}, {0x2B0100,0x8EB3}, {0x2B0200,0x8EB4}, {0x2B1000,0x8F5E}, {0x2D0001,0x8C70},
    {0x2D0201,0x8C71}, {0x2D0002,0x8C72}, {0x2D0102,0x8C73}, {0x2D0004,0x8C74}, {0x2D0008,0x8DC2}, {0x2D0010,0x8C75},
    {0x2D0020,0x8C77}, {0x2D0120,0x8C78}, {0x2D0220,0x8C79}, {0x2D0040,0x8C7A}, {0x2D0240,0x8C7B}, {0x2D0080,0x8C7C},
    {0x2D0100,0x8C7D}, {0x2D0200,0x8C7E}, {0x2D0400,0x8DC3}, {0x2D0800,0x8C80}, {0x2D2000,0x8C81}, {0x2E0002,0x8C83},
    {0x2E0008,0x8DC4}, {0x2E0010,0x8C84}, {0x2E0110,0x8C76}, {0x2E0020,0x8C85}, {0x2E0040,0x8C86}, {0x2E0240,0x8DC5},
    {0x2E0100,0x8C87}, {0x2E0200,0x8DC6},
};

static const std::unordered_map<uint32_t, uint16_t> sThaiCharCodes = {
    {0x0E01,0x8D5B}, {0x0E02,0x8DE8}, {0x0E03,0x8EC0}, {0x0E04,0x8D6A}, {0x0E05,0x8EC1}, {0x0E06,0x8EBE},
    {0x0E07,0x8B41}, {0x0E08,0x8C61}, {0x0E09,0x8E8B}, {0x0E0A,0x8F60}, {0x0E0B,0x8F6E}, {0x0E0C,0x9046},
    {0x0E0D,0x9040}, {0x0E0E,0x8E8E}, {0x0E0F,0x8E8F}, {0x0E10,0x8C48}, {0x0E11,0x8F95}, {0x0E12,0x9140},
    {0x0E13,0x9141}, {0x0E14,0x8E44}, {0x0E15,0x8E57}, {0x0E16,0x8D7C}, {0x0E17,0x8E91}, {0x0E18,0x8D46},
    {0x0E19,0x8F43}, {0x0E1A,0x8E68}, {0x0E1B,0x8E76}, {0x0E1C,0x8DC9}, {0x0E1D,0x8DD2}, {0x0E1E,0x8F7D},
    {0x0E1F,0x8F8D}, {0x0E20,0x8EA5}, {0x0E21,0x8DD7}, {0x0E22,0x8D88}, {0x0E23,0x8C4A}, {0x0E24,0x8D97},
    {0x0E25,0x8D98}, {0x0E26,0x8EC2}, {0x0E27,0x8B4A}, {0x0E28,0x8E85}, {0x0E29,0x8F5B}, {0x0E2A,0x8DAE},
    {0x0E2B,0x8EA8}, {0x0E2C,0x9047}, {0x0E2D,0x8C6F}, {0x0E2E,0x8C82}, {0x0E2F,0x8DF0}, {0x0E30,0x8B46},
    {0x0E32,0x8B52}, {0x0E40,0x8A42}, {0x0E41,0x8DC7}, {0x0E42,0x8C45}, {0x0E43,0x8C46}, {0x0E44,0x8C47},
    {0x0E46,0x8D53},
    // digits, punctuation and latin letters of the Thai font
    { '0', 0x8E41 }, { '1', 0x8C60 }, { '2', 0x8D54 }, { '3', 0x8D55 }, { '4', 0x8E42 }, { '5', 0x8D56 },
    { '6', 0x8D57 }, { '7', 0x8D58 }, { '8', 0x8D59 }, { '9', 0x8D5A },
    { ' ', 0x8140 }, { '!', 0x8840 }, { '\'', 0x8842 }, { ',', 0x8940 }, { '.', 0x8941 }, { ':', 0x8942 },
    { '(', 0x8A40 }, { ')', 0x8A41 }, { '-', 0x8DC8 }, { '"', 0x8B40 }, { '?', 0x8C41 }, { '/', 0x8C40 },
    { 'A', 0x8F42 }, { 'B', 0x8E43 }, { 'C', 0x8F40 }, { 'D', 0x8F5F }, { 'E', 0x8D43 }, { 'F', 0x8D44 },
};

static int Thai_MarkBit(uint32_t cp) {
    for (int i = 0; i < 14; i++) {
        if (sThaiMarkList[i] == cp) {
            return i;
        }
    }
    return -1;
}

// Emits one consonant (or other base character) with its marks, dropping marks the font has no glyph for.
static void Thai_EmitCluster(std::vector<uint16_t>& codes, uint32_t base, uint32_t mask) {
    // try the full set of marks first, then smaller subsets (most marks first)
    for (int keep = __builtin_popcount(mask); keep >= 0; keep--) {
        for (uint32_t sub = mask;; sub = (sub - 1) & mask) {
            if (__builtin_popcount(sub) == keep) {
                if (sub == 0) {
                    auto b = sThaiCharCodes.find(base);
                    if (b != sThaiCharCodes.end()) {
                        codes.push_back(b->second);
                    }
                    return;
                }
                auto it = sThaiClusterCodes.find(((base - 0xE00) << 16) | sub);
                if (it != sThaiClusterCodes.end()) {
                    codes.push_back(it->second);
                    return;
                }
            }
            if (sub == 0) {
                break;
            }
        }
    }
}

static size_t Thai_Utf8ToMessageBuf(const std::string& text, char* buffer, size_t maxSize) {
    std::vector<uint32_t> cps;
    size_t i = 0;
    while (i < text.size()) {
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
        if (cp == 0x0E33) { // sara am = nikhahit (drawn on the previous consonant) + sara aa
            cps.push_back(0x0E4D);
            cp = 0x0E32;
        }
        cps.push_back(cp);
    }

    std::vector<uint16_t> codes;
    for (size_t n = 0; n < cps.size(); n++) {
        uint32_t cp = cps[n];
        if (cp == '\n') {
            codes.push_back(0x000A); // new line
            continue;
        }
        if (cp == '\r') {
            continue;
        }
        if (Thai_MarkBit(cp) >= 0) {
            continue; // stray mark without a base character
        }
        uint32_t mask = 0;
        size_t m = n + 1;
        while (m < cps.size() && Thai_MarkBit(cps[m]) >= 0) {
            mask |= 1u << Thai_MarkBit(cps[m]);
            m++;
        }
        Thai_EmitCluster(codes, cp, mask);
        n = m - 1;
    }
    codes.push_back(0x8170); // end of message

    size_t bytes = std::min(codes.size() * sizeof(uint16_t), maxSize & ~static_cast<size_t>(1));
    memcpy(buffer, codes.data(), bytes);
    return bytes;
}

// THAI: builds a message in the Thai (JPN-format, 16-bit codes) encoding from a template. Used by the Thai versions of
// the better save menu and the item count messages. Text is UTF-8 Thai, "\n" is a new line and {tokens} are control codes:
//   {w}{r}{g}{b}{l}{p}{y}{k} = text color   {q} {/q} = quick text on/off   {box} = new text box
//   {c2} {c3} = two / three choices         {item:N} = item icon          {fade:N} = close after N frames
size_t Thai_TemplateToMessageBuf(const std::string& tpl, char* buffer, size_t maxSize) {
    static const char colorKeys[] = "wrgblpyk";
    std::vector<uint16_t> codes;
    std::string text;
    auto flushText = [&]() {
        if (text.empty()) {
            return;
        }
        std::vector<char> tmp(text.size() * 8 + 16);
        size_t bytes = Thai_Utf8ToMessageBuf(text, tmp.data(), tmp.size());
        for (size_t i = 0; i + 1 < bytes; i += 2) {
            uint16_t code;
            memcpy(&code, &tmp[i], sizeof(code));
            if (code == 0x8170) { // drop the end-of-message code of the helper
                break;
            }
            codes.push_back(code);
        }
        text.clear();
    };

    size_t pos = 0;
    while (pos < tpl.size()) {
        size_t end = (tpl[pos] == '{') ? tpl.find('}', pos) : std::string::npos;
        if (end == std::string::npos) {
            text += tpl[pos++];
            continue;
        }
        flushText();
        std::string tok = tpl.substr(pos + 1, end - pos - 1);
        pos = end + 1;
        if (tok.size() == 1 && strchr(colorKeys, tok[0]) != nullptr) {
            codes.push_back(0x000B);
            codes.push_back(static_cast<uint16_t>(0x0C00 | (strchr(colorKeys, tok[0]) - colorKeys)));
        } else if (tok == "q") {
            codes.push_back(0x8189);
        } else if (tok == "/q") {
            codes.push_back(0x818A);
        } else if (tok == "box") {
            codes.push_back(0x81A5);
        } else if (tok == "c2") {
            codes.push_back(0x81BC);
        } else if (tok == "c3") {
            codes.push_back(0x81B8);
        } else if (tok.compare(0, 5, "item:") == 0) {
            codes.push_back(0x819A);
            codes.push_back(static_cast<uint16_t>(atoi(tok.c_str() + 5)));
        } else if (tok.compare(0, 5, "fade:") == 0) {
            codes.push_back(0x819E);
            codes.push_back(static_cast<uint16_t>(atoi(tok.c_str() + 5)));
        }
    }
    flushText();
    codes.push_back(0x8170); // end of message

    memset(buffer, 0, maxSize);
    size_t bytes = std::min(codes.size() * sizeof(uint16_t), maxSize & ~static_cast<size_t>(1));
    memcpy(buffer, codes.data(), bytes);
    return bytes;
}

extern "C" uint8_t gThaiCustomMessage;

// THAI: when the language is Thai, loads the Thai version of a custom message into the message font and returns true.
// Returns false in every other language (the caller then loads the normal English/German/French message).
bool Thai_LoadCustomMessage(const std::string& tpl, TextBoxType type, TextBoxPosition pos) {
    if (!gThaiMode || gSaveContext.language != LANGUAGE_JPN || gPlayState == nullptr) {
        return false;
    }
    MessageContext* msgCtx = &gPlayState->msgCtx;
    Font* font = &msgCtx->font;
    font->charTexBuf[0] = static_cast<uint8_t>((type << 4) | pos);
    size_t len = Thai_TemplateToMessageBuf(tpl, font->msgBuf, sizeof(font->msgBuf));
    msgCtx->msgLength = font->msgLength = static_cast<u32>(len);
    gThaiCustomMessage = 1; // tells Message_OpenText to keep the Thai text engine for this message
    return true;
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
