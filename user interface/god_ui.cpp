#include "god_ui.h"

#include <xtl.h>
#include <algorithm>
#include <stdio.h>
#include <string>
#include <vector>

#include "OutputConsole.h"
#include "win32/dirent.h"

#define GOD_MODE_CFG "game:\\god_mode.cfg"

bool isGodFormatEnabled()
{
    FILE *f = fopen(GOD_MODE_CFG, "r");
    if (!f) return false;
    int val = 0;
    fscanf(f, "%d", &val);
    fclose(f);
    return val == 1;
}

void setGodFormatEnabled(bool enabled)
{
    FILE *f = fopen(GOD_MODE_CFG, "w");
    if (!f) return;
    fprintf(f, "%d\n", enabled ? 1 : 0);
    fclose(f);
}

static bool PromptDeleteSourceAfterGod(const char *name)
{
    WaitForControllerButtonsRelease();
    ClearConsole();
    dprintf("Convert to GOD: %s\n\n", name);
    dprintf("Delete original source files after successful conversion?\n\n");
    dprintf("  A: Yes (Free up space after converting)\n");
    dprintf("  B: No  (Keep original ISO / extracted folder)\n");

    XINPUT_STATE st;
    while (true)
    {
        ZeroMemory(&st, sizeof(st));
        if (XInputGetState(0, &st) == ERROR_SUCCESS)
        {
            if (st.Gamepad.wButtons & XINPUT_GAMEPAD_A) { WaitForControllerButtonsRelease(); return true; }
            if (st.Gamepad.wButtons & XINPUT_GAMEPAD_B) { WaitForControllerButtonsRelease(); return false; }
        }
        Sleep(50);
    }
}

bool ShowLocalGodBrowser(GameData &outGame)
{
    std::vector<std::string> pathStack;
    std::vector<std::string> labels, fullPaths;
    std::vector<bool> isDirList;
    bool dirDirty = true;
    int selected = 0;
    WORD prevButtons = 0;
    DWORD nextNavTick = 0;

    while (true)
    {
        if (dirDirty)
        {
            labels.clear(); fullPaths.clear(); isDirList.clear();
            if (pathStack.empty())
            {
                const char *roots[] = { "Hdd:\\", "Usb0:\\", "Usb1:\\" };
                for (int r = 0; r < 3; ++r) {
                    DIR *d = opendir(roots[r]);
                    if (d) {
                        closedir(d);
                        labels.push_back(std::string("[DRIVE] ") + roots[r]);
                        fullPaths.push_back(roots[r]);
                        isDirList.push_back(true);
                    }
                }
            }
            else
            {
                std::string cur = pathStack.back();
                DIR *d = opendir(cur.c_str());
                if (d) {
                    struct dirent *ent;
                    while ((ent = readdir(d)) != NULL) {
                        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;
                        std::string full = cur;
                        if (!full.empty() && full[full.size() - 1] != '\\') full += "\\";
                        full += ent->d_name;
                        DWORD attr = GetFileAttributesA(full.c_str());
                        bool isDir = (attr != ((DWORD)-1) && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0);
                        if (isDir) {
                            labels.push_back(std::string("[DIR] ") + ent->d_name);
                            fullPaths.push_back(full);
                            isDirList.push_back(true);
                        } else {
                            size_t len = strlen(ent->d_name);
                            if ((len > 4 && _stricmp(ent->d_name + len - 4, ".iso") == 0) ||
                                (len > 8 && _stricmp(ent->d_name + len - 8, ".iso.001") == 0)) {
                                labels.push_back(std::string("[ISO] ") + ent->d_name);
                                fullPaths.push_back(full);
                                isDirList.push_back(false);
                            }
                        }
                    }
                    closedir(d);
                }
            }
            dirDirty = false;
        }

        if (selected >= (int)labels.size()) selected = labels.empty() ? 0 : (int)labels.size() - 1;
        if (selected < 0) selected = 0;

        std::string frame = "Local Game to GOD Converter\nLocation: ";
        frame += pathStack.empty() ? "Select Storage Device" : pathStack.back();
        frame += "\n\n";
        if (labels.empty()) {
            frame += "  (No folders or .iso files found here)\n";
        } else {
            int start = selected > 12 ? selected - 12 : 0;
            int end = std::min<int>((int)labels.size(), start + 16);
            for (int i = start; i < end; ++i) {
                if (i == selected) {
                    frame += "\x8F> ";
                    frame += labels[i];
                    frame += "\x9D\n";
                } else {
                    frame += "  ";
                    frame += labels[i];
                    frame += "\n";
                }
            }
        }
        frame += "\n\x81" "A: Open Dir / Select ISO\x9D" "   \x8F" "X: Convert Highlighted Folder to GOD\x9D" "   \x8D" "B: Back\x9D" "\n";
        ClearConsoleOnNextPrint();
        dprintf("%s", frame.c_str());

        XINPUT_STATE state;
        while (true)
        {
            ZeroMemory(&state, sizeof(state));
            WORD buttons = (XInputGetState(0, &state) == ERROR_SUCCESS) ? state.Gamepad.wButtons : 0;
            WORD pressed = buttons & ~prevButtons;
            int dir = GetVerticalNavigationDirection(state);

            if (pressed & XINPUT_GAMEPAD_B)
            {
                WaitForControllerButtonsRelease();
                if (pathStack.empty()) return false;
                pathStack.pop_back(); selected = 0; dirDirty = true;
                break;
            }
            if ((pressed & XINPUT_GAMEPAD_A) && !labels.empty())
            {
                WaitForControllerButtonsRelease();
                if (isDirList[selected]) {
                    pathStack.push_back(fullPaths[selected]);
                    selected = 0; dirDirty = true;
                    break;
                } else {
                    ZeroMemory(&outGame, sizeof(outGame));
                    outGame.downloadType = LOCAL_TO_GOD;
                    outGame.convertToGod = true;
                    strncpy(outGame.selectedGameURL, fullPaths[selected].c_str(), sizeof(outGame.selectedGameURL) - 1);
                    strncpy(outGame.selectedGameName, labels[selected].c_str() + 6, sizeof(outGame.selectedGameName) - 1);
                    outGame.deleteSourceAfterGod = PromptDeleteSourceAfterGod(outGame.selectedGameName);
                    return true;
                }
            }
            if ((pressed & XINPUT_GAMEPAD_X) && !labels.empty() && isDirList[selected] && !pathStack.empty())
            {
                WaitForControllerButtonsRelease();
                ZeroMemory(&outGame, sizeof(outGame));
                outGame.downloadType = LOCAL_TO_GOD;
                outGame.convertToGod = true;
                strncpy(outGame.selectedGameURL, fullPaths[selected].c_str(), sizeof(outGame.selectedGameURL) - 1);
                strncpy(outGame.selectedGameName, labels[selected].c_str() + 6, sizeof(outGame.selectedGameName) - 1);
                outGame.deleteSourceAfterGod = PromptDeleteSourceAfterGod(outGame.selectedGameName);
                return true;
            }
            if (dir != 0 && !labels.empty())
            {
                DWORD now = GetTickCount();
                if (now >= nextNavTick) {
                    selected += dir;
                    if (selected < 0) selected = 0;
                    if (selected >= (int)labels.size()) selected = (int)labels.size() - 1;
                    nextNavTick = now + 140;
                    prevButtons = buttons;
                    break;
                }
            } else {
                nextNavTick = 0;
            }
            prevButtons = buttons;
            Sleep(40);
        }
    }
}
