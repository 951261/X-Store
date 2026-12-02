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
#include "ia.h"
#include "iso2god.h"
#include "store_queue_persist.h"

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

static bool g_activeIsPriority = false;
#define STAGE_DL_OK_MARKER      (g_activeIsPriority ? "game:\\work_priority\\tmp.dl_ok"         : "game:\\work\\tmp.dl_ok")
#define STAGE_DL_PART_MARKER    (g_activeIsPriority ? "game:\\work_priority\\tmp.dl_part"       : "game:\\work\\tmp.dl_part")
#define STAGE_EXTRACT_OK_MARKER (g_activeIsPriority ? "game:\\work_priority\\tmp.extract_ok"    : "game:\\work\\tmp.extract_ok")
#define WORK_ARCHIVE_PATH       (g_activeIsPriority ? "game:\\work_priority\\tmp.7z.001"        : "game:\\work\\tmp.7z.001")
#define WORK_ARCHIVE_RESUME     (g_activeIsPriority ? "game:\\work_priority\\tmp.7z.001.resume" : "game:\\work\\tmp.7z.001.resume")
#define WORK_EXTRACT_DIR        (g_activeIsPriority ? "game:\\work_priority\\tmp_output"        : "game:\\work\\tmp_output")
#define ACTIVE_QUEUE_FILE       (g_activeIsPriority ? STORE_PRIORITY_QUEUE_FILE                 : STORE_QUEUE_FILE)

static bool g_userCanceledQueue = false;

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

int getGame(std::string URL, const std::string compressedFile, const std::string isoFolder, const std::string outputFolder, const int downloadType, const std::string fileFormat, bool convertToGod = false, const std::string &gameTitle = "", const std::string &godContentRoot = "")
{
	bool skipDownloadAndExtract = false;
	bool skipDownloadOnly = false;
	if (downloadType != XBLA)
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

	deleteDirectory(outputFolder.c_str(), MAX_TEXT_LENGTH); // delete the old folder

	if (customForceMkdir(outputFolder.c_str()) != EXIT_SUCCESS)
	{
		dprintf("Warning! Failed to create %s \n", outputFolder.c_str());
	}

	if (convertToGod && !godContentRoot.empty())
	{
		if (convertPathToGod(temp, godContentRoot.c_str(), gameTitle.c_str()) != EXIT_SUCCESS)
			return EXIT_FAILURE;
	}
	else if (extractIso(temp, outputFolder.c_str()) != 0)
	{
		return EXIT_FAILURE;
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

	int out = 0;
	bool lastWasSpace = true;

	for (int i = 0; gameName[i] != '\0' && out < folderNameLen - 1; ++i)
	{
		unsigned char c = (unsigned char)gameName[i];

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

	while (out > 0 && (folderName[out - 1] == ' ' || folderName[out - 1] == '.'))
		out--;

	if (out == 0)
	{
		strncpy(folderName, "Unknown Game", folderNameLen - 1);
		folderName[folderNameLen - 1] = '\0';
		return;
	}

	folderName[out] = '\0';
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
        case LOCAL_TO_GOD:
                break;


	default:
		dprintf("ERROR: Unknown download type: %d \n", gamesData.downloadType);
		return -1;
	}

	gamesData.outputFolder[sizeof(gamesData.outputFolder) - 1] = '\0';

	if (!MakeDuplicateOutputFolderUnique(
			gamesData.outputFolder,
			sizeof(gamesData.outputFolder),
			usedOutputFolders))
	{
		dprintf("ERROR: Failed to create a unique output folder for %s\n", gamesData.selectedGameName);
		return EXIT_FAILURE;
	}

	usedOutputFolders.push_back(std::string(gamesData.outputFolder));

	dprintf("Extracting to: %s\n", gamesData.outputFolder);

	int downloadStatus = -1;

	if (settings.xblaPath[0] == '\0') strcpy(settings.xblaPath, "Hdd1:\\Content\\0000000000000000");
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
		EnsureStoreWorkDir(g_activeIsPriority);
		downloadStatus = getGame(std::string(gamesData.selectedGameURL), WORK_ARCHIVE_PATH, gamesData.outputFolder, settings.xblaPath, gamesData.downloadType, std::string(gamesData.fileFormat));
	}
	else
	{
		EnsureStoreWorkDir(g_activeIsPriority);
		downloadStatus = getGame(std::string(gamesData.selectedGameURL), WORK_ARCHIVE_PATH, WORK_EXTRACT_DIR, gamesData.outputFolder, gamesData.downloadType, std::string(gamesData.fileFormat), gamesData.convertToGod, std::string(gamesData.selectedGameName), std::string(settings.xblaPath));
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
	if (!CheckGameMounted())
		dprintf("Warning: Some paths may not be mounted\n");
	EnsureStoreWorkDir();
	// Migrate any legacy root working files into game:\work\ safely
	if (GetFileAttributesA(STORE_QUEUE_FILE) == ((DWORD)-1) && GetFileAttributesA("game:\\store_queue.txt") != ((DWORD)-1))
	{
		MoveFileA("game:\\store_queue.txt", STORE_QUEUE_FILE);
		MoveFileA("game:\\tmp.dl_ok", STAGE_DL_OK_MARKER);
		MoveFileA("game:\\tmp.dl_part", STAGE_DL_PART_MARKER);
		MoveFileA("game:\\tmp.extract_ok", STAGE_EXTRACT_OK_MARKER);
		MoveFileA("game:\\tmp.7z.001.resume", WORK_ARCHIVE_RESUME);
		MoveFileA("game:\\tmp_output", WORK_EXTRACT_DIR);
		for (int p = 1; p <= 16; ++p)
		{
			char oldP[64], newP[64];
			_snprintf(oldP, sizeof(oldP), "game:\\tmp.7z.%03d", p);
			_snprintf(newP, sizeof(newP), "game:\\work\\tmp.7z.%03d", p);
			MoveFileA(oldP, newP);
		}
	}

	bool autoResumePrimaryNext = false;
	while (true)
	{

		dprintf("X Store store " CURRENT_VERSION " beta (https://github.com/951261)\n");

		bool allDownloadsSucceeded = true;
		std::vector<std::string> usedOutputFolders;

		std::vector<GameData> gamesData;
		std::vector<bool> completedItems;

		bool openMainMenuToAdd = false;
		g_activeIsPriority = false;

		bool loadedQueue = false;
		if (LoadSavedStoreQueue(gamesData, completedItems, true))
		{
			g_activeIsPriority = true;
			loadedQueue = true;
		}
		else if (LoadSavedStoreQueue(gamesData, completedItems, false))
		{
			g_activeIsPriority = false;
			loadedQueue = true;
		}

		if (loadedQueue)
		{
			size_t doneCount = 0;
			const char *nextName = "Unknown";
                        bool nextIsGod = false;
                        int nextType = XBOX_360;
                        const char *nextUrl = "";
                        for (size_t idx = 0; idx < completedItems.size(); ++idx)
                        {
                                if (completedItems[idx]) doneCount++;
                                else if (strcmp(nextName, "Unknown") == 0) {
                                        nextName = gamesData[idx].selectedGameName;
                                        nextIsGod = gamesData[idx].convertToGod;
                                        nextType = gamesData[idx].downloadType;
                                        nextUrl = gamesData[idx].selectedGameURL;
                                }
                        }
                        char resumeStage[MAX_TEXT_LENGTH];
                        char foundIso[MAX_TEXT_LENGTH];
                        if (nextType == LOCAL_TO_GOD) {
                                _snprintf(resumeStage, sizeof(resumeStage), "Convert local path (%s) to GOD", nextUrl);
                        } else if (nextType != XBLA &&
                                   StageMarkerMatches(STAGE_EXTRACT_OK_MARKER, std::string(nextUrl)) &&
                                   (findFile(WORK_EXTRACT_DIR, foundIso, sizeof(foundIso), ".iso.001") == EXIT_SUCCESS ||
                                    findFile(WORK_EXTRACT_DIR, foundIso, sizeof(foundIso), ".iso") == EXIT_SUCCESS)) {
                                _snprintf(resumeStage, sizeof(resumeStage), "Stage 3: Convert verified ISO (%s) - skip download & extract", foundIso);
                        } else if (StageMarkerMatches(STAGE_DL_OK_MARKER, std::string(nextUrl)) &&
                                   GetFileAttributesA(WORK_ARCHIVE_PATH) != ((DWORD)-1)) {
                                _snprintf(resumeStage, sizeof(resumeStage), "Stage 2: Extract verified archive - skip download");
                        } else if (StageMarkerMatches(STAGE_DL_PART_MARKER, std::string(nextUrl)) &&
                                   GetFileAttributesA(WORK_ARCHIVE_RESUME) != ((DWORD)-1)) {
                                _snprintf(resumeStage, sizeof(resumeStage), "Stage 1: Resume partial download & %s", nextIsGod ? "convert to GOD" : "extract");
                        } else {
                                _snprintf(resumeStage, sizeof(resumeStage), "Stage 1: Download archive from Internet Archive & %s", nextIsGod ? "convert to GOD" : "extract");
                        }
                        if (!g_activeIsPriority && autoResumePrimaryNext)
                        {
                                autoResumePrimaryNext = false;
                                dprintf("\nAutomatically resuming primary queue (%u/%u done): %s\n\n",
                                        (unsigned int)doneCount, (unsigned int)gamesData.size(), nextName);
                        }
                        else
                        {
                                int resumeChoice = PromptResumeStoreQueue(doneCount, gamesData.size(), nextName, nextIsGod, resumeStage, g_activeIsPriority);
                                if (resumeChoice == STORE_RESUME_CLEAR)
                                {
                                        remove(ACTIVE_QUEUE_FILE);
                                        ClearStageMarkers();
                                        remove(WORK_ARCHIVE_RESUME);
                                        gamesData.clear();
                                        completedItems.clear();
                                        if (g_activeIsPriority)
                                        {
                                                g_activeIsPriority = false;
                                                continue; // Immediately check primary queue next
                                        }
                                }
                                else if (resumeChoice == STORE_RESUME_ADD_MORE)
                                {
                                        openMainMenuToAdd = true;
                                }
                        }
		}
		autoResumePrimaryNext = false;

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

			bool isDownloadNowPriority = false;
			std::vector<GameData> updatedPending = showUI(pendingGames.empty() ? NULL : &pendingGames, &isDownloadNowPriority);
			if (!updatedPending.empty())
			{
				if (isDownloadNowPriority && !pendingGames.empty())
				{
					// Safeguard primary queue in game:\work and run "Download Now" in isolated game:\work_priority
					g_activeIsPriority = true;
					EnsureStoreWorkDir(true);
					gamesData = updatedPending;
					completedItems.assign(gamesData.size(), false);
					SaveStoreQueueState(gamesData, completedItems, true);
					dprintf("\n[PRIORITY] Running Download Now in game:\\work_priority\\ (primary queue preserved in game:\\work\\)...\n\n");
				}
				else
				{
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
					SaveStoreQueueState(gamesData, completedItems, g_activeIsPriority);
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

		SaveStoreQueueState(gamesData, completedItems, g_activeIsPriority);

		{
			std::vector<std::string> failedItems;
			int succeededCount = 0;

			for (size_t idx = 0; idx < gamesData.size(); ++idx)
			{
				if (completedItems[idx]) continue;
				g_userCanceledQueue = false;
				dprintf("[%u/%u] Processing %s\n", (unsigned int)(idx + 1), (unsigned int)gamesData.size(), gamesData[idx].selectedGameName);
				int status = parseGameData(gamesData[idx], usedOutputFolders);

				if (status == EXIT_SUCCESS)
				{
					FlashConsoleBackground(CONSOLE_COLOR_GREEN, 1000);
					completedItems[idx] = true;
					succeededCount++;
					SaveStoreQueueState(gamesData, completedItems, g_activeIsPriority);
				}
				else if (g_userCanceledQueue)
				{
					FlashConsoleBackground(CONSOLE_COLOR_RED, 1000);
					allDownloadsSucceeded = false;
					break;
				}
				else
				{
					FlashConsoleBackground(CONSOLE_COLOR_RED, 1000);
					allDownloadsSucceeded = false;
					dprintf("\n[QUEUE ERROR] Item %u/%u failed: %s\n", (unsigned int)(idx + 1), (unsigned int)gamesData.size(), gamesData[idx].selectedGameName);
					dprintf("[QUEUE ERROR] Logged failure — skipping to next queued item...\n\n");
					failedItems.push_back(std::string(gamesData[idx].selectedGameName));
					ClearStageMarkers();
					remove(WORK_ARCHIVE_RESUME);
					completedItems[idx] = true;
					SaveStoreQueueState(gamesData, completedItems, g_activeIsPriority);
				}
			}

			if (allDownloadsSucceeded)
			{
				remove(ACTIVE_QUEUE_FILE);
				if (g_activeIsPriority && GetFileAttributesA(STORE_QUEUE_FILE) != ((DWORD)-1))
				{
					dprintf("\nPriority Download Now complete! Automatically resuming primary queue...\n\n");
					g_activeIsPriority = false;
					autoResumePrimaryNext = true;
					continue;
				}
				return EXIT_SUCCESS;
			}
			else if (!g_userCanceledQueue)
			{
				remove(ACTIVE_QUEUE_FILE);
				dprintf("\n=== Queue Completed With %u Skipped Error(s) (%d Succeeded) ===\n",
					(unsigned int)failedItems.size(), succeededCount);
				for (size_t fi = 0; fi < failedItems.size(); ++fi)
				{
					dprintf("  [FAILED] %s\n", failedItems[fi].c_str());
				}
				dprintf("\n");
				FlashConsoleBackground(CONSOLE_COLOR_RED, 1000);
				if (g_activeIsPriority && GetFileAttributesA(STORE_QUEUE_FILE) != ((DWORD)-1))
				{
					dprintf("Priority queue finished; automatically resuming primary queue...\n\n");
					g_activeIsPriority = false;
					autoResumePrimaryNext = true;
					continue;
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

