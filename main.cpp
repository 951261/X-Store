/*
FILE : main.cpp
PROJECT : xstore
PROGRAMMER : 951261
DESCRIPTION : READ THE FILE NAME (Haha). This is the main file that coordinates everyting.
*/

#include "OutputConsole.h"
#include "AtgConsole.h"
#include "AtgInput.h"
#include "AtgUtil.h"
#include "Corona4G.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <iostream>
#include <stdio.h>
#include <fcntl.h>
#include <sys/stat.h>

#include "downloadFile.h"
#include "decompress7z.h"
#include "xblaParsing.h"

#include <settings.h>
#include <extract-xiso.h>
#include <ui.h>

#include <win32/dirent.h>

#include <file-stuff.h>
#include <vector>
#include <algorithm>
#include <string>
#include "decompressZip.h"
#include "unarr/decompress_rar.h"
#include "custom_sources.h"
#include "ia.h"
#include "iso2god.h"
#include "store_queue_persist.h"
#include "saver_engine.h"

extern ATG::Console g_console;
void ShowXStoreScreensaverMenu()
{
	SaverShowSettingsMenu(g_console, "X-Store");
}

#define SETTINGS_FILE "game:\\settings.txt"

struct Settings
{
	char originalXboxPath[MAX_TEXT_LENGTH];
	char xbox360Path[MAX_TEXT_LENGTH];
	char xblaPath[MAX_TEXT_LENGTH];
	char legacyPath[MAX_TEXT_LENGTH];
};

bool CheckGameMounted()
{
	FILE *fd;
	FILE *fd1;
	if (fopen_s(&fd, "game:\\test.tmp", "w") != 0)
	{
		dprintf("GAME_NOT_MOUNTED_TRYING_USB\n");
		// fclose(fd);
		if (mount("game:", "\\Device\\Mass0") != 0)
		{
			dprintf("GAME_NOT_MOUNTED_TRYING_HDD\n");
			if (mount("game:", "\\Device\\Harddisk0\\Partition1") != 0)
			{
				dprintf("GAME_NOT_MOUNTED\n");
				// return false;
			}
		}
	}
	else
	{
		fclose(fd);
		remove("game:\\test.tmp");
	}

	fd = NULL;
	fd1 = NULL;

	// Check USB0 is mounted
	if (fopen_s(&fd1, "Usb0:\\test.tmp", "w") != 0)
	{
		if (mount("Usb0:", "\\Device\\Mass0") != 0)
		{
			dprintf("Warning: USB0 not mounted\n");
			// return false;
		}
	}
	else
	{
		fclose(fd1);
		remove("Usb0:\\test.tmp");
	}

	fd = NULL;
	fd1 = NULL;

	// Check USB1 is mounted
	if (fopen_s(&fd1, "Usb1:\\test.tmp", "w") != 0)
	{
		if (mount("Usb1:", "\\Device\\Mass1") != 0)
		{
			dprintf("Warning: USB1 not mounted\n");
			// return false;
		}
	}
	else
	{
		fclose(fd1);
		remove("Usb1:\\test.tmp");
	}

	fd = NULL;
	fd1 = NULL;

	// Check HDD is mounted
	if (fopen_s(&fd1, "Hdd:\\test.tmp", "w") != 0)
	{
		if (mount("Hdd:", "\\Device\\Harddisk0\\Partition1") != 0)
		{
			dprintf("Warning: Hdd not mounted\n");
			// return false;
		}
	}
	else
	{
		fclose(fd1);
		remove("Hdd:\\test.tmp");
	}
	return true;
}

static bool IsDigitString(const char *text)
{
	if (!text || !*text)
		return false;

	for (int i = 0; text[i] != '\0'; ++i)
	{
		if (!isdigit((unsigned char)text[i]))
			return false;
	}

	return true;
}

static bool StartsWith(const char *text, const char *prefix)
{
	return strncmp(text, prefix, strlen(prefix)) == 0;
}

static int DeleteSplitFiles(const char *firstPartFile)
{
	char directory[512];
	char fileName[256];
	const char *lastSlash = strrchr(firstPartFile, '\\');
	const char *lastForwardSlash = strrchr(firstPartFile, '/');

	if (!lastSlash || (lastForwardSlash && lastForwardSlash > lastSlash))
		lastSlash = lastForwardSlash;

	if (lastSlash)
	{
		size_t directoryLen = (lastSlash - firstPartFile) + 1;
		if (directoryLen >= sizeof(directory))
			return EXIT_FAILURE;

		strncpy(directory, firstPartFile, directoryLen);
		directory[directoryLen] = '\0';
		strncpy(fileName, lastSlash + 1, sizeof(fileName) - 1);
		fileName[sizeof(fileName) - 1] = '\0';
	}
	else
	{
		strcpy(directory, ".\\");
		strncpy(fileName, firstPartFile, sizeof(fileName) - 1);
		fileName[sizeof(fileName) - 1] = '\0';
	}

	char *lastDot = strrchr(fileName, '.');
	if (!lastDot || !IsDigitString(lastDot + 1))
	{
		return remove(firstPartFile);
	}

	char splitPrefix[256];
	size_t splitPrefixLen = (lastDot - fileName) + 1;
	if (splitPrefixLen >= sizeof(splitPrefix))
		return EXIT_FAILURE;

	strncpy(splitPrefix, fileName, splitPrefixLen);
	splitPrefix[splitPrefixLen] = '\0';

	DIR *dir = opendir(directory);
	if (!dir)
		return remove(firstPartFile);

	int result = EXIT_SUCCESS;
	struct dirent *ent;
	while ((ent = readdir(dir)) != NULL)
	{
		if (!StartsWith(ent->d_name, splitPrefix))
			continue;

		if (!IsDigitString(ent->d_name + splitPrefixLen))
			continue;

		char fileToDelete[512];
		if (strlen(directory) + strlen(ent->d_name) >= sizeof(fileToDelete))
		{
			result = EXIT_FAILURE;
			continue;
		}

		strcpy(fileToDelete, directory);
		strcat(fileToDelete, ent->d_name);

		if (remove(fileToDelete) != 0)
			result = EXIT_FAILURE;
	}

	closedir(dir);
	return result;
}

std::vector<std::string> split(const std::string &str, char delimiter)
{
	std::vector<std::string> tokens;
	size_t start = 0;
	size_t end = str.find(delimiter);

	while (end != std::string::npos)
	{
		tokens.push_back(str.substr(start, end - start));
		start = end + 1;
		end = str.find(delimiter, start);
	}

	tokens.push_back(str.substr(start));
	return tokens;
}

static std::string removeTrailingSlash(std::string str)
{
	while (str.length() > 0 && (str[str.length() - 1] == '\\' || str[str.length() - 1] == '/'))
	{
		if (!str.empty())
		{
			str.resize(str.size() - 1);
		}
	}

	return str;
}

static std::string getPathNameIndex(std::string str, const int index)
{
	if (str.find("\\\\") != std::string::npos || str.find("//") != std::string::npos)
	{
		dprintf("ERROR: Failed to parse path\n");
		return std::string("");
	}

	std::replace(str.begin(), str.end(), '/', '\\'); // clean up the path to make splitting easier

	str = removeTrailingSlash(str);

	std::vector<std::string> pathSections = split(str, '\\');

	if (index < 0)
	{
		return pathSections[pathSections.size() + index];
	}
	else
	{
		return pathSections[index];
	}
}

static StoreQueueKind g_activeQueueKind = STORE_QUEUE_NORMAL;
static char g_activeItemId[16] = "n1";

static void SetActiveItemContext(const char *itemId)
{
	if (itemId && itemId[0] != '\0')
	{
		strncpy(g_activeItemId, itemId, sizeof(g_activeItemId) - 1);
		g_activeItemId[sizeof(g_activeItemId) - 1] = '\0';
	}
	else
	{
		strcpy(g_activeItemId, (g_activeQueueKind == STORE_QUEUE_PRIORITY) ? "p1" : "n1");
	}
	EnsureStoreItemDir(g_activeItemId);
}

#define STAGE_DL_OK_MARKER      (GetStoreItemDlOkPath(g_activeItemId).c_str())
#define STAGE_DL_PART_MARKER    (GetStoreItemDlPartPath(g_activeItemId).c_str())
#define STAGE_EXTRACT_OK_MARKER (GetStoreItemExtractOkPath(g_activeItemId).c_str())
#define WORK_ARCHIVE_PATH       (GetStoreItemArchivePath(g_activeItemId))
#define WORK_ARCHIVE_RESUME     (GetStoreItemResumePath(g_activeItemId))
#define WORK_EXTRACT_DIR        (GetStoreItemExtractDir(g_activeItemId))
#define ACTIVE_QUEUE_FILE       (GetStoreQueueFilePath(g_activeQueueKind))

static bool g_userCanceledQueue = false;

static void WipeStoreItemTempDir(const char *itemId)
{
	if (!itemId || itemId[0] == '\0') return;
	DeleteSplitFiles(GetStoreItemArchivePath(itemId).c_str());
	remove(GetStoreItemResumePath(itemId).c_str());
	remove(GetStoreItemDlOkPath(itemId).c_str());
	remove(GetStoreItemDlPartPath(itemId).c_str());
	remove(GetStoreItemExtractOkPath(itemId).c_str());
	std::string extDir = GetStoreItemExtractDir(itemId) + "\\";
	deleteDirectory(extDir.c_str(), extDir.size());
	RemoveDirectoryA(GetStoreItemExtractDir(itemId).c_str());
	std::string itemDir = GetStoreItemDir(itemId) + "\\";
	deleteDirectory(itemDir.c_str(), itemDir.size());
	RemoveDirectoryA(GetStoreItemDir(itemId).c_str());
}

static unsigned long long GetGameDriveFreeBytes()
{
	ULARGE_INTEGER freeBytesAvail, totalBytes, totalFreeBytes;
	freeBytesAvail.QuadPart = 0;
	totalBytes.QuadPart = 0;
	totalFreeBytes.QuadPart = 0;
	if (!GetDiskFreeSpaceExA("game:\\", &freeBytesAvail, &totalBytes, &totalFreeBytes))
		return ~0ULL;
	return (unsigned long long)freeBytesAvail.QuadPart;
}

static void EnforceRetryTempSpaceGuard()
{
	unsigned long long freeBytes = GetGameDriveFreeBytes();
	if (freeBytes >= STORE_SPACE_GUARD_MIN_BYTES)
		return;

	std::vector<GameData> retryItems;
	if (!LoadRetryQueueItems(retryItems))
		return;

	bool changed = false;
	for (size_t i = 0; i < retryItems.size() && freeBytes < STORE_SPACE_GUARD_MIN_BYTES; ++i)
	{
		if (retryItems[i].retryStage <= 1)
		{
			double freeGb = (double)freeBytes / (1024.0 * 1024.0 * 1024.0);
			dprintf("[SPACE GUARD] Low free space on game:\\ (%.2f GiB < 10.0 GiB) - purging temp for [%s] %s (promoted to fresh retry)\n",
					freeGb, retryItems[i].queueItemId, retryItems[i].selectedGameName);
			WipeStoreItemTempDir(retryItems[i].queueItemId);
			retryItems[i].retryStage = 2;
			changed = true;
			freeBytes = GetGameDriveFreeBytes();
		}
	}
	if (changed)
		SaveRetryQueueItems(retryItems);
}

static bool StageMarkerMatches(const char *markerPath, const std::string &expectedUrl)
{
	if (!markerPath || expectedUrl.empty()) return false;
	FILE *f = fopen(markerPath, "r");
	if (!f) return false;
	char buf[1024] = {0};
	bool ok = (fgets(buf, sizeof(buf), f) != NULL);
	fclose(f);
	if (!ok) return false;
	buf[strcspn(buf, "\r\n")] = '\0';
	return (strcmp(buf, expectedUrl.c_str()) == 0);
}

static void WriteStageMarker(const char *markerPath, const std::string &url)
{
	FILE *f = fopen(markerPath, "w");
	if (!f) return;
	fprintf(f, "%s\n", url.c_str());
	fflush(f);
	fclose(f);
}

static void ClearStageMarkers()
{
	remove(STAGE_DL_OK_MARKER);
	remove(STAGE_DL_PART_MARKER);
	remove(STAGE_EXTRACT_OK_MARKER);
}

static bool CopyFileSimpleCS(const std::string &srcPath, const std::string &dstPath)
{
	HANDLE hIn = CreateFileA(srcPath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hIn == INVALID_HANDLE_VALUE) return false;
	HANDLE hOut = CreateFileA(dstPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hOut == INVALID_HANDLE_VALUE) { CloseHandle(hIn); return false; }
	std::vector<unsigned char> buf(262144);
	DWORD rd = 0, wr = 0;
	bool ok = true;
	while (ReadFile(hIn, &buf.front(), (DWORD)buf.size(), &rd, NULL) && rd > 0)
	{
		if (!WriteFile(hOut, &buf.front(), rd, &wr, NULL) || wr != rd) { ok = false; break; }
	}
	CloseHandle(hOut);
	CloseHandle(hIn);
	return ok;
}

static std::string StripRedundantParensCS(const std::string &in, bool keepDiscTags)
{
	std::string out;
	out.reserve(in.size());
	size_t i = 0;
	while (i < in.size())
	{
		if (in[i] == '(')
		{
			size_t close = in.find(')', i + 1);
			if (close != std::string::npos)
			{
				std::string inner = in.substr(i + 1, close - (i + 1));
				std::string low = inner;
				for (size_t k = 0; k < low.size(); ++k)
					if (low[k] >= 'A' && low[k] <= 'Z') low[k] = (char)(low[k] + ('a' - 'A'));
				bool keep = false;
				if (keepDiscTags &&
					(low.find("disc") == 0 || low.find("disk") == 0 || low.find("cd") == 0 ||
					 low.find("side") == 0 || low.find("track") == 0 || (low.size() >= 2 && low[0] == 't' && isdigit((unsigned char)low[1]))))
				{
					keep = true;
				}
				if (keep)
					out += in.substr(i, close - i + 1);
				i = close + 1;
				continue;
			}
			else
			{
				// Dangling unclosed '(' at end -> drop it
				break;
			}
		}
		out += in[i++];
	}
	// Collapse double spaces and trim trailing spaces/hyphens/dots
	std::string collapsed;
	bool lastSp = true;
	for (size_t k = 0; k < out.size(); ++k)
	{
		if (out[k] == ' ')
		{
			if (!lastSp) { collapsed += ' '; lastSp = true; }
		}
		else
		{
			collapsed += out[k];
			lastSp = false;
		}
	}
	while (!collapsed.empty() && (collapsed[collapsed.size() - 1] == ' ' || collapsed[collapsed.size() - 1] == '-' || collapsed[collapsed.size() - 1] == '.'))
		collapsed.resize(collapsed.size() - 1);
	return collapsed;
}

static std::string SanitizeRomFileNameCS(const std::string &rawName)
{
	std::string name = rawName;
	size_t slash = name.find_last_of("\\/");
	if (slash != std::string::npos) name = name.substr(slash + 1);

	std::string ext;
	size_t dot = name.find_last_of('.');
	if (dot != std::string::npos && dot > 0 && name.size() - dot <= 8)
	{
		ext = name.substr(dot);
		name = name.substr(0, dot);
	}
	std::string clean;
	for (size_t i = 0; i < name.size(); ++i)
	{
		unsigned char c = (unsigned char)name[i];
		if (c < 32 || c >= 127 || c == '<' || c == '>' || c == ':' || c == '"' || c == '/' || c == '\\' || c == '|' || c == '?' || c == '*' || c == ',' || c == ';' || c == '=' || c == '+' || c == '[' || c == ']')
			clean += '_';
		else
			clean += (char)c;
	}
	while (!clean.empty() && (clean[clean.size() - 1] == ' ' || clean[clean.size() - 1] == '.'))
		clean.resize(clean.size() - 1);
	if (clean.empty()) clean = "game";

	size_t maxBase = (ext.size() < 40) ? (40 - ext.size()) : 40;
	if (clean.size() > maxBase)
	{
		std::string shortened = StripRedundantParensCS(clean, true);
		if (!shortened.empty()) clean = shortened;
	}
	if (clean.size() > maxBase)
	{
		clean.resize(maxBase);
		// Strip any dangling unclosed '(' caused by truncation
		size_t lastOpen = clean.rfind('(');
		size_t lastClose = clean.rfind(')');
		if (lastOpen != std::string::npos && (lastClose == std::string::npos || lastOpen > lastClose))
			clean.resize(lastOpen);
		while (!clean.empty() && (clean[clean.size() - 1] == ' ' || clean[clean.size() - 1] == '.' || clean[clean.size() - 1] == '-'))
			clean.resize(clean.size() - 1);
		if (clean.empty()) clean = "game";
	}
	return clean + ext;
}

static void MakeSafeFolderName(const char *gameName, char *folderName, int folderNameLen);
static const int FATX_SAFE_FOLDER_NAME_LEN_CS = 40;

int getGame(std::string URL, const std::string compressedFile, const std::string isoFolder, const std::string outputFolder, const int downloadType, const std::string fileFormat, bool convertToGod = false, const std::string &gameTitle = "", const std::string &godContentRoot = "", const std::string &customConsoleType = "", const std::string &customTargetExts = "", bool customUseSubfolder = true)
{
	bool isCustomEmulator = (downloadType == CUSTOM_SOURCE && !IsXboxConsoleTypeCS(customConsoleType));
	bool skipDownloadAndExtract = false;
	bool skipDownloadOnly = false;
	if (downloadType != XBLA && !isCustomEmulator)
	{
		char existingIso[MAX_TEXT_LENGTH];
		if (StageMarkerMatches(STAGE_EXTRACT_OK_MARKER, URL) &&
			(findFile(isoFolder.c_str(), existingIso, sizeof(existingIso), ".iso.001") == EXIT_SUCCESS ||
			 findFile(isoFolder.c_str(), existingIso, sizeof(existingIso), ".iso") == EXIT_SUCCESS))
		{
			dprintf("Verified Stage 3 (.extract_ok): Using existing ISO (%s), skipping download & extraction...\n", existingIso);
			skipDownloadAndExtract = true;
		}
	}
	if (!skipDownloadAndExtract &&
		StageMarkerMatches(STAGE_DL_OK_MARKER, URL) &&
		GetFileAttributesA(compressedFile.c_str()) != ((DWORD)-1))
	{
		dprintf("Verified Stage 2 (.dl_ok): Using existing archive (%s), skipping download...\n", compressedFile.c_str());
		skipDownloadOnly = true;
	}

	if (!skipDownloadAndExtract)
	{
		if (!skipDownloadOnly)
		{
			bool resumePartial = StageMarkerMatches(STAGE_DL_PART_MARKER, URL) &&
								 (GetFileAttributesA(compressedFile.c_str()) != ((DWORD)-1)) &&
								 (GetFileAttributesA((compressedFile + ".resume").c_str()) != ((DWORD)-1));
			if (resumePartial)
			{
				remove(STAGE_DL_OK_MARKER);
				remove(STAGE_EXTRACT_OK_MARKER);
				dprintf("Found partial download for this item; attempting mid-download resume...\n");
			}
			else
			{
				ClearStageMarkers();
				remove((compressedFile + ".resume").c_str());
				if (DeleteSplitFiles(compressedFile.c_str()) != EXIT_SUCCESS)
				{
					log_printf("Note: failed to delete all compressed file parts before beginning download\n");
				}
				WriteStageMarker(STAGE_DL_PART_MARKER, URL);
			}

			auto headers = constructIAHeaders();

			if(headers.empty()) {
				dprintf("Failed to construct Internet Archive authentication headers\n");
				return EXIT_FAILURE;
			}

			int httpStatus = downloadFileHTTPS(URL, compressedFile, NULL, NULL, true, dprintf, headers, gameTitle.empty() ? NULL : gameTitle.c_str());
			if (httpStatus == -67) // download canceled
			{
				g_userCanceledQueue = true;
				return EXIT_FAILURE;
			}
			else if (httpStatus == 401 || httpStatus == 403) {
				dprintf("\nTo download, you must login to your Internet Archive account. \nPlease select login on the main menu, or update your ArchiveOrgKeys.txt file. If you do not have an account, \nyou can create one for free at https://archive.org/signup/\n");
				return EXIT_FAILURE;
			}
			else if (httpStatus != 200)
			{
				// Clear cache, as stale cache can cause errors
				clearCache();
				return EXIT_FAILURE;
			}
			WriteStageMarker(STAGE_DL_OK_MARKER, URL);
			remove(STAGE_DL_PART_MARKER);
			remove((compressedFile + ".resume").c_str());
		}

		if (isCustomEmulator)
		{
			std::string destBase = outputFolder.empty() ? std::string("Hdd:\\ROMS") : removeTrailingSlash(outputFolder);
			if (customForceMkdir(destBase.c_str()) != EXIT_SUCCESS)
			{
				dprintf("Warning, failed to create %s \n", destBase.c_str());
			}
			std::string lowExts = ToLowerCS(customTargetExts);
			bool keepAsFile = (fileFormat == "RAW") ||
			                  (fileFormat == "ZIP" && lowExts.find(".zip") != std::string::npos) ||
			                  (fileFormat == "7Z"  && lowExts.find(".7z")  != std::string::npos) ||
			                  (fileFormat == "RAR" && lowExts.find(".rar") != std::string::npos);
			if (keepAsFile)
			{
				std::string dstFile = destBase + "\\" + SanitizeRomFileNameCS(gameTitle.empty() ? std::string("rom.bin") : gameTitle);
				dprintf("Saving custom file directly to %s...\n", dstFile.c_str());
				if (!CopyFileSimpleCS(compressedFile, dstFile))
				{
					dprintf("Error: failed to save %s\n", dstFile.c_str());
					return EXIT_FAILURE;
				}
			}
			else
			{
				std::string extractDest = destBase;
				if (customUseSubfolder)
				{
					std::string cleanName = gameTitle;
					size_t dot = cleanName.find_last_of('.');
					if (dot != std::string::npos)
					{
						std::string ext = ToLowerCS(cleanName.substr(dot));
						if (ext == ".zip" || ext == ".7z" || ext == ".rar")
							cleanName = cleanName.substr(0, dot);
					}
					char safeSub[64] = {0};
					MakeSafeFolderName(cleanName.c_str(), safeSub, FATX_SAFE_FOLDER_NAME_LEN_CS);
					extractDest = destBase + "\\" + std::string(safeSub[0] ? safeSub : "Game");
					std::string lowClean = ToLowerCS(cleanName);
					bool isMultiDisc = (lowClean.find("(disc") != std::string::npos ||
					                    lowClean.find("(disk") != std::string::npos ||
					                    lowClean.find("(cd ") != std::string::npos ||
					                    lowClean.find("(side ") != std::string::npos);
					if (!isMultiDisc)
					{
						std::string cleanOld = extractDest + "\\";
						deleteDirectory(cleanOld.c_str(), cleanOld.size());
					}
				}
				customForceMkdir(extractDest.c_str());
				dprintf("Extracting %s archive to %s...\n", fileFormat.c_str(), extractDest.c_str());
				int rc = EXIT_FAILURE;
				if (fileFormat == "7Z")
					rc = decompressSevenZipFile(compressedFile.c_str(), extractDest.c_str(), 1);
				else if (fileFormat == "ZIP")
					rc = decompressZipFile(compressedFile.c_str(), extractDest.c_str(), 1);
				else if (fileFormat == "RAR")
					rc = decompressRarFile(compressedFile.c_str(), extractDest.c_str(), 1);
				else
					dprintf("Unrecognised archive format: %s\n", fileFormat.c_str());
				if (rc == EXIT_FAILURE)
					return EXIT_FAILURE;
			}
			remove(STAGE_DL_OK_MARKER);
			DeleteSplitFiles(compressedFile.c_str());
			dprintf("Custom Source [%s] \x81" "Success!\x9D" "\n", customConsoleType.c_str());
			return EXIT_SUCCESS;
		}

		if (downloadType != XBLA && fileFormat == "ZIP")
		{
			dprintf("Download verified, attempting direct %s streaming (no temp ISO)...\n",
				convertToGod ? "ZIP->GOD" : "ZIP->Folder");
			int zRc = convertToGod
				? convertZipToGod(compressedFile.c_str(), godContentRoot.c_str(), gameTitle.c_str())
				: convertZipToFolder(compressedFile.c_str(), outputFolder.c_str(), gameTitle.c_str());
			if (zRc == 0)
			{
				remove(STAGE_DL_OK_MARKER);
				if (DeleteSplitFiles(compressedFile.c_str()) != EXIT_SUCCESS)
				{
					dprintf("Warning: failed to delete all compressed file parts after direct %s\n",
						convertToGod ? "ZIP->GOD" : "ZIP->Folder");
				}
				dprintf("Processing files \x81" "Success!\x9D" " Your game has been downloaded and processed!\n");
				return EXIT_SUCCESS;
			}
			dprintf("Direct %s did not complete (rc=%d); falling back to standard ZIP extraction + %s...\n",
				convertToGod ? "ZIP->GOD" : "ZIP->Folder", zRc,
				convertToGod ? "GOD conversion" : "ISO extraction");
		}

		// Always clear any partial extraction output before extracting
		remove(STAGE_EXTRACT_OK_MARKER);
		if (downloadType != XBLA)
		{
			std::string cleanIsoDir = isoFolder;
			if (!cleanIsoDir.empty() && cleanIsoDir[cleanIsoDir.size() - 1] != '\\') cleanIsoDir += "\\";
			deleteDirectory(cleanIsoDir.c_str(), cleanIsoDir.size());
		}

		if (customForceMkdir(isoFolder.c_str()) != EXIT_SUCCESS)
		{
			dprintf("Warning, failed to create %s \n", isoFolder.c_str());
		}

		dprintf("Download verified, beginning extraction of %s \n", compressedFile.c_str());

		if(fileFormat == "7Z") {
			if (decompressSevenZipFile(compressedFile.c_str(), isoFolder.c_str(), (downloadType == XBLA)) == EXIT_FAILURE)
			{
				return EXIT_FAILURE;
			}
		} else if(fileFormat == "ZIP") {
			if (decompressZipFile(compressedFile.c_str(), isoFolder.c_str(), (downloadType == XBLA)) == EXIT_FAILURE)
			{
				return EXIT_FAILURE;
			}
		} else if(fileFormat == "RAR") {
			if (decompressRarFile(compressedFile.c_str(), isoFolder.c_str(), (downloadType == XBLA)) == EXIT_FAILURE)
			{
				return EXIT_FAILURE;
			}
		} else {
			dprintf("Unrecognised archive format: %s\n", fileFormat.c_str());
			return EXIT_FAILURE;
		}

		if (downloadType != XBLA)
		{
			WriteStageMarker(STAGE_EXTRACT_OK_MARKER, URL);
		}
		remove(STAGE_DL_OK_MARKER);

		if (DeleteSplitFiles(compressedFile.c_str()) != EXIT_SUCCESS)
		{
			dprintf("Warning: failed to delete all compressed file parts after archive extraction\n");
		}
	}

	if (downloadType == XBLA)
	{
		// copy to final DIR
		// When downloading XBLA, isoFolder is actually the output folder
		char *xblaDir = findXblaTitleIdDir(isoFolder.c_str());
		if (xblaDir == NULL)
		{
			dprintf("Failed to find XBLA directory\n");
			return EXIT_FAILURE;
		}

		std::string path = removeTrailingSlash(xblaDir);
		std::string gameID = getPathNameIndex(path, -1); // get final folder in path which SHOULD be the gameID

		free(xblaDir);

		std::string copyDestinationPath = outputFolder;
		copyDestinationPath = removeTrailingSlash(outputFolder) + "\\" + gameID;

		// if (deleteDirectory(copyDestinationPath.c_str(), copyDestinationPath.length() + 2) != EXIT_SUCCESS) { // attempt to delete any old files
		// 	log_printf("Warning: Failed to delete %s \n", copyDestinationPath.c_str());
		// }

		if (customForceMkdir(copyDestinationPath.c_str()) != 0)
		{
			log_printf("Warning: failed to create %s \n", copyDestinationPath.c_str());
		}

		dprintf("Copying files to final directory. This may take a while\n");

		if (copyDirectory(path.c_str(), copyDestinationPath.c_str()) != EXIT_SUCCESS)
		{
			dprintf("Error: directory copy failed to copy %s to %s \n", path.c_str(), copyDestinationPath.c_str());
			return EXIT_FAILURE;
		}

		if (deleteDirectory(isoFolder.c_str(), isoFolder.length() + 2) != EXIT_SUCCESS)
		{
			dprintf("Warning: Failed to remove directory %s \n", path.c_str());
		}

		return EXIT_SUCCESS;
	}

	char isoFile[MAX_TEXT_LENGTH];
	char temp[MAX_TEXT_LENGTH];

	if (findFile(isoFolder.c_str(), isoFile, sizeof(isoFile), ".iso.001") != EXIT_SUCCESS)
	{
		if (findFile(isoFolder.c_str(), isoFile, sizeof(isoFile), ".iso") != EXIT_SUCCESS)
		{
			dprintf("Failed to find .iso.001 or .iso file in %s\n", isoFolder.c_str());
			return EXIT_FAILURE;
		}
	}

	strncpy(temp, isoFolder.c_str(), MAX_TEXT_LENGTH);
	temp[MAX_TEXT_LENGTH - 1] = '\0'; // null terminate

	if (temp[strlen(temp) - 1] != '\\' && temp[strlen(temp) - 1] != '/')
	{
		strcat(temp, "\\");
	}

	strcat(temp, isoFile);

	if (convertToGod && !godContentRoot.empty())
	{
		if (convertPathToGod(temp, godContentRoot.c_str(), gameTitle.c_str()) != EXIT_SUCCESS)
			return EXIT_FAILURE;
	}
	else
	{
		deleteDirectory(outputFolder.c_str(), MAX_TEXT_LENGTH); // delete the old folder

		if (customForceMkdir(outputFolder.c_str()) != EXIT_SUCCESS)
		{
			dprintf("Warning! Failed to create %s \n", outputFolder.c_str());
		}

		if (extractIso(temp, outputFolder.c_str()) != 0)
		{
			RemoveDirectoryA(outputFolder.c_str()); // remove if left empty on failure
			return EXIT_FAILURE;
		}
	}

	// if (DeleteSplitFiles(temp) != EXIT_SUCCESS)
	// {
	// 	dprintf("Warning: failed to delete all ISO parts after ISO extraction\n");
	// }

	char isoFolderToDelete[MAX_TEXT_LENGTH];
	strncpy(isoFolderToDelete, isoFolder.c_str(), sizeof(isoFolderToDelete) - 2);
	isoFolderToDelete[sizeof(isoFolderToDelete) - 2] = '\0';

	size_t isoFolderToDeleteLen = strlen(isoFolderToDelete);
	if (isoFolderToDeleteLen > 0 &&
		isoFolderToDelete[isoFolderToDeleteLen - 1] != '\\' &&
		isoFolderToDelete[isoFolderToDeleteLen - 1] != '/')
	{
		strcat(isoFolderToDelete, "\\");
		isoFolderToDeleteLen++;
	}

	if (deleteDirectory(isoFolderToDelete, isoFolderToDeleteLen) == EXIT_FAILURE)
	{
		dprintf("Warning: failed to delete %s after ISO extraction\n", isoFolder.c_str());
	}

	ClearStageMarkers();
	dprintf("Processing files Success! Your game has been downloaded and processed!\n");

	return EXIT_SUCCESS;
}

static void MakeSafeFolderName(const char *gameName, char *folderName, int folderNameLen)
{
	if (!folderName || folderNameLen <= 0)
		return;

	folderName[0] = '\0';

	if (!gameName || !*gameName)
	{
		strncpy(folderName, "Unknown Game", folderNameLen - 1);
		folderName[folderNameLen - 1] = '\0';
		return;
	}

	std::string cleaned = StripRedundantParensCS(std::string(gameName), false);
	if (cleaned.empty()) cleaned = gameName;

	int out = 0;
	bool lastWasSpace = true;

	for (size_t i = 0; i < cleaned.size() && out < folderNameLen - 1; ++i)
	{
		unsigned char c = (unsigned char)cleaned[i];

		if (IsInvalidFolderChar((char)c) || c < 32)
			continue;

		if (isspace(c))
		{
			if (!lastWasSpace && out < folderNameLen - 1)
			{
				folderName[out++] = ' ';
				lastWasSpace = true;
			}
			continue;
		}

		folderName[out++] = (char)c;
		lastWasSpace = false;
	}

	// Strip any dangling unclosed '(' caused by truncation
	folderName[out] = '\0';
	std::string finalStr(folderName);
	size_t lastOpen = finalStr.rfind('(');
	size_t lastClose = finalStr.rfind(')');
	if (lastOpen != std::string::npos && (lastClose == std::string::npos || lastOpen > lastClose))
		finalStr.resize(lastOpen);
	while (!finalStr.empty() && (finalStr[finalStr.size() - 1] == ' ' || finalStr[finalStr.size() - 1] == '.' || finalStr[finalStr.size() - 1] == '-'))
		finalStr.resize(finalStr.size() - 1);

	if (finalStr.empty())
		finalStr = "Unknown Game";

	strncpy(folderName, finalStr.c_str(), folderNameLen - 1);
	folderName[folderNameLen - 1] = '\0';
}

static int parseSettings(const char *setting, const char *settingsFileBuff, char *output)
{
	if (strncmp(settingsFileBuff, setting, strlen(setting)) == 0)
	{
		log_printf("Found original-xbox-path in settings.txt\n\n");

		char *value = strdup(&settingsFileBuff[strlen(setting)]);

		if (value == NULL)
		{
			return -1;
		}

		value[strcspn(value, "\r\n")] = '\0';

		strncpy(output, value, MAX_TEXT_LENGTH - 1);

		output[MAX_TEXT_LENGTH - 1] = '\0'; // ensure the string is NULL terminated

		free(value);
	}

	return EXIT_SUCCESS;
}

struct Settings getSettings()
{
	struct Settings settings;
        ZeroMemory(&settings, sizeof(settings));

	strcpy(settings.originalXboxPath, " "); // default back to where ever the xex file was launched from
	strcpy(settings.xbox360Path, " ");		// default back to where ever the xex file was launched from
	strcpy(settings.xblaPath, " ");			// default back to where ever the xex file was launched from
	strcpy(settings.legacyPath, " ");		// default back to where ever the xex file was launched from

	FILE *fd = fopen(SETTINGS_FILE, "r");

	if (fd == NULL)
	{
		dprintf("Failed to open settings file\n");
		return settings;
	}

	struct stat st;
	if (stat(SETTINGS_FILE, &st) == 0)
	{
		log_printf("Settings file size: %ld bytes\n", (long)st.st_size);
	}
	else
	{
		log_printf("Error getting file size");
	}

	const long fileSize = st.st_size;

	char *buff = (char *)malloc(fileSize + 5); // A few extra bytes just to be safe

	while (fgets(buff, fileSize + 5, fd) != NULL)
	{
		if (buff[0] == '#')
		{
			continue; // comment
		}

		parseSettings("original-xbox-path: ", buff, settings.originalXboxPath);
		parseSettings("xbox-360-path: ", buff, settings.xbox360Path);
		parseSettings("xbla-path: ", buff, settings.xblaPath);

		parseSettings("output-path: ", buff, settings.legacyPath);
	}

	if (strlen(settings.originalXboxPath) < 3)
	{
		dprintf("Decrepidation Warning: original-xbox-path not found in settings.txt. Using legacy path\n It is HIGHLY RECOMMENDED to update your settings.txt file. See https://github.com/951261/X-Store for details\n");

		if (strlen(settings.legacyPath) < 3)
		{
			dprintf("ERROR: No legacy path found in settings.txt \n\n");
		}
		else
		{
			strcpy(settings.originalXboxPath, settings.legacyPath);
		}
	}

	if (strlen(settings.xbox360Path) < 3)
	{
		dprintf("Decrepidation Warning: xbox-360-path not found in settings.txt. Using legacy path\n It is HIGHLY RECOMMENDED to update your settings.txt file. See https://github.com/951261/X-Store for details\n");

		if (strlen(settings.legacyPath) < 3)
		{
			dprintf("ERROR: No legacy path found in settings.txt \n\n");
		}
		else
		{
			strcpy(settings.xbox360Path, settings.legacyPath);
		}
	}

	if (strlen(settings.xblaPath) < 3)
	{
		dprintf("Decrepidation Warning: xbla-path not found in settings.txt. Using legacy path\n It is HIGHLY RECOMMENDED to update your settings.txt file. See https://github.com/951261/X-Store for details\n");

		if (strlen(settings.legacyPath) < 3)
		{
			dprintf("ERROR: No legacy path found in settings.txt \n\n");
		}
		else
		{
			strcpy(settings.xblaPath, settings.legacyPath);
		}
	}

	fclose(fd);

	free(buff);

	return settings;
}

static bool OutputFolderAlreadyUsed(
	const char *outputFolder,
	const std::vector<std::string> &usedOutputFolders)
{
	if (!outputFolder)
		return false;

	for (std::vector<std::string>::const_iterator folder = usedOutputFolders.begin();
		 folder != usedOutputFolders.end();
		 ++folder)
	{
		if (_stricmp(outputFolder, folder->c_str()) == 0)
			return true;
	}

	return false;
}

static bool MakeDuplicateOutputFolderUnique(
	char *outputFolder,
	size_t outputFolderSize,
	const std::vector<std::string> &usedOutputFolders)
{
	if (!outputFolder || outputFolderSize == 0)
		return false;

	if (!OutputFolderAlreadyUsed(outputFolder, usedOutputFolders))
		return true;

	char originalOutputFolder[MAX_TEXT_LENGTH];
	strncpy(originalOutputFolder, outputFolder, sizeof(originalOutputFolder) - 1);
	originalOutputFolder[sizeof(originalOutputFolder) - 1] = '\0';

	const char *lastSlash = strrchr(originalOutputFolder, '\\');
	const char *lastForwardSlash = strrchr(originalOutputFolder, '/');
	if (!lastSlash || (lastForwardSlash && lastForwardSlash > lastSlash))
		lastSlash = lastForwardSlash;

	const char *folderName = lastSlash ? lastSlash + 1 : originalOutputFolder;
	size_t rootLength = lastSlash ? (size_t)(folderName - originalOutputFolder) : 0;
	size_t folderNameLength = strlen(folderName);

	for (unsigned int duplicateNumber = 2; duplicateNumber != 0; ++duplicateNumber)
	{
		char suffix[24];
		int suffixLengthResult = _snprintf(suffix, sizeof(suffix), " (%u)", duplicateNumber);
		if (suffixLengthResult <= 0 || suffixLengthResult >= (int)sizeof(suffix))
			return false;

		size_t suffixLength = (size_t)suffixLengthResult;
		if (rootLength + suffixLength >= outputFolderSize ||
			suffixLength >= FATX_SAFE_FOLDER_NAME_LEN)
		{
			return false;
		}

		size_t maxNameLength = FATX_SAFE_FOLDER_NAME_LEN - 1 - suffixLength;
		size_t maxNameLengthForBuffer = outputFolderSize - 1 - rootLength - suffixLength;
		if (maxNameLength > maxNameLengthForBuffer)
			maxNameLength = maxNameLengthForBuffer;

		size_t uniqueNameLength = folderNameLength;
		if (uniqueNameLength > maxNameLength)
			uniqueNameLength = maxNameLength;

		memcpy(outputFolder, originalOutputFolder, rootLength);
		memcpy(outputFolder + rootLength, folderName, uniqueNameLength);
		memcpy(outputFolder + rootLength + uniqueNameLength, suffix, suffixLength);
		outputFolder[rootLength + uniqueNameLength + suffixLength] = '\0';

		if (!OutputFolderAlreadyUsed(outputFolder, usedOutputFolders))
			return true;
	}

	return false;
}

int parseGameData(
	GameData gamesData,
	std::vector<std::string> &usedOutputFolders)
{

	struct Settings settings = getSettings();

	MakeSafeFolderName(gamesData.selectedGameName, gamesData.safeGameFolderName, FATX_SAFE_FOLDER_NAME_LEN);

	switch (gamesData.downloadType)
	{
	case ORIGINAL_XBOX:
		_snprintf(gamesData.outputFolder, sizeof(gamesData.outputFolder), "%s\\%s", settings.originalXboxPath, gamesData.safeGameFolderName);
		break;

	case XBOX_360:
		_snprintf(gamesData.outputFolder, sizeof(gamesData.outputFolder), "%s\\%s", settings.xbox360Path, gamesData.safeGameFolderName);
		break;

	case XBLA:
		_snprintf(gamesData.outputFolder, sizeof(gamesData.outputFolder), "%s\\%s", settings.xblaPath, gamesData.safeGameFolderName);
		break;

	case CUSTOM_SOURCE:
		if (gamesData.outputFolder[0] == '\0')
			strncpy(gamesData.outputFolder, "Hdd:\\ROMS", sizeof(gamesData.outputFolder) - 1);
		if (IsXboxConsoleTypeCS(gamesData.customConsoleType) && !gamesData.convertToGod)
		{
			std::string baseOut = removeTrailingSlash(gamesData.outputFolder);
			_snprintf(gamesData.outputFolder, sizeof(gamesData.outputFolder), "%s\\%s", baseOut.c_str(), gamesData.safeGameFolderName);
		}
		break;

        case LOCAL_TO_GOD:
                break;


	default:
		dprintf("ERROR: Unknown download type: %d \n", gamesData.downloadType);
		return -1;
	}

	gamesData.outputFolder[sizeof(gamesData.outputFolder) - 1] = '\0';

	bool isCustomEmuTarget = (gamesData.downloadType == CUSTOM_SOURCE && !IsXboxConsoleTypeCS(gamesData.customConsoleType));
	if (!isCustomEmuTarget)
	{
		if (!MakeDuplicateOutputFolderUnique(
				gamesData.outputFolder,
				sizeof(gamesData.outputFolder),
				usedOutputFolders))
		{
			dprintf("ERROR: Failed to create a unique output folder for %s\n", gamesData.selectedGameName);
			return EXIT_FAILURE;
		}

		usedOutputFolders.push_back(std::string(gamesData.outputFolder));
	}

	dprintf("Extracting to: %s\n", gamesData.outputFolder);

	int downloadStatus = -1;

	if (settings.xblaPath[0] == '\0') strcpy(settings.xblaPath, "Hdd:\\Content\\0000000000000000");
        if (gamesData.downloadType == LOCAL_TO_GOD)
	{
		downloadStatus = convertPathToGod(gamesData.selectedGameURL, settings.xblaPath, gamesData.selectedGameName);
		if (downloadStatus == EXIT_SUCCESS && gamesData.deleteSourceAfterGod)
		{
			DIR *dCheck = opendir(gamesData.selectedGameURL);
			if (dCheck) { closedir(dCheck); std::string delDir = std::string(gamesData.selectedGameURL) + "\\"; deleteDirectory(delDir.c_str(), delDir.size()); }
			else { DeleteSplitFiles(gamesData.selectedGameURL); }
		}
	}
	else if (gamesData.downloadType == XBLA)
	{
		SetActiveItemContext(gamesData.queueItemId);
		downloadStatus = getGame(std::string(gamesData.selectedGameURL), WORK_ARCHIVE_PATH, gamesData.outputFolder, settings.xblaPath, gamesData.downloadType, std::string(gamesData.fileFormat));
	}
	else
	{
		SetActiveItemContext(gamesData.queueItemId);
		downloadStatus = getGame(std::string(gamesData.selectedGameURL), WORK_ARCHIVE_PATH, WORK_EXTRACT_DIR, gamesData.outputFolder, gamesData.downloadType, std::string(gamesData.fileFormat), gamesData.convertToGod, std::string(gamesData.selectedGameName), std::string(settings.xblaPath), std::string(gamesData.customConsoleType), std::string(gamesData.customTargetExts), gamesData.customUseSubfolder);
	}

	if (downloadStatus == EXIT_SUCCESS)
	{
		return EXIT_SUCCESS;
	}

	return EXIT_FAILURE;
}

extern std::vector<std::string> g_storeNeedSaveTitles;
int main()
{
	remove(LOG_FILE_PATH);

	MakeConsole("embed:\\font", CONSOLE_COLOR_BLACK, CONSOLE_COLOR_WHITE);
	SaverLoadSettings();
	if (!CheckGameMounted())
		dprintf("Warning: Some paths may not be mounted\n");
	EnsureStoreWorkDir(false);
	// Migrate any legacy root working files into game:\work\ safely
	if (GetFileAttributesA(STORE_QUEUE_FILE) == ((DWORD)-1) && GetFileAttributesA("game:\\store_queue.txt") != ((DWORD)-1))
	{
		MoveFileA("game:\\store_queue.txt", STORE_QUEUE_FILE);
	}

	bool autoResumeNextQueue = false;
	while (true)
	{

		dprintf("X Store store " CURRENT_VERSION " beta (https://github.com/951261)\n");

		bool allDownloadsSucceeded = true;
		std::vector<std::string> usedOutputFolders;

		std::vector<GameData> gamesData;
		std::vector<bool> completedItems;

		bool openMainMenuToAdd = false;
		g_activeQueueKind = STORE_QUEUE_NORMAL;

		bool loadedQueue = false;
		if (LoadSavedStoreQueue(gamesData, completedItems, STORE_QUEUE_PRIORITY))
		{
			g_activeQueueKind = STORE_QUEUE_PRIORITY;
			loadedQueue = true;
		}
		else if (LoadSavedStoreQueue(gamesData, completedItems, STORE_QUEUE_NORMAL))
		{
			g_activeQueueKind = STORE_QUEUE_NORMAL;
			loadedQueue = true;
		}
		else if (LoadSavedStoreQueue(gamesData, completedItems, STORE_QUEUE_RETRY))
		{
			g_activeQueueKind = STORE_QUEUE_RETRY;
			loadedQueue = true;
		}

		if (loadedQueue)
		{
			size_t doneCount = 0;
			const char *nextName = "Unknown";
			const char *nextItemId = "n1";
			bool nextIsGod = false;
			int nextType = XBOX_360;
			const char *nextUrl = "";
			const char *nextFmt = "";
			int nextRetryStage = 0;
			for (size_t idx = 0; idx < completedItems.size(); ++idx)
			{
				if (completedItems[idx]) doneCount++;
				else if (strcmp(nextName, "Unknown") == 0)
				{
					nextName = gamesData[idx].selectedGameName;
					nextItemId = gamesData[idx].queueItemId;
					nextIsGod = gamesData[idx].convertToGod;
					nextType = gamesData[idx].downloadType;
					nextUrl = gamesData[idx].selectedGameURL;
					nextFmt = gamesData[idx].fileFormat;
					nextRetryStage = gamesData[idx].retryStage;
				}
			}

			SetActiveItemContext(nextItemId);
			// Auto-migrate any legacy temp files from game:\ or game:\work\ (or game:\work_priority\) into this item's folder
			{
				const char *legacyDirs[3] = {
					(g_activeQueueKind == STORE_QUEUE_PRIORITY) ? STORE_PRIORITY_WORK_DIR : STORE_WORK_DIR,
					"game:",
					NULL
				};
				for (int ld = 0; legacyDirs[ld] != NULL; ++ld)
				{
					std::string base = legacyDirs[ld];
					std::string legDlOk   = base + "\\tmp.dl_ok";
					std::string legDlPart = base + "\\tmp.dl_part";
					std::string legExtOk  = base + "\\tmp.extract_ok";
					bool matchesUrl = StageMarkerMatches(legExtOk.c_str(), std::string(nextUrl)) ||
									  StageMarkerMatches(legDlOk.c_str(), std::string(nextUrl)) ||
									  StageMarkerMatches(legDlPart.c_str(), std::string(nextUrl));
					if (matchesUrl)
					{
						dprintf("Migrating legacy temp files from %s\\ into %s\\...\n", base.c_str(), GetStoreItemDir(nextItemId).c_str());
						MoveFileA(legDlOk.c_str(), STAGE_DL_OK_MARKER);
						MoveFileA(legDlPart.c_str(), STAGE_DL_PART_MARKER);
						MoveFileA(legExtOk.c_str(), STAGE_EXTRACT_OK_MARKER);
						MoveFileA((base + "\\tmp.7z.001.resume").c_str(), WORK_ARCHIVE_RESUME.c_str());
						MoveFileA((base + "\\tmp_output").c_str(), WORK_EXTRACT_DIR.c_str());
						for (int p = 1; p <= 32; ++p)
						{
							char oldP[128], newP[160];
							_snprintf(oldP, sizeof(oldP), "%s\\tmp.7z.%03d", base.c_str(), p);
							_snprintf(newP, sizeof(newP), "%s\\tmp.7z.%03d", GetStoreItemDir(nextItemId).c_str(), p);
							if (GetFileAttributesA(oldP) != ((DWORD)-1))
								MoveFileA(oldP, newP);
						}
						break;
					}
				}
			}
			char resumeStage[MAX_TEXT_LENGTH];
			char foundIso[MAX_TEXT_LENGTH];
			if (nextType == LOCAL_TO_GOD)
			{
				_snprintf(resumeStage, sizeof(resumeStage), "Convert local path (%s) to GOD", nextUrl);
			}
			else if (nextType != XBLA &&
				StageMarkerMatches(STAGE_EXTRACT_OK_MARKER, std::string(nextUrl)) &&
				(findFile(WORK_EXTRACT_DIR.c_str(), foundIso, sizeof(foundIso), ".iso.001") == EXIT_SUCCESS ||
				 findFile(WORK_EXTRACT_DIR.c_str(), foundIso, sizeof(foundIso), ".iso") == EXIT_SUCCESS))
			{
				_snprintf(resumeStage, sizeof(resumeStage), "Stage 3: Convert verified ISO (%s) - skip download & extract", foundIso);
			}
			else if (StageMarkerMatches(STAGE_DL_OK_MARKER, std::string(nextUrl)) &&
				GetFileAttributesA(WORK_ARCHIVE_PATH.c_str()) != ((DWORD)-1))
			{
				if (nextType != XBLA && _stricmp(nextFmt, "ZIP") == 0)
					_snprintf(resumeStage, sizeof(resumeStage), "Stage 2: Direct %s from verified ZIP - skip download", nextIsGod ? "ZIP->GOD" : "ZIP->Folder");
				else
					_snprintf(resumeStage, sizeof(resumeStage), "Stage 2: Extract verified archive - skip download");
			}
			else if (StageMarkerMatches(STAGE_DL_PART_MARKER, std::string(nextUrl)) &&
				GetFileAttributesA(WORK_ARCHIVE_RESUME.c_str()) != ((DWORD)-1))
			{
				if (g_activeQueueKind == STORE_QUEUE_RETRY)
					_snprintf(resumeStage, sizeof(resumeStage), "Retry %d/2: Resume partial download & %s", nextRetryStage <= 1 ? 1 : 2, nextIsGod ? "convert to GOD" : "extract");
				else
					_snprintf(resumeStage, sizeof(resumeStage), "Stage 1: Resume partial download & %s", nextIsGod ? "convert to GOD" : "extract");
			}
			else
			{
				if (g_activeQueueKind == STORE_QUEUE_RETRY)
					_snprintf(resumeStage, sizeof(resumeStage), "Retry %d/2: Fresh download & %s", nextRetryStage <= 1 ? 1 : 2, nextIsGod ? "convert to GOD" : "extract");
				else
					_snprintf(resumeStage, sizeof(resumeStage), "Stage 1: Download archive from Internet Archive & %s", nextIsGod ? "convert to GOD" : "extract");
			}

			if (autoResumeNextQueue)
			{
				autoResumeNextQueue = false;
				const char *qName = (g_activeQueueKind == STORE_QUEUE_RETRY) ? "retry" : "primary";
				dprintf("\nAutomatically starting %s queue (%u/%u done): [%s] %s\n\n",
					qName, (unsigned int)doneCount, (unsigned int)gamesData.size(), nextItemId, nextName);
			}
			else
			{
				int resumeChoice = PromptResumeStoreQueue(doneCount, gamesData.size(), nextItemId, nextName, nextIsGod, resumeStage, g_activeQueueKind);
				if (resumeChoice == STORE_RESUME_CLEAR)
				{
					for (size_t ci = 0; ci < gamesData.size(); ++ci)
					{
						if (ci >= completedItems.size() || !completedItems[ci])
							WipeStoreItemTempDir(gamesData[ci].queueItemId);
					}
					remove(ACTIVE_QUEUE_FILE);
					gamesData.clear();
					completedItems.clear();
					if (g_activeQueueKind == STORE_QUEUE_PRIORITY || g_activeQueueKind == STORE_QUEUE_NORMAL)
					{
						g_activeQueueKind = STORE_QUEUE_NORMAL;
						continue; // Check next remaining queue (normal or retry)
					}
				}
				else if (resumeChoice == STORE_RESUME_ADD_MORE)
				{
					openMainMenuToAdd = true;
				}
			}
		}
		autoResumeNextQueue = false;

		if (gamesData.empty() || openMainMenuToAdd)
		{
			std::vector<GameData> doneGames;
			std::vector<GameData> pendingGames;
			for (size_t i = 0; i < gamesData.size(); ++i)
			{
				if (i < completedItems.size() && completedItems[i])
					doneGames.push_back(gamesData[i]);
				else
					pendingGames.push_back(gamesData[i]);
			}

			int prevQueueKind = g_activeQueueKind;
			bool isDownloadNowPriority = false;
			std::vector<GameData> queuedNormalFromUi;
			std::vector<GameData> updatedPending = showUI(pendingGames.empty() ? NULL : &pendingGames, &isDownloadNowPriority, &queuedNormalFromUi);
			if (!updatedPending.empty())
			{
				if (isDownloadNowPriority)
				{
					// Preserve any primary-queue items (existing or newly queued in this UI session)
					if (prevQueueKind != STORE_QUEUE_PRIORITY && (!doneGames.empty() || !queuedNormalFromUi.empty()))
					{
						std::vector<GameData> savedNormal;
						std::vector<bool> savedNormalDone;
						for (size_t i = 0; i < doneGames.size(); ++i)
						{
							savedNormal.push_back(doneGames[i]);
							savedNormalDone.push_back(true);
						}
						for (size_t i = 0; i < queuedNormalFromUi.size(); ++i)
						{
							savedNormal.push_back(queuedNormalFromUi[i]);
							savedNormalDone.push_back(false);
						}
						AssignQueueItemIds(savedNormal, STORE_QUEUE_NORMAL);
						SaveStoreQueueState(savedNormal, savedNormalDone, STORE_QUEUE_NORMAL);
					}

					// Always route "Download Now" into Priority Queue (appending to any existing unfinished priority items)
					g_activeQueueKind = STORE_QUEUE_PRIORITY;
					EnsureStoreWorkDir(true);
					std::vector<GameData> existingPrio;
					std::vector<bool> existingPrioDone;
					std::vector<GameData> mergedPrio;
					std::vector<bool> mergedPrioDone;
					if (LoadSavedStoreQueue(existingPrio, existingPrioDone, STORE_QUEUE_PRIORITY))
					{
						for (size_t i = 0; i < existingPrio.size(); ++i)
						{
							mergedPrio.push_back(existingPrio[i]);
							mergedPrioDone.push_back(i < existingPrioDone.size() ? existingPrioDone[i] : false);
						}
					}
					for (size_t i = 0; i < updatedPending.size(); ++i)
					{
						mergedPrio.push_back(updatedPending[i]);
						mergedPrioDone.push_back(false);
					}
					gamesData = mergedPrio;
					completedItems = mergedPrioDone;
					AssignQueueItemIds(gamesData, STORE_QUEUE_PRIORITY);
					SaveStoreQueueState(gamesData, completedItems, STORE_QUEUE_PRIORITY);
					dprintf("\n[PRIORITY] Added %u Download Now item(s) to Priority Queue (%u total, p-prefixed temp slots)...\n\n",
						(unsigned int)updatedPending.size(), (unsigned int)gamesData.size());
				}
				else
				{
					g_activeQueueKind = STORE_QUEUE_NORMAL;
					gamesData.clear();
					completedItems.clear();
					for (size_t i = 0; i < doneGames.size(); ++i)
					{
						gamesData.push_back(doneGames[i]);
						completedItems.push_back(true);
					}
					for (size_t i = 0; i < updatedPending.size(); ++i)
					{
						gamesData.push_back(updatedPending[i]);
						completedItems.push_back(false);
					}
					AssignQueueItemIds(gamesData, STORE_QUEUE_NORMAL);
					SaveStoreQueueState(gamesData, completedItems, STORE_QUEUE_NORMAL);
				}
			}
			else if (openMainMenuToAdd)
			{
				// User backed out of main menu without starting: keep saved queue stored and return to resume prompt
				continue;
			}
		}

		if (gamesData.size() <= 0)
		{
			dprintf("Failed to search for a game\n");
			goto exitFailed;
		}

		// =========================================================================
		// RETRY QUEUE EXECUTION (runs after Priority & Normal queues finish)
		// =========================================================================
		if (g_activeQueueKind == STORE_QUEUE_RETRY)
		{
			std::vector<GameData> retryItems;
			for (size_t i = 0; i < gamesData.size(); ++i)
			{
				if (i >= completedItems.size() || !completedItems[i])
					retryItems.push_back(gamesData[i]);
			}
			SaveRetryQueueItems(retryItems);

			std::vector<std::string> permanentFailures;
			int retrySucceededCount = 0;

			SaverStartQueueMonitor(g_console);
			unsigned int retryTotalInitial = (unsigned int)retryItems.size();
			unsigned int retryStepNum = 0;
			while (!retryItems.empty())
			{
				EnforceRetryTempSpaceGuard();
				// Reload in case space guard promoted any item to fresh retry
				LoadRetryQueueItems(retryItems);
				if (retryItems.empty()) break;

				GameData item = retryItems[0];
				if (item.retryStage < 1) item.retryStage = 1;
				g_userCanceledQueue = false;
				retryStepNum++;
				unsigned int retryDenom = (retryTotalInitial > (unsigned int)retryItems.size()) ? retryTotalInitial : (unsigned int)retryItems.size();
				if (retryStepNum > retryDenom) retryDenom = retryStepNum;
				SaverSetQueueProgress(item.queueItemId, retryStepNum, retryDenom, item.selectedGameName);

				if (item.retryStage == 1)
				{
					dprintf("\n[RETRY 1/2 - RESUME | %s | %u/%u] Processing %s (%u left in retry queue)\n",
						item.queueItemId, retryStepNum, retryDenom, item.selectedGameName, (unsigned int)retryItems.size());
				}
				else
				{
					dprintf("\n[RETRY 2/2 - FRESH | %s | %u/%u] Processing %s (%u left in retry queue)\n",
						item.queueItemId, retryStepNum, retryDenom, item.selectedGameName, (unsigned int)retryItems.size());
				}

				int status = parseGameData(item, usedOutputFolders);

				if (status == EXIT_SUCCESS)
				{
					FlashConsoleBackground(CONSOLE_COLOR_GREEN, 1000);
					LogDownloadedHistoryItem(item);
					WipeStoreItemTempDir(item.queueItemId);
					retryItems.erase(retryItems.begin());
					retrySucceededCount++;
					SaveRetryQueueItems(retryItems);
				}
				else if (g_userCanceledQueue)
				{
					// User canceled: do NOT count as error, keep item and its temp folder intact
					FlashConsoleBackground(CONSOLE_COLOR_RED, 1000);
					allDownloadsSucceeded = false;
					SaveRetryQueueItems(retryItems);
					break;
				}
				else if (item.retryStage == 1)
				{
					// Retry 1 failed: delete temp data, promote to fresh retry (stage 2), move to BACK of retry queue
					FlashConsoleBackground(CONSOLE_COLOR_RED, 1000);
					dprintf("\n[RETRY 1/2 FAILED] [%s] %s\n", item.queueItemId, item.selectedGameName);
					dprintf("[RETRY] Clearing temp folder & moving to back of retry queue for final fresh attempt...\n\n");
					WipeStoreItemTempDir(item.queueItemId);
					item.retryStage = 2;
					retryItems.erase(retryItems.begin());
					retryItems.push_back(item);
					SaveRetryQueueItems(retryItems);
				}
				else
				{
					// Retry 2 (final fresh attempt) failed: wipe temp & permanently log failure
					FlashConsoleBackground(CONSOLE_COLOR_RED, 1000);
					allDownloadsSucceeded = false;
					dprintf("\n[PERMANENT FAILURE] [%s] %s\n", item.queueItemId, item.selectedGameName);
					dprintf("[PERMANENT FAILURE] Failed initial pass, resume retry, and fresh retry. Logged to %s\n\n", STORE_FAILED_LOG_FILE);
					WipeStoreItemTempDir(item.queueItemId);
					LogPermanentQueueFailure(item, "Failed initial pass, resume retry (1/2), and fresh retry (2/2)");
					permanentFailures.push_back(std::string("[") + item.queueItemId + "] " + item.selectedGameName);
					retryItems.erase(retryItems.begin());
					SaveRetryQueueItems(retryItems);
				}
			}
			SaverStopQueueMonitor(g_console);

			if (!g_userCanceledQueue)
			{
				if (permanentFailures.empty())
				{
					dprintf("\n=== Retry Queue Complete! (%d Recovered) ===\n\n", retrySucceededCount);
					return EXIT_SUCCESS;
				}
				else
				{
					dprintf("\n=== Retry Queue Finished With %u Permanent Failure(s) (%d Recovered) ===\n",
						(unsigned int)permanentFailures.size(), retrySucceededCount);
					for (size_t fi = 0; fi < permanentFailures.size(); ++fi)
					{
						dprintf("  [PERMANENT FAIL] %s\n", permanentFailures[fi].c_str());
					}
					dprintf("  Full failure log: %s\n\n", STORE_FAILED_LOG_FILE);
					FlashConsoleBackground(CONSOLE_COLOR_RED, 1000);
				}
			}
		}
		else
		{
			// =========================================================================
			// PRIORITY OR NORMAL QUEUE EXECUTION
			// =========================================================================
			AssignQueueItemIds(gamesData, g_activeQueueKind);
			SaveStoreQueueState(gamesData, completedItems, g_activeQueueKind);

			std::vector<std::string> movedToRetryItems;
			int succeededCount = 0;

			SaverStartQueueMonitor(g_console);
			for (size_t idx = 0; idx < gamesData.size(); ++idx)
			{
				if (completedItems[idx]) continue;
				EnforceRetryTempSpaceGuard();
				g_userCanceledQueue = false;
				SaverSetQueueProgress(gamesData[idx].queueItemId, (unsigned int)(idx + 1), (unsigned int)gamesData.size(), gamesData[idx].selectedGameName);
				dprintf("[%s | %u/%u] Processing %s\n",
					gamesData[idx].queueItemId, (unsigned int)(idx + 1), (unsigned int)gamesData.size(), gamesData[idx].selectedGameName);
				int status = parseGameData(gamesData[idx], usedOutputFolders);

				if (status == EXIT_SUCCESS)
				{
					FlashConsoleBackground(CONSOLE_COLOR_GREEN, 1000);
					LogDownloadedHistoryItem(gamesData[idx]);
					WipeStoreItemTempDir(gamesData[idx].queueItemId);
					completedItems[idx] = true;
					succeededCount++;
					SaveStoreQueueState(gamesData, completedItems, g_activeQueueKind);
				}
				else if (g_userCanceledQueue)
				{
					// User cancel is NOT an error: preserve temp folder and leave item pending in current queue
					FlashConsoleBackground(CONSOLE_COLOR_RED, 1000);
					allDownloadsSucceeded = false;
					break;
				}
				else
				{
					// Genuine error: preserve this item's temp folder and transfer to Retry Queue (Stage 1 = resume)
					FlashConsoleBackground(CONSOLE_COLOR_RED, 1000);
					allDownloadsSucceeded = false;
					dprintf("\n[QUEUE ERROR] Item [%s] (%u/%u) failed: %s\n",
						gamesData[idx].queueItemId, (unsigned int)(idx + 1), (unsigned int)gamesData.size(), gamesData[idx].selectedGameName);
					dprintf("[QUEUE ERROR] Preserving temp folder & transferring to Retry Queue (will retry after main queues)...\n\n");
					movedToRetryItems.push_back(std::string("[") + gamesData[idx].queueItemId + "] " + gamesData[idx].selectedGameName);
					AppendToRetryQueue(gamesData[idx], 1);
					completedItems[idx] = true;
					SaveStoreQueueState(gamesData, completedItems, g_activeQueueKind);
					EnforceRetryTempSpaceGuard();
				}
			}
			SaverStopQueueMonitor(g_console);

			if (!g_userCanceledQueue)
			{
				remove(ACTIVE_QUEUE_FILE);
				if (!movedToRetryItems.empty())
				{
					dprintf("\n=== Queue Pass Finished (%d Succeeded, %u Queued For Retry) ===\n",
						succeededCount, (unsigned int)movedToRetryItems.size());
					for (size_t fi = 0; fi < movedToRetryItems.size(); ++fi)
					{
						dprintf("  [RETRY QUEUED] %s\n", movedToRetryItems[fi].c_str());
					}
					dprintf("\n");
				}

				if (g_activeQueueKind == STORE_QUEUE_PRIORITY && GetFileAttributesA(STORE_QUEUE_FILE) != ((DWORD)-1))
				{
					dprintf("Priority queue finished; automatically resuming primary queue...\n\n");
					g_activeQueueKind = STORE_QUEUE_NORMAL;
					autoResumeNextQueue = true;
					continue;
				}
				if (GetFileAttributesA(STORE_RETRY_QUEUE_FILE) != ((DWORD)-1))
				{
					dprintf("Main queues finished; automatically starting Retry Queue...\n\n");
					g_activeQueueKind = STORE_QUEUE_RETRY;
					autoResumeNextQueue = true;
					continue;
				}
				if (allDownloadsSucceeded)
				{
					return EXIT_SUCCESS;
				}
			}
		}

	exitFailed:
		dprintf("\x8D" "Something went wrong!\x9D" " \x90" "Press Y to search again\x9D" ", or \x8D" "B to exit\x9D" "\n");

		XINPUT_STATE state;
		ZeroMemory(&state, sizeof(state));

		while (XInputGetState(0, &state) != 0)
		{
			ZeroMemory(&state, sizeof(state));
		}

		Sleep(250);

		while (true)
		{
			ZeroMemory(&state, sizeof(state));

			if (XInputGetState(0, &state) == ERROR_SUCCESS)
			{
				if (state.Gamepad.wButtons & XINPUT_GAMEPAD_B)
				{
					return EXIT_FAILURE;
				}
				else if (state.Gamepad.wButtons & XINPUT_GAMEPAD_Y)
				{
					break;
				}
			}

			Sleep(50);
		}
	}

	return EXIT_FAILURE;
}

