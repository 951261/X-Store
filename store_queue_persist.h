#ifndef STORE_QUEUE_PERSIST_H
#define STORE_QUEUE_PERSIST_H

#define STORE_WORK_DIR            "game:\\work"
#define STORE_ITEMS_DIR           "game:\\work\\items"
#define STORE_QUEUE_FILE          "game:\\work\\store_queue.txt"
#define STORE_PRIORITY_WORK_DIR   "game:\\work_priority"
#define STORE_PRIORITY_QUEUE_FILE "game:\\work_priority\\store_queue.txt"
#define STORE_RETRY_QUEUE_FILE    "game:\\work\\store_retry_queue.txt"
#define STORE_FAILED_LOG_FILE     "game:\\work\\store_failed_log.txt"

// Keep at least 10 GiB free on game:\ when retaining failed items' partial temp folders
#define STORE_SPACE_GUARD_MIN_BYTES (10ULL * 1024ULL * 1024ULL * 1024ULL)

enum StoreQueueKind
{
    STORE_QUEUE_NORMAL   = 0,
    STORE_QUEUE_PRIORITY = 1,
    STORE_QUEUE_RETRY    = 2
};

static const char *GetStoreQueueFilePath(StoreQueueKind kind)
{
    if (kind == STORE_QUEUE_PRIORITY) return STORE_PRIORITY_QUEUE_FILE;
    if (kind == STORE_QUEUE_RETRY)    return STORE_RETRY_QUEUE_FILE;
    return STORE_QUEUE_FILE;
}

static void EnsureStoreWorkDir(bool isPriority = false)
{
    CreateDirectoryA(STORE_WORK_DIR, NULL);
    CreateDirectoryA(STORE_ITEMS_DIR, NULL);
    if (isPriority)
        CreateDirectoryA(STORE_PRIORITY_WORK_DIR, NULL);
}

static std::string GetStoreItemDir(const char *itemId)
{
    const char *safeId = (itemId && itemId[0]) ? itemId : "n1";
    return std::string(STORE_ITEMS_DIR) + "\\" + std::string(safeId);
}

static void EnsureStoreItemDir(const char *itemId)
{
    EnsureStoreWorkDir(false);
    std::string dir = GetStoreItemDir(itemId);
    CreateDirectoryA(dir.c_str(), NULL);
}

static std::string GetStoreItemArchivePath(const char *itemId)
{
    return GetStoreItemDir(itemId) + "\\tmp.7z.001";
}

static std::string GetStoreItemResumePath(const char *itemId)
{
    return GetStoreItemDir(itemId) + "\\tmp.7z.001.resume";
}

static std::string GetStoreItemExtractDir(const char *itemId)
{
    return GetStoreItemDir(itemId) + "\\tmp_output";
}

static std::string GetStoreItemDlOkPath(const char *itemId)
{
    return GetStoreItemDir(itemId) + "\\tmp.dl_ok";
}

static std::string GetStoreItemDlPartPath(const char *itemId)
{
    return GetStoreItemDir(itemId) + "\\tmp.dl_part";
}

static std::string GetStoreItemExtractOkPath(const char *itemId)
{
    return GetStoreItemDir(itemId) + "\\tmp.extract_ok";
}

static unsigned int ParseQueueItemNumericId(const char *itemId, char expectedPrefix)
{
    if (!itemId || itemId[0] != expectedPrefix) return 0;
    return (unsigned int)strtoul(itemId + 1, NULL, 10);
}

static void SaveStoreQueueState(const std::vector<GameData> &games, const std::vector<bool> &completed, StoreQueueKind kind)
{
    EnsureStoreWorkDir(kind == STORE_QUEUE_PRIORITY);
    const char *qFile = GetStoreQueueFilePath(kind);
    if (games.empty())
    {
        remove(qFile);
        return;
    }
    FILE *f = fopen(qFile, "w");
    if (!f) return;
    for (size_t i = 0; i < games.size(); ++i)
    {
        bool isDone = (i < completed.size()) ? completed[i] : false;
        const char *idStr = games[i].queueItemId[0] ? games[i].queueItemId : "";
        fprintf(f, "%d\t%d\t%d\t%d\t%s\t%s\t%s\t%s\t%s\t%d\n",
                isDone ? 1 : 0,
                (int)games[i].downloadType,
                games[i].convertToGod ? 1 : 0,
                games[i].deleteSourceAfterGod ? 1 : 0,
                games[i].fileFormat,
                games[i].outputFolder,
                games[i].selectedGameName,
                games[i].selectedGameURL,
                idStr,
                games[i].retryStage);
    }
    fflush(f);
    fclose(f);
}

static bool LoadSavedStoreQueue(std::vector<GameData> &outGames, std::vector<bool> &outCompleted, StoreQueueKind kind)
{
    outGames.clear();
    outCompleted.clear();
    const char *qFile = GetStoreQueueFilePath(kind);
    FILE *f = fopen(qFile, "r");
    if (!f) return false;

    char line[2048];
    bool hasPending = false;
    unsigned int fallbackSeq = 1;
    char prefix = (kind == STORE_QUEUE_PRIORITY) ? 'p' : 'n';

    while (fgets(line, sizeof(line), f))
    {
        line[strcspn(line, "\r\n")] = '\0';
        char *parts[10] = {0};
        char *cur = line;
        int idx = 0;
        parts[idx++] = cur;
        while (*cur && idx < 10)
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

        if (idx >= 9 && parts[8] && parts[8][0] != '\0')
        {
            strncpy(gd.queueItemId, parts[8], sizeof(gd.queueItemId) - 1);
        }
        else
        {
            _snprintf(gd.queueItemId, sizeof(gd.queueItemId), "%c%u", prefix, fallbackSeq);
        }
        fallbackSeq++;

        if (idx >= 10 && parts[9] && parts[9][0] != '\0')
        {
            gd.retryStage = atoi(parts[9]);
        }
        else
        {
            gd.retryStage = (kind == STORE_QUEUE_RETRY) ? 1 : 0;
        }

        outGames.push_back(gd);
        outCompleted.push_back(done);
        if (!done) hasPending = true;
    }
    fclose(f);
    if (!hasPending) { remove(qFile); outGames.clear(); outCompleted.clear(); return false; }
    return true;
}

static bool LoadRetryQueueItems(std::vector<GameData> &outItems)
{
    std::vector<GameData> allItems;
    std::vector<bool> doneFlags;
    outItems.clear();
    if (!LoadSavedStoreQueue(allItems, doneFlags, STORE_QUEUE_RETRY))
        return false;
    for (size_t i = 0; i < allItems.size(); ++i)
    {
        if (!doneFlags[i])
            outItems.push_back(allItems[i]);
    }
    if (outItems.empty())
    {
        remove(STORE_RETRY_QUEUE_FILE);
        return false;
    }
    return true;
}

static void SaveRetryQueueItems(const std::vector<GameData> &items)
{
    if (items.empty())
    {
        remove(STORE_RETRY_QUEUE_FILE);
        return;
    }
    std::vector<bool> doneFlags(items.size(), false);
    SaveStoreQueueState(items, doneFlags, STORE_QUEUE_RETRY);
}

static void AssignQueueItemIds(std::vector<GameData> &games, StoreQueueKind kind)
{
    if (kind == STORE_QUEUE_RETRY) return;
    char prefix = (kind == STORE_QUEUE_PRIORITY) ? 'p' : 'n';
    unsigned int maxNum = 0;

    for (size_t i = 0; i < games.size(); ++i)
    {
        unsigned int n = ParseQueueItemNumericId(games[i].queueItemId, prefix);
        if (n > maxNum) maxNum = n;
    }

    // Also scan retry queue so priority/normal IDs never collide with items currently waiting for retry
    std::vector<GameData> retryItems;
    if (LoadRetryQueueItems(retryItems))
    {
        for (size_t i = 0; i < retryItems.size(); ++i)
        {
            unsigned int n = ParseQueueItemNumericId(retryItems[i].queueItemId, prefix);
            if (n > maxNum) maxNum = n;
        }
    }

    // Also scan game:\work\items\* directories for any preserved temp folders
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(STORE_ITEMS_DIR "\\*", &fd);
    if (hFind != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                unsigned int n = ParseQueueItemNumericId(fd.cFileName, prefix);
                if (n > maxNum) maxNum = n;
            }
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }

    for (size_t i = 0; i < games.size(); ++i)
    {
        if (games[i].queueItemId[0] == '\0')
        {
            maxNum++;
            _snprintf(games[i].queueItemId, sizeof(games[i].queueItemId), "%c%u", prefix, maxNum);
        }
        games[i].retryStage = 0;
    }
}

static void AppendToRetryQueue(const GameData &item, int retryStage)
{
    std::vector<GameData> retryItems;
    LoadRetryQueueItems(retryItems);

    GameData copyItem = item;
    copyItem.retryStage = retryStage;
    if (copyItem.queueItemId[0] == '\0')
        strncpy(copyItem.queueItemId, "n0", sizeof(copyItem.queueItemId) - 1);

    // Replace existing entry with same queueItemId if present, otherwise push to back
    bool found = false;
    for (size_t i = 0; i < retryItems.size(); ++i)
    {
        if (strcmp(retryItems[i].queueItemId, copyItem.queueItemId) == 0)
        {
            retryItems[i] = copyItem;
            found = true;
            break;
        }
    }
    if (!found)
        retryItems.push_back(copyItem);

    SaveRetryQueueItems(retryItems);
}

static void LogPermanentQueueFailure(const GameData &item, const char *reason)
{
    EnsureStoreWorkDir(false);
    FILE *f = fopen(STORE_FAILED_LOG_FILE, "a");
    if (!f) return;
    fprintf(f, "[%s] %s | %s | %s\n",
            item.queueItemId[0] ? item.queueItemId : "?",
            item.selectedGameName,
            item.selectedGameURL,
            reason ? reason : "Failed after retries");
    fflush(f);
    fclose(f);
}

enum StoreResumeChoice
{
    STORE_RESUME_NOW      = 1,
    STORE_RESUME_ADD_MORE = 2,
    STORE_RESUME_CLEAR    = 3
};

static int PromptResumeStoreQueue(size_t doneCount, size_t totalCount, const char *nextItemId, const char *nextTitle, bool isGod, const char *resumeStage, StoreQueueKind kind)
{
    XINPUT_STATE st;
    for (;;)
    {
        ClearConsole();
        if (kind == STORE_QUEUE_PRIORITY)
            dprintf("\x90" "Interrupted PRIORITY (Download Now) Queue Found!\x9D" "\n\n");
        else if (kind == STORE_QUEUE_RETRY)
            dprintf("\x90" "Interrupted RETRY Queue Found!\x9D" "\n\n");
        else
            dprintf("\x90" "Interrupted Download/Conversion Queue Found!\x9D" "\n\n");

        dprintf("Completed:     %u of %u items\n", (unsigned int)doneCount, (unsigned int)totalCount);
        dprintf("Next Item:     [%s] (#%u) %s\n", (nextItemId && nextItemId[0]) ? nextItemId : "?", (unsigned int)(doneCount + 1), nextTitle);
        dprintf("Output Format: %s\n", isGod ? "GOD (Games on Demand)" : "XEX (Extracted Files)");
        dprintf("Resume Action: %s\n", resumeStage);
        if (kind == STORE_QUEUE_PRIORITY)
            dprintf("Note:          Primary & Retry queues in game:\\work\\ are safely preserved.\n\n");
        else if (kind == STORE_QUEUE_RETRY)
            dprintf("Note:          Failed items retry once with partial temp, then once fresh.\n\n");
        else
            dprintf("\n");

        dprintf("  \x81" "A: Resume Queue Now\x9D" "\n");
        if (kind == STORE_QUEUE_NORMAL)
            dprintf("  \x8F" "X / B: Keep Saved Queue & Add More Titles (Main Menu)\x9D" "\n");
        const char *qLabel = (kind == STORE_QUEUE_PRIORITY) ? "Priority " : ((kind == STORE_QUEUE_RETRY) ? "Retry " : "Saved ");
        dprintf("  \x8D" "Y: Clear %sQueue\x9D" "\n", qLabel);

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
                if (kind == STORE_QUEUE_NORMAL && (st.Gamepad.wButtons & (XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_B)))
                {
                    while (XInputGetState(0, &st) == ERROR_SUCCESS && st.Gamepad.wButtons != 0) Sleep(30);
                    return STORE_RESUME_ADD_MORE;
                }
                if (st.Gamepad.wButtons & XINPUT_GAMEPAD_Y)
                {
                    while (XInputGetState(0, &st) == ERROR_SUCCESS && st.Gamepad.wButtons != 0) Sleep(30);
                    ClearConsole();
                    dprintf("\x8D" "Clear %sQueue?\x9D" "\n\n", qLabel);
                    dprintf("This will discard %u pending item(s) and their partial temp folders.\n\n",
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
