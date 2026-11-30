#include <ship/window/Window.h>
#include <algorithm>
#include <unordered_map>
#include <vector>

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

static size_t Thai_Utf8ToMessageBuf(const std::string& text, char* buffer, size_t maxSize) {
    std::vector<uint16_t> codes;
    size_t i = 0;
    uint32_t prev = 0;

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
