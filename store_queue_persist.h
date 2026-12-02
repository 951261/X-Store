#ifndef STORE_QUEUE_PERSIST_H
#define STORE_QUEUE_PERSIST_H

#define STORE_WORK_DIR            "game:\\work"
#define STORE_QUEUE_FILE          "game:\\work\\store_queue.txt"
#define STORE_PRIORITY_WORK_DIR   "game:\\work_priority"
#define STORE_PRIORITY_QUEUE_FILE "game:\\work_priority\\store_queue.txt"

static void EnsureStoreWorkDir(bool isPriority = false)
{
    CreateDirectoryA(isPriority ? STORE_PRIORITY_WORK_DIR : STORE_WORK_DIR, NULL);
}

static void SaveStoreQueueState(const std::vector<GameData> &games, const std::vector<bool> &completed, bool isPriority = false)
{
    EnsureStoreWorkDir(isPriority);
    FILE *f = fopen(isPriority ? STORE_PRIORITY_QUEUE_FILE : STORE_QUEUE_FILE, "w");
    if (!f) return;
    for (size_t i = 0; i < games.size(); ++i)
    {
        fprintf(f, "%d\t%d\t%d\t%d\t%s\t%s\t%s\t%s\n",
                completed[i] ? 1 : 0,
                (int)games[i].downloadType,
                games[i].convertToGod ? 1 : 0,
                games[i].deleteSourceAfterGod ? 1 : 0,
                games[i].fileFormat,
                games[i].outputFolder,
                games[i].selectedGameName,
                games[i].selectedGameURL);
    }
    fflush(f);
    fclose(f);
}

static bool LoadSavedStoreQueue(std::vector<GameData> &outGames, std::vector<bool> &outCompleted, bool isPriority = false)
{
    const char *qFile = isPriority ? STORE_PRIORITY_QUEUE_FILE : STORE_QUEUE_FILE;
    FILE *f = fopen(qFile, "r");
    if (!f) return false;

    char line[2048];
    bool hasPending = false;
    while (fgets(line, 2048, f))
    {
        line[strcspn(line, "\r\n")] = '\0';
        char *parts[8] = {0};
        char *cur = line;
        int idx = 0;
        parts[idx++] = cur;
        while (*cur && idx < 8)
        {
            if (*cur == '\t') { *cur = '\0'; parts[idx++] = cur + 1; }
            cur++;
        }
        if (idx < 8) continue;

        bool done = atoi(parts[0]) == 1;
        GameData gd;
        ZeroMemory(&gd, sizeof(gd));
        gd.downloadType = (enum DownloadType)atoi(parts[1]);
        gd.convertToGod = atoi(parts[2]) == 1;
        gd.deleteSourceAfterGod = atoi(parts[3]) == 1;
        strncpy(gd.fileFormat, parts[4], sizeof(gd.fileFormat) - 1);
        strncpy(gd.outputFolder, parts[5], sizeof(gd.outputFolder) - 1);
        strncpy(gd.selectedGameName, parts[6], sizeof(gd.selectedGameName) - 1);
        strncpy(gd.selectedGameURL, parts[7], sizeof(gd.selectedGameURL) - 1);

        outGames.push_back(gd);
        outCompleted.push_back(done);
        if (!done) hasPending = true;
    }
    fclose(f);
    if (!hasPending) { remove(qFile); return false; }
    return true;
}

enum StoreResumeChoice
{
    STORE_RESUME_NOW      = 1,
    STORE_RESUME_ADD_MORE = 2,
    STORE_RESUME_CLEAR    = 3
};

static int PromptResumeStoreQueue(size_t doneCount, size_t totalCount, const char *nextTitle, bool isGod, const char *resumeStage, bool isPriority = false)
{
    XINPUT_STATE st;
    for (;;)
    {
        ClearConsole();
        if (isPriority)
            dprintf("\x90" "Interrupted PRIORITY (Download Now) Queue Found!\x9D" "\n\n");
        else
            dprintf("\x90" "Interrupted Download/Conversion Queue Found!\x9D" "\n\n");
        dprintf("Completed:     %u of %u items\n", (unsigned int)doneCount, (unsigned int)totalCount);
        dprintf("Next Item (#%u): %s\n", (unsigned int)(doneCount + 1), nextTitle);
        dprintf("Output Format: %s\n", isGod ? "GOD (Games on Demand)" : "XEX (Extracted Files)");
        dprintf("Resume Action: %s\n", resumeStage);
        if (isPriority)
            dprintf("Note:          Primary queue in game:\\work\\ is safely preserved.\n\n");
        else
            dprintf("\n");
        dprintf("  \x81" "A: Resume Queue Now\x9D" "\n");
        if (!isPriority)
            dprintf("  \x8F" "X / B: Keep Saved Queue & Add More Titles (Main Menu)\x9D" "\n");
        dprintf("  \x8D" "Y: Clear %sQueue\x9D" "\n", isPriority ? "Priority " : "Saved ");

        while (XInputGetState(0, &st) == ERROR_SUCCESS && st.Gamepad.wButtons != 0) Sleep(30);
        for (;;)
        {
            ZeroMemory(&st, sizeof(st));
            if (XInputGetState(0, &st) == ERROR_SUCCESS)
            {
                if (st.Gamepad.wButtons & XINPUT_GAMEPAD_A)
                {
                    while (XInputGetState(0, &st) == ERROR_SUCCESS && st.Gamepad.wButtons != 0) Sleep(30);
                    return STORE_RESUME_NOW;
                }
                if (!isPriority && (st.Gamepad.wButtons & (XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_B)))
                {
                    while (XInputGetState(0, &st) == ERROR_SUCCESS && st.Gamepad.wButtons != 0) Sleep(30);
                    return STORE_RESUME_ADD_MORE;
                }
                if (st.Gamepad.wButtons & XINPUT_GAMEPAD_Y)
                {
                    while (XInputGetState(0, &st) == ERROR_SUCCESS && st.Gamepad.wButtons != 0) Sleep(30);
                    ClearConsole();
                    dprintf("\x8D" "Clear %sQueue?\x9D" "\n\n", isPriority ? "Priority " : "Saved ");
                    dprintf("This will discard %u pending item(s) and any partial download state in this queue.\n\n",
                            (unsigned int)(totalCount - doneCount));
                    dprintf("  \x8D" "A: Yes, Clear Queue\x9D" "\n");
                    dprintf("  \x81" "B: No, Go Back\x9D" "\n");
                    for (;;)
                    {
                        ZeroMemory(&st, sizeof(st));
                        if (XInputGetState(0, &st) == ERROR_SUCCESS)
                        {
                            if (st.Gamepad.wButtons & XINPUT_GAMEPAD_A)
                            {
                                while (XInputGetState(0, &st) == ERROR_SUCCESS && st.Gamepad.wButtons != 0) Sleep(30);
                                return STORE_RESUME_CLEAR;
                            }
                            if (st.Gamepad.wButtons & XINPUT_GAMEPAD_B)
                            {
                                while (XInputGetState(0, &st) == ERROR_SUCCESS && st.Gamepad.wButtons != 0) Sleep(30);
                                break;
                            }
                        }
                        Sleep(50);
                    }
                    break; // Redraw main resume prompt
                }
            }
            Sleep(50);
        }
    }
}
#endif

