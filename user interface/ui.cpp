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
        return AUTO_UPDATE;

    case 4:
        return DOWNLOAD_QUEUE;

    case 5:
        return IA_LOGIN;

    case 6:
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

static void WaitForControllerButtonsRelease()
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

static int GetVerticalNavigationDirection(const XINPUT_STATE &state)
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

    for (int i = 0; i < 6; ++i)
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

        if (selected >= 6)
            selected = 5;

        if (moved)
            RenderDownloadTypeMenu(selected, gamesInfo);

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

std::vector<GameData> showUI(const std::vector<GameData> *initialQueue, bool *outDownloadNowPriority)
{
    if (outDownloadNowPriority) *outDownloadNowPriority = false;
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

        if (downloadType != ORIGINAL_XBOX && downloadType != XBOX_360 && downloadType != XBLA) {
            dprintf("ERROR: Unrecognised download type\n");
            free(buffer);
            continue;
        }

        std::vector<GameEntry> list;

		for (int i = 0; i < getNumURLs(downloadType); i++) {
			std::string path = getURLbyIndex(downloadType, i);

            if(!(isCached(path) && loadCache(path, buffer))) {

                outputBufferSize = HTML_BUFFER_CAPACITY; // reset outputBufferSize
                if (downloadFileHTTPS(searchURL + std::string("/") + path, "", buffer, &outputBufferSize, false, dprintf) != 200)
                {
                    dprintf("Download game list failed.\n");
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

            std::vector<GameEntry> newList = parse_JSON_search_results(buffer, gameSearchString, path);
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

        bool downloadImmediately =
            searchSelection.action == SEARCH_RESULT_DOWNLOAD_NOW;

        if (downloadImmediately)
        {
            if (outDownloadNowPriority && initialQueue && !initialQueue->empty())
                *outDownloadNowPriority = true;
            gamesInfo.clear();
        }

        for (size_t s = 0; s < searchSelection.indices.size(); ++s)
        {
            int selected = searchSelection.indices[s];
            if (selected < 0 || selected >= (int)list.size())
                continue;

            std::string finalDownloadURL = list[selected].downloadURL.c_str();

            GameData gameData;
            ZeroMemory(&gameData, sizeof(gameData));
            gameData.downloadType = downloadType;
            gameData.convertToGod = isGodFormatEnabled();
            strncpy(gameData.fileFormat, list[selected].fileFormat.c_str(), sizeof(gameData.fileFormat) - 1);
            strncpy(gameData.selectedGameName, list[selected].name.c_str(), sizeof(gameData.selectedGameName) - 1);
            strncpy(gameData.selectedGameURL, finalDownloadURL.c_str(), sizeof(gameData.selectedGameURL) - 1);

            gamesInfo.push_back(gameData);
        }

        ClearConsole();
        if (searchSelection.indices.size() == 1 && searchSelection.indices[0] >= 0 && searchSelection.indices[0] < (int)list.size())
        {
            dprintf(downloadImmediately
                        ? "Preparing to download %s\n"
                        : "Queued %s\n",
                    list[searchSelection.indices[0]].name.c_str());
        }
        else
        {
            dprintf(downloadImmediately
                        ? "Preparing to download %u games\n"
                        : "Queued %u games\n",
                    (unsigned int)searchSelection.indices.size());
        }

        free(buffer);

        if (downloadImmediately)
            return gamesInfo;

        Sleep(500);
    }
}

