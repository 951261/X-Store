/*
FILE : ui.cpp
PROJECT : xstore
PROGRAMMER : 951261
DESCRIPTION : Manages and displays the UI
MAIN FUNCTION : showUI
*/

#include <xtl.h>

#include <stdio.h>
#include <ctype.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>

#include <OutputConsole.h>
#include <downloadFile.h>
#include <settings.h>
#include <updater.h>

#include "ui.h"
#include "AtgConsole.h"
#include <vector>
#include "JSON_parser.h"
#include "../xiso extract/file-stuff.h"
#include "../ia.h"
#include "../title_db.h"
#include "../custom_sources.h"

#define TEXTBUFFER_SIZE (1024 * 10)
#define HTML_BUFFER_CAPACITY (1024 * 1024 * 10);

static const SHORT NAVIGATION_STICK_THRESHOLD = 16000;
static const DWORD NAVIGATION_REPEAT_DELAY_MS = 350;
static const DWORD NAVIGATION_REPEAT_INTERVAL_MS = 150;

static const char *GetDownloadTypeName(enum DownloadType type)
{
    switch (type)
    {
    case ORIGINAL_XBOX:
        return "Original Xbox";

    case XBOX_360:
        return "Xbox 360";

    case XBLA:
        return "XBLA, DLC and Title Updates";

    case AUTO_UPDATE:
        return "Update X-Store";

    case DOWNLOAD_QUEUE:
        return "Process Queue";

    case IA_LOGIN:
        return "Re-login to the Internet Archive";

    case LOCAL_TO_GOD:
        return "Convert Local Game to GOD";

    case SCREENSAVER_SETTINGS:
        return "Screensaver Settings";

    case CUSTOM_SOURCE:
        return "Custom Sources";

    default:
        return "Unknown";
    }
}

static enum DownloadType GetDownloadTypeFromIndex(int index)
{
    switch (index)
    {
    case 0:
        return ORIGINAL_XBOX;

    case 1:
        return XBOX_360;

    case 2:
        return XBLA;

    case 3:
        return CUSTOM_SOURCE;

    case 4:
        return AUTO_UPDATE;

    case 5:
        return DOWNLOAD_QUEUE;

    case 6:
        return IA_LOGIN;

    case 7:
        return SCREENSAVER_SETTINGS;

    case 8:
        return LOCAL_TO_GOD;

    default:
        return XBLA;
    }
}

std::string UrlEncodeQuery(const std::string &value)
{
    static const char hex[] = "0123456789ABCDEF";
    std::string encoded;

    for (size_t i = 0; i < value.length(); ++i)
    {
        unsigned char c = (unsigned char)value[i];

        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
        {
            encoded += (char)c;
        }
        else
        {
            encoded += '%';
            encoded += hex[c >> 4];
            encoded += hex[c & 0x0F];
        }
    }

    return encoded;
}

void WaitForControllerButtonsRelease()
{
    XINPUT_STATE state;
    while (true)
    {
        ZeroMemory(&state, sizeof(state));
        if (XInputGetState(0, &state) != ERROR_SUCCESS || state.Gamepad.wButtons == 0)
            return;

        Sleep(100);
    }
}

int GetVerticalNavigationDirection(const XINPUT_STATE &state)
{
    bool up = (state.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_UP) != 0 ||
              state.Gamepad.sThumbLY > NAVIGATION_STICK_THRESHOLD;
    bool down = (state.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_DOWN) != 0 ||
                state.Gamepad.sThumbLY < -NAVIGATION_STICK_THRESHOLD;

    if (up == down)
        return 0;

    return up ? -1 : 1;
}

static bool ShouldMoveSelection(
    int direction,
    int *previousDirection,
    DWORD *nextRepeatTick)
{
    if (!previousDirection || !nextRepeatTick)
        return false;

    DWORD now = GetTickCount();
    bool shouldMove = false;

    if (direction == 0)
    {
        *nextRepeatTick = 0;
    }
    else if (direction != *previousDirection)
    {
        shouldMove = true;
        *nextRepeatTick = now + NAVIGATION_REPEAT_DELAY_MS;
    }
    else if (*nextRepeatTick != 0 && (LONG)(now - *nextRepeatTick) >= 0)
    {
        shouldMove = true;
        *nextRepeatTick = now + NAVIGATION_REPEAT_INTERVAL_MS;
    }

    *previousDirection = direction;
    return shouldMove;
}

static void InitializeMenuInput(
    WORD *previousButtons,
    int *previousDirection,
    DWORD *nextRepeatTick)
{
    if (!previousButtons || !previousDirection || !nextRepeatTick)
        return;

    XINPUT_STATE state;
    ZeroMemory(&state, sizeof(state));
    if (XInputGetState(0, &state) == ERROR_SUCCESS)
    {
        *previousButtons = state.Gamepad.wButtons;
        *previousDirection = GetVerticalNavigationDirection(state);
        *nextRepeatTick = *previousDirection == 0
                              ? 0
                              : GetTickCount() + NAVIGATION_REPEAT_DELAY_MS;
    }
    else
    {
        *previousButtons = 0;
        *previousDirection = 0;
        *nextRepeatTick = 0;
    }
}

#include "god_ui.h"

static void RenderDownloadTypeMenu(int selected, const std::vector<GameData> &gamesInfo)
{
    char outputTextBuffer[TEXTBUFFER_SIZE] = " ";

    ClearConsoleOnNextPrint();
    _snprintf(outputTextBuffer, TEXTBUFFER_SIZE - strlen(outputTextBuffer), "Download Queue (%u items)\n\n", (unsigned int)gamesInfo.size());

    for (int i = 0; i < 8; ++i)
    {
        enum DownloadType type = GetDownloadTypeFromIndex(i);
        if (type == DOWNLOAD_QUEUE)
        {
            if (i == selected)
            {
                _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "\x8F> Process all queued items%s\x9D\n",
                          gamesInfo.empty() ? " (queue is empty)" : "");
            }
            else
            {
                _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "  \x81" "Process all queued items\x9D" "%s\n",
                          gamesInfo.empty() ? " (queue is empty)" : "");
            }
        }
        else
        {
            if (i == selected)
            {
                _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "\x8F> %s\x9D\n",
                          GetDownloadTypeName(type));
            }
            else
            {
                _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "  %s\n",
                          GetDownloadTypeName(type));
            }
        }
    }

    if (!gamesInfo.empty())
    {
        _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "\nQueued:\n");
        const size_t visibleQueueItems = 12;
        size_t firstItem = gamesInfo.size() > visibleQueueItems
                               ? gamesInfo.size() - visibleQueueItems
                               : 0;
        if (firstItem > 0)
        {
            _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "... %u earlier items ...\n", (unsigned int)firstItem);
        }

        for (size_t i = firstItem; i < gamesInfo.size(); ++i)
        {
            _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "%u. [%s] %.240s\n",
                      (unsigned int)(i + 1),
                      GetDownloadTypeName((enum DownloadType)gamesInfo[i].downloadType),
                      gamesInfo[i].selectedGameName);
        }
    }

    _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "\nOutput Format: [%s] \x90" "(Press Y to toggle)\x9D" "\n\x81" "A: Select\x9D" "   \x90" "Y: Toggle GOD/XEX\x9D" "   \x8D" "B: Cancel\x9D" "\n", isGodFormatEnabled() ? "GOD (Games on Demand)" : "XEX (Extracted Files)");

    dprintf("%s", outputTextBuffer);
}

static enum DownloadType ShowDownloadTypeMenu(const std::vector<GameData> &gamesInfo)
{
    int selected = 0;
    WORD previousButtons = 0;
    int previousDirection = 0;
    DWORD nextRepeatTick = 0;

    RenderDownloadTypeMenu(selected, gamesInfo);
    InitializeMenuInput(&previousButtons, &previousDirection, &nextRepeatTick);

    XINPUT_STATE state;

    while (true)
    {
        ZeroMemory(&state, sizeof(state));

        if (XInputGetState(0, &state) != ERROR_SUCCESS)
        {
            Sleep(50);
            continue;
        }

        WORD buttons = state.Gamepad.wButtons;
        WORD pressed = buttons & ~previousButtons;
        int direction = GetVerticalNavigationDirection(state);

        if (pressed & XINPUT_GAMEPAD_A)
        {
            enum DownloadType selectedType = GetDownloadTypeFromIndex(selected);
            if (selectedType != DOWNLOAD_QUEUE || !gamesInfo.empty())
                return selectedType;
        }

        if (pressed & XINPUT_GAMEPAD_Y) { setGodFormatEnabled(!isGodFormatEnabled()); RenderDownloadTypeMenu(selected, gamesInfo); }

        if (pressed & XINPUT_GAMEPAD_B)
            return (enum DownloadType)0;

        bool moved = ShouldMoveSelection(direction, &previousDirection, &nextRepeatTick);
        if (moved)
            selected += direction;

        if (selected < 0)
            selected = 0;

        if (selected >= 8)
            selected = 7;

        if (moved)
            RenderDownloadTypeMenu(selected, gamesInfo);

        previousButtons = buttons;
        Sleep(50);
    }
}

static void RenderCustomSourcesMenu(const std::vector<CustomSourceEntry> &sources, int selected)
{
    char outputTextBuffer[TEXTBUFFER_SIZE] = " ";
    ClearConsoleOnNextPrint();
    _snprintf(outputTextBuffer, TEXTBUFFER_SIZE, "Custom Sources (game:\\CustomSources.txt)\n\n");

    if (sources.empty())
    {
        _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer),
                  "  No active sources found in game:\\CustomSources.txt\n"
                  "  Add an @ ... @@ block with MenuItemName and WebAddress entries.\n\n"
                  "\x8D" "B: Back\x9D\n");
    }
    else
    {
        for (size_t i = 0; i < sources.size(); ++i)
        {
            const CustomSourceEntry &s = sources[i];
            if ((int)i == selected)
            {
                _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer),
                          "\x8F> %s [%s] (%u repo%s)\x9D\n",
                          s.menuItemName.c_str(),
                          s.targetConsoleType.empty() ? "Custom" : s.targetConsoleType.c_str(),
                          (unsigned int)s.archiveOrgIds.size(),
                          s.archiveOrgIds.size() == 1 ? "" : "s");
            }
            else
            {
                _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer),
                          "  %s [%s] (%u repo%s)\n",
                          s.menuItemName.c_str(),
                          s.targetConsoleType.empty() ? "Custom" : s.targetConsoleType.c_str(),
                          (unsigned int)s.archiveOrgIds.size(),
                          s.archiveOrgIds.size() == 1 ? "" : "s");
            }
        }
        if (selected >= 0 && selected < (int)sources.size())
        {
            const CustomSourceEntry &cur = sources[selected];
            _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer),
                      "\nDest: %s\n",
                      cur.targetExtractionPath.empty() ? "Hdd:\\ROMS" : cur.targetExtractionPath.c_str());
        }
        _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer),
                  "\n\x81" "A: Search Source\x9D" "   \x8D" "B: Back\x9D\n");
    }

    dprintf("%s", outputTextBuffer);
}

static int ShowCustomSourcesMenu(const std::vector<CustomSourceEntry> &sources)
{
    int selected = 0;
    WORD previousButtons = 0;
    int previousDirection = 0;
    DWORD nextRepeatTick = 0;

    RenderCustomSourcesMenu(sources, selected);
    InitializeMenuInput(&previousButtons, &previousDirection, &nextRepeatTick);

    XINPUT_STATE state;
    while (true)
    {
        ZeroMemory(&state, sizeof(state));
        if (XInputGetState(0, &state) != ERROR_SUCCESS)
        {
            Sleep(50);
            continue;
        }

        WORD buttons = state.Gamepad.wButtons;
        WORD pressed = buttons & ~previousButtons;
        int direction = GetVerticalNavigationDirection(state);

        if (pressed & XINPUT_GAMEPAD_B)
        {
            WaitForControllerButtonsRelease();
            return -1;
        }

        if ((pressed & XINPUT_GAMEPAD_A) && !sources.empty())
        {
            WaitForControllerButtonsRelease();
            return selected;
        }

        if (!sources.empty())
        {
            bool moved = ShouldMoveSelection(direction, &previousDirection, &nextRepeatTick);
            if (moved)
            {
                selected += direction;
                if (selected < 0) selected = 0;
                if (selected >= (int)sources.size()) selected = (int)sources.size() - 1;
                RenderCustomSourcesMenu(sources, selected);
            }
        }

        previousButtons = buttons;
        Sleep(50);
    }
}

enum SearchResultAction
{
    SEARCH_RESULT_CANCEL,
    SEARCH_RESULT_DOWNLOAD_NOW,
    SEARCH_RESULT_ADD_TO_QUEUE
};

struct SearchResultSelection
{
    std::vector<int> indices;
    SearchResultAction action;
};

static SearchResultSelection MakeSearchResultSelection(
    int index,
    SearchResultAction action)
{
    SearchResultSelection selection;
    selection.action = action;
    if (index >= 0)
        selection.indices.push_back(index);
    return selection;
}

static SearchResultSelection MakeSearchResultMultiSelection(
    const std::vector<int> &indices,
    SearchResultAction action)
{
    SearchResultSelection selection;
    selection.action = action;
    selection.indices = indices;
    return selection;
}

static int CountMarkedResults(const std::vector<char> &checked)
{
    int count = 0;
    for (size_t i = 0; i < checked.size(); ++i)
        if (checked[i])
            ++count;
    return count;
}

static std::vector<int> CollectMarkedResults(
    const std::vector<char> &checked,
    int fallbackIndex)
{
    std::vector<int> indices;
    for (size_t i = 0; i < checked.size(); ++i)
        if (checked[i])
            indices.push_back((int)i);
    if (indices.empty() && fallbackIndex >= 0)
        indices.push_back(fallbackIndex);
    return indices;
}

static void RenderSearchResults(const std::vector<GameEntry> &list, int selected, int scroll, const std::vector<char> &checked, int markedCount)
{
    const int visibleRows = 20;
    char outputTextBuffer[TEXTBUFFER_SIZE] = " ";

    ClearConsoleOnNextPrint();
    if (markedCount > 0)
        _snprintf(outputTextBuffer, TEXTBUFFER_SIZE - strlen(outputTextBuffer), "%c%cSearch results (%d marked)\n\n",
                  ATG::LINE_COLOR_TAG, ATG::LINE_COLOR_YELLOW, markedCount);
    else
        _snprintf(outputTextBuffer, TEXTBUFFER_SIZE - strlen(outputTextBuffer), "Search results\n\n");

    if (list.empty())
    {
        _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "No games found.\n\n");
        _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "B: Back\n");
        dprintf("%s", outputTextBuffer);
        return;
    }

    for (int row = 0; row < visibleRows; ++row)
    {
        int index = scroll + row;
        if (index >= (int)list.size())
            break;

        bool isMarked = (index >= 0 && index < (int)checked.size() && checked[index]);
        char marked = isMarked ? 'x' : ' ';
        if (index == selected)
        {
            _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "\x8F> %2d. [%c] %.200s\x9D\n",
                      index + 1,
                      marked,
                      list[index].name.c_str());
        }
        else
        {
            int lineColor = isMarked ? ATG::LINE_COLOR_YELLOW : ATG::LINE_COLOR_DEFAULT;
            _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "%c%c  %2d. [%c] %.200s\n",
                      ATG::LINE_COLOR_TAG, lineColor,
                      index + 1,
                      marked,
                      list[index].name.c_str());
        }
    }

    _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "\n\x8F" "X: Mark/Unmark\x9D" "   Y: Queue%s   A: Download Now   B: Back\nD-Pad/Left Stick: Move   LB/RB: Page\n",
              markedCount > 0 ? " Marked" : "");

    dprintf("%s", outputTextBuffer); // draw in one go to prevent flickering
}

static SearchResultSelection ShowSearchResultsUI(const std::vector<GameEntry> &list)
{
    std::vector<char> checked(list.size(), 0);
    int markedCount = 0;

    if (list.empty())
    {
        RenderSearchResults(list, 0, 0, checked, markedCount);

        while (true)
        {
            XINPUT_STATE state;
            ZeroMemory(&state, sizeof(state));

            if (XInputGetState(0, &state) == ERROR_SUCCESS &&
                (state.Gamepad.wButtons & XINPUT_GAMEPAD_B))
            {
                return MakeSearchResultSelection(-1, SEARCH_RESULT_CANCEL);
            }

            Sleep(50);
        }
    }

    const int visibleRows = 20;
    int selected = 0;
    int scroll = 0;
    WORD previousButtons = 0;
    int previousDirection = 0;
    DWORD nextRepeatTick = 0;

    RenderSearchResults(list, selected, scroll, checked, markedCount);
    InitializeMenuInput(&previousButtons, &previousDirection, &nextRepeatTick);

    while (true)
    {
        XINPUT_STATE state;
        ZeroMemory(&state, sizeof(state));

        if (XInputGetState(0, &state) != ERROR_SUCCESS)
        {
            Sleep(50);
            continue;
        }

        WORD buttons = state.Gamepad.wButtons;
        WORD pressed = buttons & ~previousButtons;
        int direction = GetVerticalNavigationDirection(state);

        if (pressed & XINPUT_GAMEPAD_X)
        {
            if (selected >= 0 && selected < (int)checked.size())
            {
                checked[selected] = checked[selected] ? 0 : 1;
                markedCount = CountMarkedResults(checked);
            }
            RenderSearchResults(list, selected, scroll, checked, markedCount);
            previousButtons = buttons;
            Sleep(50);
            continue;
        }

        if (pressed & XINPUT_GAMEPAD_A)
            return MakeSearchResultMultiSelection(
                CollectMarkedResults(checked, selected),
                SEARCH_RESULT_DOWNLOAD_NOW);

        if (pressed & XINPUT_GAMEPAD_Y)
            return MakeSearchResultMultiSelection(
                CollectMarkedResults(checked, selected),
                SEARCH_RESULT_ADD_TO_QUEUE);

        if (pressed & XINPUT_GAMEPAD_B)
            return MakeSearchResultSelection(-1, SEARCH_RESULT_CANCEL);

        bool moved = ShouldMoveSelection(direction, &previousDirection, &nextRepeatTick);
        if (moved)
            selected += direction;

        bool paged = false;
        if (pressed & XINPUT_GAMEPAD_LEFT_SHOULDER)
        {
            selected -= visibleRows;
            scroll -= visibleRows;
            paged = true;
        }
        if (pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER)
        {
            selected += visibleRows;
            scroll += visibleRows;
            paged = true;
        }

        if (selected < 0)
            selected = 0;

        if (selected >= (int)list.size())
            selected = (int)list.size() - 1;

        if (scroll < 0)
            scroll = 0;

        if (scroll > (int)list.size() - visibleRows && (int)list.size() - visibleRows > 0)
            scroll = (int)list.size() - visibleRows;

        if (selected < scroll)
            scroll = selected;

        if (selected >= scroll + visibleRows)
            scroll = selected - visibleRows + 1;

        if (moved || paged)
            RenderSearchResults(list, selected, scroll, checked, markedCount);

        previousButtons = buttons;

        Sleep(50);
    }
}

static void RenderMediaResults(const std::vector<MediaEntry> list, const char *gameName, int selected)
{
    char outputTextBuffer[TEXTBUFFER_SIZE] = " ";

    ClearConsoleOnNextPrint();
    _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "Choose download media\n\n");

    if (list.empty())
    {
        _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "No media IDs found.\n\n");
        _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "B: Back\n");
        return;
    }

    for (int i = 0; i < (int)list.size(); ++i)
    {
        if (i == selected)
        {
            _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "\x8F> %2d. %s Disc %s version %s\x9D\n",
                      i + 1,
                      gameName ? gameName : "Selected game",
                      list[i].disc.c_str(),
                      list[i].version.c_str());
        }
        else
        {
            _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "  %2d. %s Disc %s version %s\n",
                      i + 1,
                      gameName ? gameName : "Selected game",
                      list[i].disc.c_str(),
                      list[i].version.c_str());
        }
    }

    _snprintf(outputTextBuffer + strlen(outputTextBuffer), TEXTBUFFER_SIZE - strlen(outputTextBuffer), "\nA: Select   B: Back   D-Pad/Left Stick: Move\n");

    dprintf("%s", outputTextBuffer);
}

static int ShowMediaResultsUI(const std::vector<MediaEntry> list, const char *gameName)
{
    if (list.empty())
    {
        RenderMediaResults(list, gameName, 0);
        while (true)
        {
            XINPUT_STATE state;
            ZeroMemory(&state, sizeof(state));

            if (XInputGetState(0, &state) == ERROR_SUCCESS &&
                (state.Gamepad.wButtons & XINPUT_GAMEPAD_B))
            {
                return -1;
            }

            Sleep(50);
        }
    }

    if (list.size() == 1)
        return 0;

    int selected = 0;
    WORD previousButtons = 0;
    int previousDirection = 0;
    DWORD nextRepeatTick = 0;

    RenderMediaResults(list, gameName, selected);
    InitializeMenuInput(&previousButtons, &previousDirection, &nextRepeatTick);

    while (true)
    {
        XINPUT_STATE state;
        ZeroMemory(&state, sizeof(state));

        if (XInputGetState(0, &state) != ERROR_SUCCESS)
        {
            Sleep(50);
            continue;
        }

        WORD buttons = state.Gamepad.wButtons;
        WORD pressed = buttons & ~previousButtons;
        int direction = GetVerticalNavigationDirection(state);

        if (pressed & XINPUT_GAMEPAD_A)
            return selected;

        if (pressed & XINPUT_GAMEPAD_B)
            return -1;

        bool moved = ShouldMoveSelection(direction, &previousDirection, &nextRepeatTick);
        if (moved)
            selected += direction;

        if (selected < 0)
            selected = 0;

        if (selected >= (int)list.size())
            selected = (int)list.size() - 1;

        if (moved)
            RenderMediaResults(list, gameName, selected);

        previousButtons = buttons;

        Sleep(50);
    }
}

static void WideToCharSimple(const WCHAR *src, char *dst, DWORD dstSize)
{
    if (!dst || dstSize == 0)
        return;

    dst[0] = '\0';

    if (!src)
        return;

    DWORD i = 0;

    for (; i < dstSize - 1 && src[i] != L'\0'; ++i)
    {
        // Simple narrow conversion.
        // Characters outside 8-bit range become '?'.
        dst[i] = (src[i] <= 0xFF) ? (char)src[i] : '?';
    }

    dst[i] = '\0';
}

DWORD OpenKeyboardToString(
    DWORD userIndex,
    std::string *outputString,
    LPCWSTR title,
    LPCWSTR description,
    LPCWSTR defaultText)
{

    // XShowKeyboardUI writes WCHARs, so use a wide temp buffer.
    const DWORD MAX_KEYBOARD_CHARS = 256;
    WCHAR wideResult[MAX_KEYBOARD_CHARS];
    char finalResult[MAX_KEYBOARD_CHARS];
    ZeroMemory(wideResult, sizeof(wideResult));
    finalResult[0] = '\0';

    XOVERLAPPED overlapped;
    ZeroMemory(&overlapped, sizeof(overlapped));

    overlapped.hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    if (!overlapped.hEvent)
    {
        dprintf("CreateEvent failed\n");
        return GetLastError();
    }

    DWORD result = XShowKeyboardUI(
        userIndex,
        VKBD_LATIN_FULL | VKBD_HIGHLIGHT_TEXT,
        defaultText,
        title,
        description,
        wideResult,
        MAX_KEYBOARD_CHARS,
        &overlapped);

    if (result != ERROR_IO_PENDING)
    {
        dprintf("Keyboad Error: Failed to open keyboard\n");
        CloseHandle(overlapped.hEvent);
        return result;
    }

    // Blocking wait until the user presses Done or Cancel.
    result = XGetOverlappedResult(&overlapped, NULL, TRUE);

    DWORD extended = XGetOverlappedExtendedError(&overlapped);

    CloseHandle(overlapped.hEvent);

    if (result != ERROR_SUCCESS)
    {
        dprintf("Failed to get search string from keyboard\n");
        dprintf("XGetOverlappedResult result: %lu / 0x%08X\n", result, result);
        dprintf("Keyboard extended: %lu / 0x%08X\n", extended, extended);
        return result;
    }

    // ERROR_CANCELLED means the user backed out.
    if (extended != ERROR_SUCCESS)
    {
        dprintf("Search canceled by user\n");
        return extended;
    }

    WideToCharSimple(wideResult, finalResult, MAX_KEYBOARD_CHARS);

    outputString->assign(finalResult);

    return ERROR_SUCCESS;
}

bool isCached(const std::string path) {
    log_printf("Searching for cached file %s\n", path.c_str());
    std::ifstream file(std::string("game:\\cache\\") + path);

    if (!file.is_open()) {
        log_printf("Failed to open cache file %s.\n", path.c_str());
        return false;
    }
    file.close();

    return true;
}

bool loadCache(std::string path, char * buffer) {
    log_printf("Reading cached file %s\n", path.c_str());
    std::ifstream file(std::string("game:\\cache\\") + path);

    if (!file.is_open()) {
        log_printf("Failed to open cache file %s.\n", path.c_str());
        return false;
    }

    std::stringstream streamBuffer;
    streamBuffer << file.rdbuf(); // Read the entire file buffer into the stringstream
    
    std::string file_contents = streamBuffer.str(); // Extract the string

    strcpy(buffer, file_contents.c_str());

    file.close();

    return true;
}

bool writeCache(std::string path, const char * buffer) {
    log_printf("Writing cached file %s\n", path.c_str());

    customForceMkdir("game:\\cache\\");
    std::ofstream outFile(std::string("game:\\cache\\") + path);

    if (!outFile) {
        log_printf("Error opening %s file for writing!", path.c_str());
        return false;
    }

    outFile << buffer;

    outFile.close();

    return true;
}

bool clearCache() {
    const char CACHE_FOLDER[] = "game:\\cache";
    return deleteDirectory(CACHE_FOLDER, sizeof(CACHE_FOLDER)) == EXIT_SUCCESS;
}


int getNumURLs(const int downloadType) {
    switch (downloadType)
    {
    case ORIGINAL_XBOX:
        return sizeof(XBOX_URL_PATHS) / sizeof(XBOX_URL_PATHS[0]);
    case XBOX_360:
        return sizeof(X360_URL_PATHS) / sizeof(X360_URL_PATHS[0]);
    case XBLA:
        return sizeof(XBLA_URL_PATHS) / sizeof(XBLA_URL_PATHS[0]);
    
    default:
        return 0;
    }
}

std::string getURLbyIndex(const int downloadType, const int index) {
    switch (downloadType)
    {
    case ORIGINAL_XBOX:
        return XBOX_URL_PATHS[index];
    case XBOX_360:
        return X360_URL_PATHS[index];
    case XBLA:
        return XBLA_URL_PATHS[index];
    
    default:
        return std::string();
    }
}

static std::string NormalizeInstallMatchKey(const std::string &raw)
{
    std::string s = raw;
    size_t sl = s.find_last_of("\\/");
    if (sl != std::string::npos) s = s.substr(sl + 1);
    for (int pass = 0; pass < 2; ++pass)
    {
        size_t dot = s.find_last_of('.');
        if (dot == std::string::npos) break;
        std::string ext = s.substr(dot);
        if (_stricmp(ext.c_str(), ".zip") == 0 || _stricmp(ext.c_str(), ".iso") == 0 ||
            _stricmp(ext.c_str(), ".7z") == 0  || _stricmp(ext.c_str(), ".rar") == 0)
            s = s.substr(0, dot);
        else
            break;
    }
    size_t cut = s.find_first_of("([");
    if (cut != std::string::npos) s = s.substr(0, cut);
    while (!s.empty() && (s[s.size() - 1] == ' ' || s[s.size() - 1] == ',' || s[s.size() - 1] == '-' || s[s.size() - 1] == '_'))
        s.resize(s.size() - 1);
    if (s.size() > 5 && _stricmp(s.c_str() + s.size() - 5, ", The") == 0)
        s = "The " + s.substr(0, s.size() - 5);
    else if (s.size() > 4 && _stricmp(s.c_str() + s.size() - 4, " The") == 0)
        s = "The " + s.substr(0, s.size() - 4);
    std::string key;
    key.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i)
    {
        unsigned char c = (unsigned char)s[i];
        if (c >= 'A' && c <= 'Z') key += (char)(c - 'A' + 'a');
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) key += (char)c;
    }
    return key;
}

static bool DirHasAnyEntries(const std::string &dirPath)
{
    WIN32_FIND_DATAA fd;
    HANDLE hf = FindFirstFileA((dirPath + "\\*").c_str(), &fd);
    if (hf == INVALID_HANDLE_VALUE) return false;
    bool found = false;
    do
    {
        if (strcmp(fd.cFileName, ".") != 0 && strcmp(fd.cFileName, "..") != 0)
        {
            found = true;
            break;
        }
    } while (FindNextFileA(hf, &fd));
    FindClose(hf);
    return found;
}

static void ReadConfiguredStorePaths(std::string &outOgPath, std::string &out360Path, std::string &outContentPath)
{
    outOgPath = "Hdd:\\XGames";
    out360Path = "Hdd:\\Games";
    outContentPath = "Hdd:\\Content\\0000000000000000";
    FILE *f = fopen("game:\\settings.txt", "r");
    if (!f) return;
    char line[512];
    while (fgets(line, sizeof(line), f))
    {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n' || line[len - 1] == ' ' || line[len - 1] == '\t'))
            line[--len] = '\0';
        if (strncmp(line, "original-xbox-path: ", 20) == 0 && strlen(line + 20) >= 3)
            outOgPath = line + 20;
        else if (strncmp(line, "xbox-360-path: ", 15) == 0 && strlen(line + 15) >= 3)
            out360Path = line + 15;
        else if (strncmp(line, "xbla-path: ", 11) == 0 && strlen(line + 11) >= 3)
            outContentPath = line + 11;
    }
    fclose(f);
}

static std::string UrlDecodeBasicUI(const std::string &in)
{
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i)
    {
        if (in[i] == '%' && i + 2 < in.size())
        {
            char hex[3] = { in[i + 1], in[i + 2], '\0' };
            char *endp = NULL;
            long val = strtol(hex, &endp, 16);
            if (endp == hex + 2) { out += (char)val; i += 2; continue; }
        }
        out += in[i];
    }
    return out;
}

static bool EndsWithIC_UI(const std::string &str, const char *suffix)
{
    size_t sLen = strlen(suffix);
    if (str.size() < sLen) return false;
    size_t off = str.size() - sLen;
    for (size_t i = 0; i < sLen; ++i)
    {
        char a = str[off + i], b = suffix[i];
        if (a >= 'A' && a <= 'Z') a = (char)(a + ('a' - 'A'));
        if (b >= 'A' && b <= 'Z') b = (char)(b + ('a' - 'A'));
        if (a != b) return false;
    }
    return true;
}

static bool ContainsIC_UI(const std::string &hay, const std::string &needle)
{
    if (needle.empty()) return true;
    std::string h = hay, n = needle;
    for (size_t i = 0; i < h.size(); ++i) if (h[i] >= 'A' && h[i] <= 'Z') h[i] = (char)(h[i] + ('a' - 'A'));
    for (size_t i = 0; i < n.size(); ++i) if (n[i] >= 'A' && n[i] <= 'Z') n[i] = (char)(n[i] + ('a' - 'A'));
    return h.find(n) != std::string::npos;
}

static std::vector<GameEntry> ParseArchiveTarListingHtml(const char *html, const std::string &tarBaseUrl, const std::string &filterQuery, const std::string &metaPath, const std::vector<std::string> *extraExts)
{
    std::vector<GameEntry> results;
    if (!html || !html[0]) return results;

    const char *p = html;
    while ((p = strstr(p, "href=\"")) != NULL)
    {
        p += 6;
        const char *q = strchr(p, '"');
        if (!q) break;
        std::string href(p, (size_t)(q - p));
        p = q + 1;

        if (href.empty() || href[0] == '/' || href[0] == '?' || href[0] == '#' ||
            href.find("://") != std::string::npos || href == "../" || href[href.size() - 1] == '/')
            continue;

        std::string decoded = UrlDecodeBasicUI(href);
        size_t slash = decoded.find_last_of('/');
        std::string displayName = (slash != std::string::npos) ? decoded.substr(slash + 1) : decoded;
        if (displayName.empty()) continue;
        if (!ContainsIC_UI(displayName, filterQuery)) continue;

        std::string fmt;
        if (EndsWithIC_UI(displayName, ".zip")) fmt = "ZIP";
        else if (EndsWithIC_UI(displayName, ".7z")) fmt = "7Z";
        else if (EndsWithIC_UI(displayName, ".rar")) fmt = "RAR";
        else if (extraExts && !extraExts->empty())
        {
            for (size_t ei = 0; ei < extraExts->size(); ++ei)
            {
                if (EndsWithIC_UI(displayName, (*extraExts)[ei].c_str())) { fmt = "RAW"; break; }
            }
        }
        else
        {
            // Allow common ROM/image files directly inside .tar when no ext filter is set
            fmt = "RAW";
        }
        if (fmt.empty()) continue;

        GameEntry ge;
        ge.name = displayName;
        ge.downloadURL = tarBaseUrl + href;
        ge.fileFormat = fmt;
        ge.metadataPath = metaPath;
        results.push_back(ge);
    }
    return results;
}

static bool CheckIfCustomSourceTitleInstalled(const std::string &gameName, const CustomSourceEntry &src, std::string &outWhere)
{
    if (src.targetExtractionPath.empty()) return false;
    std::string targetKey = NormalizeInstallMatchKey(gameName);
    if (targetKey.size() < 2) return false;

    std::string baseDir = src.targetExtractionPath;
    while (!baseDir.empty() && baseDir[baseDir.size() - 1] == '\\') baseDir.resize(baseDir.size() - 1);

    WIN32_FIND_DATAA fd;
    HANDLE hf = FindFirstFileA((baseDir + "\\*").c_str(), &fd);
    if (hf == INVALID_HANDLE_VALUE) return false;

    bool found = false;
    do
    {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
        std::string entryKey = NormalizeInstallMatchKey(fd.cFileName);
        if (entryKey.size() < 2) continue;

        bool matched = (entryKey == targetKey) ||
                       (entryKey.size() >= 18 && targetKey.size() > entryKey.size() && targetKey.compare(0, entryKey.size(), entryKey) == 0);
        if (!matched) continue;

        std::string fullPath = baseDir + "\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            if (DirHasAnyEntries(fullPath))
            {
                outWhere = "Custom Folder: " + fullPath;
                found = true;
                break;
            }
        }
        else
        {
            outWhere = "Custom File: " + fullPath;
            found = true;
            break;
        }
    } while (FindNextFileA(hf, &fd));

    FindClose(hf);
    return found;
}

static bool CheckIfTitleAlreadyInstalled(const std::string &gameName, int downloadType, std::string &outWhere)
{
    std::string targetKey = NormalizeInstallMatchKey(gameName);
    if (targetKey.size() < 2) return false;

    std::string ogPath, x360Path, contentPath;
    ReadConfiguredStorePaths(ogPath, x360Path, contentPath);

    // 1. Check extracted folder installation
    std::string folderBase = (downloadType == ORIGINAL_XBOX) ? ogPath : ((downloadType == XBOX_360) ? x360Path : "");
    if (!folderBase.empty())
    {
        while (!folderBase.empty() && folderBase[folderBase.size() - 1] == '\\') folderBase.resize(folderBase.size() - 1);
        WIN32_FIND_DATAA fd;
        HANDLE hf = FindFirstFileA((folderBase + "\\*").c_str(), &fd);
        if (hf != INVALID_HANDLE_VALUE)
        {
            do
            {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
                if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
                if (NormalizeInstallMatchKey(fd.cFileName) == targetKey)
                {
                    std::string fullDir = folderBase + "\\" + fd.cFileName;
                    if (DirHasAnyEntries(fullDir))
                    {
                        FindClose(hf);
                        outWhere = "Folder: " + fullDir;
                        return true;
                    }
                }
            } while (FindNextFileA(hf, &fd));
            FindClose(hf);
        }
    }

    // 2. Check GOD / XBLA installation via baked 4,244-title DB (Title ID match)
    std::vector<std::string> contentRoots;
    if (!contentPath.empty())
    {
        std::string cp = contentPath;
        while (!cp.empty() && cp[cp.size() - 1] == '\\') cp.resize(cp.size() - 1);
        contentRoots.push_back(cp);
    }
    if (contentRoots.empty() || _stricmp(contentRoots[0].c_str(), "Hdd:\\Content\\0000000000000000") != 0)
        contentRoots.push_back("Hdd:\\Content\\0000000000000000");

    const char *subTypes[3] = { "00007000", "00005000", "000D0000" };
    for (unsigned int i = 0; i < kTitleDbCount; ++i)
    {
        if (NormalizeInstallMatchKey(kTitleDb[i].name) != targetKey) continue;
        char tidHex[16];
        _snprintf(tidHex, sizeof(tidHex), "%08X", kTitleDb[i].tid);
        for (size_t r = 0; r < contentRoots.size(); ++r)
        {
            for (int st = 0; st < 3; ++st)
            {
                std::string checkDir = contentRoots[r] + "\\" + tidHex + "\\" + subTypes[st];
                if (DirHasAnyEntries(checkDir))
                {
                    outWhere = std::string((st == 2) ? "XBLA [" : "GOD [") + tidHex + "] (" + checkDir + ")";
                    return true;
                }
            }
        }
    }

    // 3. Fallback: scan installed GOD 44KB headers' 0x411 DisplayName for titles not in DB
    for (size_t r = 0; r < contentRoots.size(); ++r)
    {
        WIN32_FIND_DATAA tfd;
        HANDLE th = FindFirstFileA((contentRoots[r] + "\\*").c_str(), &tfd);
        if (th == INVALID_HANDLE_VALUE) continue;
        do
        {
            if (!(tfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
            if (strlen(tfd.cFileName) != 8) continue;
            for (int st = 0; st < 2; ++st)
            {
                std::string subDir = contentRoots[r] + "\\" + tfd.cFileName + "\\" + subTypes[st];
                WIN32_FIND_DATAA hfd;
                HANDLE hh = FindFirstFileA((subDir + "\\*").c_str(), &hfd);
                if (hh == INVALID_HANDLE_VALUE) continue;
                do
                {
                    if (hfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                    if (hfd.nFileSizeHigh != 0 || (hfd.nFileSizeLow != 0xB000 && hfd.nFileSizeLow != 0xA000)) continue;
                    std::string hdrFile = subDir + "\\" + hfd.cFileName;
                    FILE *hf = fopen(hdrFile.c_str(), "rb");
                    if (hf)
                    {
                        unsigned char buf[0x500];
                        size_t rd = fread(buf, 1, sizeof(buf), hf);
                        fclose(hf);
                        if (rd >= 0x491 && (memcmp(buf, "LIVE", 4) == 0 || memcmp(buf, "CON ", 4) == 0 || memcmp(buf, "PIRS", 4) == 0))
                        {
                            std::string disp;
                            for (int k = 0; k < 63; ++k)
                            {
                                unsigned short ch = ((unsigned short)buf[0x411 + k * 2] << 8) | (unsigned short)buf[0x411 + k * 2 + 1];
                                if (ch == 0) break;
                                if (ch >= 32 && ch < 127) disp += (char)ch;
                            }
                            if (NormalizeInstallMatchKey(disp) == targetKey)
                            {
                                FindClose(hh);
                                FindClose(th);
                                outWhere = std::string("GOD [") + tfd.cFileName + "] (" + disp + ")";
                                return true;
                            }
                        }
                    }
                } while (FindNextFileA(hh, &hfd));
                FindClose(hh);
            }
        } while (FindNextFileA(th, &tfd));
        FindClose(th);
    }

    return false;
}

static bool PromptAlreadyInstalledConfirm(const char *gameName, const char *whereInstalled)
{
    XINPUT_STATE st;
    for (;;)
    {
        ZeroMemory(&st, sizeof(st));
        if (XInputGetState(0, &st) != ERROR_SUCCESS || st.Gamepad.wButtons == 0) break;
        Sleep(25);
    }

    ClearConsole();
    dprintf("\x82======================================================\x9D\n");
    dprintf("\x82  TITLE ALREADY INSTALLED\x9D\n");
    dprintf("\x82======================================================\x9D\n\n");
    dprintf("  Title : \x83%s\x9D\n", gameName ? gameName : "Unknown");
    dprintf("  Found : \x90%s\x9D\n\n", whereInstalled ? whereInstalled : "Installed");
    dprintf("  This title appears to already be installed on your console.\n\n");
    dprintf("  \x81[A]\x9D Queue Anyway (Overwrite / Reinstall)\n");
    dprintf("  \x8D[B]\x9D Skip (Keep Existing Installation)\n");

    WORD prev = 0;
    for (;;)
    {
        ZeroMemory(&st, sizeof(st));
        WORD btn = (XInputGetState(0, &st) == ERROR_SUCCESS) ? st.Gamepad.wButtons : 0;
        WORD prs = btn & ~prev;
        prev = btn;
        if (prs & XINPUT_GAMEPAD_A)
        {
            while (XInputGetState(0, &st) == ERROR_SUCCESS && st.Gamepad.wButtons != 0) Sleep(25);
            return true;
        }
        if (prs & XINPUT_GAMEPAD_B)
        {
            while (XInputGetState(0, &st) == ERROR_SUCCESS && st.Gamepad.wButtons != 0) Sleep(25);
            return false;
        }
        Sleep(30);
    }
}

std::vector<GameData> showUI(const std::vector<GameData> *initialQueue, bool *outDownloadNowPriority, std::vector<GameData> *outQueuedNormal)
{
    if (outDownloadNowPriority) *outDownloadNowPriority = false;
    if (outQueuedNormal) outQueuedNormal->clear();
    Sleep(1000);

    // IA_login();

    // return std::vector<GameData>(); // REMOVE ME, this is for testing

    std::vector<GameData> gamesInfo;
    if (initialQueue && !initialQueue->empty())
        gamesInfo = *initialQueue;

main_UI_loop_start:
    Sleep(250);

    while (true)
    {
        if(getAuthCookie().empty() && !S3KeysExists()) {
            dprintf("\nTo use X-Store, you must login to an Internet Archive account. Creating an account is completely free! \n"
                    "\nAlternatively, you can put your Internet Archive S3 keys in ArchiveOrgKeys.txt, \nas described in the setup instructions on GitHub (https://github.com/951261/X-Store) \n\nPress A to continue\n");
            
            XINPUT_STATE state;
            bool is_A_pressed = false;
            while (!is_A_pressed)
            {
                ZeroMemory(&state, sizeof(state));
                if (XInputGetState(0, &state) == ERROR_SUCCESS && state.Gamepad.wButtons & XINPUT_GAMEPAD_A)
                    is_A_pressed = true;

                Sleep(10);
            }

            if(IA_login()) {
                dprintf("Login succeeded! Press A to continue\n");
            } else {
                dprintf("Login failed! Press A to continue\n");
            }

            is_A_pressed = false;
            while (!is_A_pressed)
            {
                ZeroMemory(&state, sizeof(state));
                if (XInputGetState(0, &state) == ERROR_SUCCESS && state.Gamepad.wButtons & XINPUT_GAMEPAD_A)
                    is_A_pressed = true;

                Sleep(10);
            }

            continue;
        }

        WaitForControllerButtonsRelease();
        enum DownloadType downloadType = ShowDownloadTypeMenu(gamesInfo);
        if (!downloadType)
            return std::vector<GameData>();

        if (downloadType == DOWNLOAD_QUEUE)
            return gamesInfo;

        if (downloadType == SCREENSAVER_SETTINGS)
        {
            ShowXStoreScreensaverMenu();
            continue;
        }

        if (downloadType == LOCAL_TO_GOD)
        {
            GameData localGame;
            ZeroMemory(&localGame, sizeof(localGame));
            if (ShowLocalGodBrowser(localGame))
            {
                gamesInfo.push_back(localGame);
                ClearConsole();
                dprintf("Queued local GOD conversion: %s\n", localGame.selectedGameName);
                Sleep(700);
            }
            continue;
        }

        if (downloadType == AUTO_UPDATE)
        {
            clearCache();
            if (runUpdate() != EXIT_FAILURE)
                dprintf("Update Succeeded!\n");
            Sleep(500);
            continue;
        }

        if (downloadType == IA_LOGIN) {
            if(IA_login()) {
                dprintf("Login succeeded!\n");
            } else {
                dprintf("Login failed!\n");
            }

            Sleep(1800);
            continue;
        }

        CustomSourceEntry activeCustomSource;
        bool hasCustomSource = false;
        if (downloadType == CUSTOM_SOURCE)
        {
            std::vector<CustomSourceEntry> customSources = LoadCustomSourcesFromFile();
            WaitForControllerButtonsRelease();
            int csIdx = ShowCustomSourcesMenu(customSources);
            if (csIdx < 0 || csIdx >= (int)customSources.size())
                continue;
            activeCustomSource = customSources[csIdx];
            hasCustomSource = true;
        }

        unsigned long long outputBufferSize = HTML_BUFFER_CAPACITY;
        char *buffer = (char *)malloc(outputBufferSize);
        if (!buffer)
        {
            dprintf("Malloc failed\n");
            return std::vector<GameData>();
        }

        std::string gameSearchString;
        DWORD keyboardResult = OpenKeyboardToString(
            XUSER_INDEX_ANY,
            &gameSearchString,
            L"Search for a game",
            L"Search for a game here",
            L"");
        if (keyboardResult != ERROR_SUCCESS || gameSearchString.empty())
        {
            free(buffer);
            continue;
        }

        const std::string searchURL = XBLA_DOWNLOAD_BASE_URL "/metadata";

        if (downloadType != ORIGINAL_XBOX && downloadType != XBOX_360 && downloadType != XBLA && downloadType != CUSTOM_SOURCE) {
            dprintf("ERROR: Unrecognised download type\n");
            free(buffer);
            continue;
        }

        std::vector<GameEntry> list;
        int totalRepos = hasCustomSource ? (int)activeCustomSource.archiveOrgIds.size() : getNumURLs(downloadType);

        for (int i = 0; i < totalRepos; i++) {
            std::string path = hasCustomSource ? activeCustomSource.archiveOrgIds[i] : getURLbyIndex(downloadType, i);

            // Direct bundle (.zip/, .tar/) or open web directory URL ending with '/'
            bool isDirectDirUrl = (path.size() > 8 &&
                                   (path.compare(0, 7, "http://") == 0 || path.compare(0, 8, "https://") == 0) &&
                                   path[path.size() - 1] == '/');
            if (isDirectDirUrl)
            {
                unsigned int h = 2166136261U;
                for (size_t k = 0; k < path.size(); ++k) { h ^= (unsigned char)path[k]; h *= 16777619U; }
                char cacheKey[32];
                _snprintf(cacheKey, sizeof(cacheKey) - 1, "dir_%08X", h);
                cacheKey[sizeof(cacheKey) - 1] = '\0';
                std::string cacheName(cacheKey);

                if (!(isCached(cacheName) && loadCache(cacheName, buffer)))
                {
                    outputBufferSize = HTML_BUFFER_CAPACITY;
                    if (downloadFileHTTPS(path, "", buffer, &outputBufferSize, false, dprintf) != 200)
                    {
                        dprintf("Download bundle/directory listing failed (%s).\n", path.c_str());
                        continue;
                    }
                    writeCache(cacheName, buffer);
                }

                std::vector<GameEntry> newList = ParseArchiveTarListingHtml(
                    buffer, path, gameSearchString, path,
                    hasCustomSource ? &activeCustomSource.targetExtensions : NULL);
                list.insert(list.end(), newList.begin(), newList.end());
                log_printf("Directory/bundle parsed succesfully, %d search results\n", list.size());
                continue;
            }

            if(!(isCached(path) && loadCache(path, buffer))) {

                outputBufferSize = HTML_BUFFER_CAPACITY; // reset outputBufferSize
                if (downloadFileHTTPS(searchURL + std::string("/") + path, "", buffer, &outputBufferSize, false, dprintf) != 200)
                {
                    dprintf("Download game list failed (%s).\n", path.c_str());
                    if (hasCustomSource) continue; // try remaining custom repos
                    free(buffer);
                    Sleep(500);
                    goto main_UI_loop_start;
                }

                writeCache(path, buffer);
            }

            char buff_tmp[105] = "";

            strncpy(buff_tmp, buffer, 100);
            buff_tmp[100] = '\0';

            log_printf("\n\nFirst 300 chars of JSON data: %s\n", buff_tmp);

            log_printf("Parsing JSON search results into a list\n");

            std::vector<GameEntry> newList = parse_JSON_search_results(
                buffer,
                gameSearchString,
                path,
                hasCustomSource ? &activeCustomSource.targetExtensions : NULL);
            list.insert(list.end(), newList.begin(), newList.end());

            log_printf("JSON parsed succesfully, %d search results\n", list.size());
        }

        SearchResultSelection searchSelection = ShowSearchResultsUI(list);
        if (searchSelection.action == SEARCH_RESULT_CANCEL || searchSelection.indices.empty())
        {
            log_printf("Failed to get search result selection from user\n");
            free(buffer);
            continue;
        }

        // If user selected a [TAR] archive, browse its contents on Archive.org without downloading the whole tarball!
        if (searchSelection.indices.size() == 1)
        {
            int firstIdx = searchSelection.indices[0];
            if (firstIdx >= 0 && firstIdx < (int)list.size() && list[firstIdx].fileFormat == "TAR_DIR")
            {
                std::string tarUrl = list[firstIdx].downloadURL;
                std::string tarMeta = list[firstIdx].metadataPath;
                ClearConsole();
                dprintf("Fetching .tar directory listing from Archive.org...\n%s\n", tarUrl.c_str());
                outputBufferSize = HTML_BUFFER_CAPACITY;
                int httpCode = downloadFileHTTPS(tarUrl, "", buffer, &outputBufferSize, false, dprintf);
                if (httpCode != 200)
                {
                    dprintf("Failed to fetch .tar listing (HTTP %d).\n", httpCode);
                    Sleep(1200);
                    free(buffer);
                    continue;
                }
                std::string tarFilter;
                OpenKeyboardToString(
                    XUSER_INDEX_ANY,
                    &tarFilter,
                    L"Filter inside .tar (blank = all)",
                    L"Type game name or leave blank",
                    L"");
                std::vector<GameEntry> tarList = ParseArchiveTarListingHtml(
                    buffer, tarUrl, tarFilter, tarMeta,
                    hasCustomSource ? &activeCustomSource.targetExtensions : NULL);
                if (tarList.empty())
                {
                    ClearConsole();
                    dprintf("No matching files found inside .tar archive.\n");
                    Sleep(1200);
                    free(buffer);
                    continue;
                }
                list = tarList;
                searchSelection = ShowSearchResultsUI(list);
                if (searchSelection.action == SEARCH_RESULT_CANCEL || searchSelection.indices.empty())
                {
                    free(buffer);
                    continue;
                }
            }
        }

        bool downloadImmediately =
            searchSelection.action == SEARCH_RESULT_DOWNLOAD_NOW;

        std::vector<GameData> nowItems;
        size_t addedCount = 0;
        for (size_t s = 0; s < searchSelection.indices.size(); ++s)
        {
            int selected = searchSelection.indices[s];
            if (selected < 0 || selected >= (int)list.size())
                continue;

            std::string existingWhere;
            bool alreadyInstalled = false;
            if (!hasCustomSource || IsXboxConsoleTypeCS(activeCustomSource.targetConsoleType))
                alreadyInstalled = CheckIfTitleAlreadyInstalled(list[selected].name, downloadType, existingWhere);
            else
                alreadyInstalled = CheckIfCustomSourceTitleInstalled(list[selected].name, activeCustomSource, existingWhere);

            if (!alreadyInstalled)
            {
                extern bool IsInDownloadedHistory(const char *url, const char *gameName, std::string &outWhere);
                alreadyInstalled = IsInDownloadedHistory(list[selected].downloadURL.c_str(), list[selected].name.c_str(), existingWhere);
            }

            if (alreadyInstalled)
            {
                if (!PromptAlreadyInstalledConfirm(list[selected].name.c_str(), existingWhere.c_str()))
                    continue;
            }

            std::string finalDownloadURL = list[selected].downloadURL.c_str();

            GameData gameData;
            ZeroMemory(&gameData, sizeof(gameData));
            gameData.downloadType = downloadType;
            gameData.convertToGod = hasCustomSource
                                        ? (IsXboxConsoleTypeCS(activeCustomSource.targetConsoleType) ? isGodFormatEnabled() : false)
                                        : isGodFormatEnabled();
            strncpy(gameData.fileFormat, list[selected].fileFormat.c_str(), sizeof(gameData.fileFormat) - 1);
            strncpy(gameData.selectedGameName, list[selected].name.c_str(), sizeof(gameData.selectedGameName) - 1);
            strncpy(gameData.selectedGameURL, finalDownloadURL.c_str(), sizeof(gameData.selectedGameURL) - 1);
            if (hasCustomSource)
            {
                strncpy(gameData.outputFolder, activeCustomSource.targetExtractionPath.c_str(), sizeof(gameData.outputFolder) - 1);
                strncpy(gameData.customConsoleType, activeCustomSource.targetConsoleType.c_str(), sizeof(gameData.customConsoleType) - 1);
                std::string joinedExts;
                for (size_t ei = 0; ei < activeCustomSource.targetExtensions.size(); ++ei)
                {
                    if (ei > 0) joinedExts += ",";
                    joinedExts += activeCustomSource.targetExtensions[ei];
                }
                strncpy(gameData.customTargetExts, joinedExts.c_str(), sizeof(gameData.customTargetExts) - 1);
                gameData.customUseSubfolder = activeCustomSource.useSubfolder;
            }

            if (downloadImmediately)
                nowItems.push_back(gameData);
            else
                gamesInfo.push_back(gameData);
            addedCount++;
        }

        ClearConsole();
        if (addedCount == 0)
        {
            dprintf("Skipped already-installed title(s).\n");
            free(buffer);
            Sleep(600);
            continue;
        }
        else if (addedCount == 1)
        {
            dprintf(downloadImmediately
                        ? "Adding %s to Priority Queue...\n"
                        : "Queued %s\n",
                    downloadImmediately ? nowItems.back().selectedGameName : gamesInfo.back().selectedGameName);
        }
        else
        {
            dprintf(downloadImmediately
                        ? "Adding %u games to Priority Queue...\n"
                        : "Queued %u games\n",
                    (unsigned int)addedCount);
        }

        free(buffer);

        if (downloadImmediately)
        {
            if (outDownloadNowPriority) *outDownloadNowPriority = true;
            if (outQueuedNormal && !gamesInfo.empty()) *outQueuedNormal = gamesInfo;
            return nowItems;
        }

        Sleep(500);
    }
}

