#ifndef STORE_QUEUE_PERSIST_H
#define STORE_QUEUE_PERSIST_H

#include <string>
#include <vector>
#include "user interface/ui.h"

#define STORE_WORK_DIR            "game:\\work"
#define STORE_ITEMS_DIR           "game:\\work\\items"
#define STORE_QUEUE_FILE          "game:\\work\\store_queue.txt"
#define STORE_PRIORITY_WORK_DIR   "game:\\work_priority"
#define STORE_PRIORITY_QUEUE_FILE "game:\\work_priority\\store_queue.txt"
#define STORE_RETRY_QUEUE_FILE    "game:\\work\\store_retry_queue.txt"
#define STORE_FAILED_LOG_FILE          "game:\\work\\store_failed_log.txt"
#define STORE_DOWNLOADED_HISTORY_FILE  "game:\\downloaded_history.txt"

// Keep at least 10 GiB free on game:\ when retaining failed items' partial temp folders
#define STORE_SPACE_GUARD_MIN_BYTES (10ULL * 1024ULL * 1024ULL * 1024ULL)

enum StoreQueueKind
{
    STORE_QUEUE_NORMAL   = 0,
    STORE_QUEUE_PRIORITY = 1,
    STORE_QUEUE_RETRY    = 2
};

enum StoreResumeChoice
{
    STORE_RESUME_NOW      = 1,
    STORE_RESUME_ADD_MORE = 2,
    STORE_RESUME_CLEAR    = 3
};

const char *GetStoreQueueFilePath(StoreQueueKind kind);
void EnsureStoreWorkDir(bool isPriority = false);
std::string GetStoreItemDir(const char *itemId);
void EnsureStoreItemDir(const char *itemId);
std::string GetStoreItemArchivePath(const char *itemId);
std::string GetStoreItemResumePath(const char *itemId);
std::string GetStoreItemExtractDir(const char *itemId);
std::string GetStoreItemDlOkPath(const char *itemId);
std::string GetStoreItemDlPartPath(const char *itemId);
std::string GetStoreItemExtractOkPath(const char *itemId);
unsigned int ParseQueueItemNumericId(const char *itemId, char expectedPrefix);
void SaveStoreQueueState(const std::vector<GameData> &games, const std::vector<bool> &completed, StoreQueueKind kind);
bool LoadSavedStoreQueue(std::vector<GameData> &outGames, std::vector<bool> &outCompleted, StoreQueueKind kind);
bool LoadRetryQueueItems(std::vector<GameData> &outItems);
void SaveRetryQueueItems(const std::vector<GameData> &items);
void AssignQueueItemIds(std::vector<GameData> &games, StoreQueueKind kind);
void AppendToRetryQueue(const GameData &item, int retryStage);
void LogPermanentQueueFailure(const GameData &item, const char *reason);
std::string ExtractArchiveItemKey(const char *url, const char *gameName);
void LogDownloadedHistoryItem(const GameData &item);
bool IsInDownloadedHistory(const char *url, const char *gameName, std::string &outWhere);
int PromptResumeStoreQueue(size_t doneCount, size_t totalCount, const char *nextItemId, const char *nextTitle, bool isGod, const char *resumeStage, StoreQueueKind kind);

#endif
