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
#include <sstream>
#include <fstream>
#include "decompressZip.h"
#include "ia.h"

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

int getGame(const std::string URL, const std::string compressedFile, const std::string isoFolder, const std::string outputFolder, const int downloadType, const std::string fileFormat)
{
	// goto skipDownloadAndExtract;

	if (DeleteSplitFiles(compressedFile.c_str()) != EXIT_SUCCESS)
	{
		log_printf("Note: failed to delete all compressed file parts before beginning download\n");
	}

	auto headers = constructIAHeaders();

	if(headers.empty()) {
		dprintf("Failed to construct Internet Archive authentication headers\n");
		return EXIT_FAILURE;
	}

	int httpStatus = downloadFileHTTPSWithRedirects(URL, compressedFile, dprintf, headers);
	if (httpStatus == -67) // download canceled
	{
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

	if (customForceMkdir(isoFolder.c_str()) != EXIT_SUCCESS)
	{
		dprintf("Warning, failed to create %s \n", isoFolder.c_str());
	}

	dprintf("Download complete, beginning extraction of %s \n", compressedFile.c_str());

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
		dprintf("Unsupported archive format: %s\n", fileFormat.c_str());
		return EXIT_FAILURE;
	}

	if (DeleteSplitFiles(compressedFile.c_str()) != EXIT_SUCCESS)
	{
		dprintf("Warning: failed to delete all compressed file parts after archive extraction\n");
	}

	// skipDownloadAndExtract:

	if (downloadType == XBLA)
	{
		std::string path;
		std::string gameID;
		std::string copyDestinationPath;

		// copy to final DIR
		// When downloading XBLA, isoFolder is actually the output folder
		char *xblaDir = findXblaTitleIdDir(isoFolder.c_str());
		if (xblaDir != NULL)
		{
			path = removeTrailingSlash(xblaDir);
			gameID = getPathNameIndex(path, -1); // get final folder in path which SHOULD be the gameID

			free(xblaDir);

			copyDestinationPath = removeTrailingSlash(outputFolder) + "\\" + gameID;
		} else {
			log_printf("NOTE: Failed to find XBLA directory, searching for title updates\n");

			char titleID[12] = "";
			char *tuDir = findTitleUpdateContainingDir(isoFolder.c_str(), titleID);

			if(tuDir == NULL) {
				dprintf("ERROR: Failed to find XBLA/TU directory");
				return EXIT_FAILURE;
			}

			if(*titleID == 0) {
				dprintf("ERROR: Failed to find titleID\n");
				return EXIT_FAILURE;
			}

			path = removeTrailingSlash(tuDir);
			gameID = titleID;
			free(tuDir);

			// destination is gameID\content_type (where 000B0000 means TU)
			copyDestinationPath = removeTrailingSlash(outputFolder) + "\\" + gameID + "\\000B0000";
		}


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

	if (extractIso(temp, outputFolder.c_str()) != 0)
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

// convert up to n characters to lowercase
void to_lowercasen(char *str, int n) {
    for (int i = 0; str[i] != '\0' && i < n; i++) {
        // Cast to unsigned char to prevent undefined behavior with negative char values
        str[i] = tolower((unsigned char)str[i]);
    }
}

void replace_substring(char *str, const char *old_sub, const char *new_sub) {
	to_lowercasen(str, strlen("hdd"));
	
    char *pos = strstr(str, old_sub);
    if (pos == NULL) {
        return; // Substring not found
    }

    size_t old_len = strlen(old_sub);
    size_t new_len = strlen(new_sub);

    // 1. Copy the shorter replacement string into place (without its null terminator)
    memcpy(pos, new_sub, new_len);

    // 2. Shift the remaining part of the string left (including the '\0' terminator)
    // memmove is required because the source and destination memory overlap
    memmove(pos + new_len, pos + old_len, strlen(pos + old_len) + 1);
}

struct Settings getSettings()
{
	struct Settings settings;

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

	// ensure HDD1 gets replaced with HDD
	const char hddStr[] = "hdd1:\\";
	const char newHddStr[] = "hdd:\\";

	replace_substring(settings.legacyPath, hddStr, newHddStr);
	replace_substring(settings.originalXboxPath, hddStr, newHddStr);
	replace_substring(settings.xbox360Path, hddStr, newHddStr);
	replace_substring(settings.xblaPath, hddStr, newHddStr);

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

	if (gamesData.downloadType == XBLA)
	{
		downloadStatus = getGame(gamesData.selectedGameURL, "game:\\tmp.7z.001", gamesData.outputFolder, settings.xblaPath, gamesData.downloadType, std::string(gamesData.fileFormat));
	}
	else
	{
		downloadStatus = getGame(gamesData.selectedGameURL, "game:\\tmp.7z.001", "game:\\tmp_output", gamesData.outputFolder, gamesData.downloadType, std::string(gamesData.fileFormat));
	}

	if (downloadStatus == EXIT_SUCCESS)
	{
		return EXIT_SUCCESS;
	}

	return EXIT_FAILURE;
}

static std::string str_lastN(const std::string& input, const size_t n)
{
	if(n >= input.size()) return input; 
    return input.substr(input.size() - n);
}

int main()
{
	remove(LOG_FILE_PATH);

	MakeConsole("embed:\\font", CONSOLE_COLOR_BLACK, CONSOLE_COLOR_WHITE);
	if (!CheckGameMounted())
		dprintf("Warning: Some paths may not be mounted\n");

	while (true)
	{

		dprintf("X Store store " CURRENT_VERSION " beta (https://github.com/951261)\n");

		bool allDownloadsSucceeded = true;
		std::vector<std::string> usedOutputFolders;

		const std::vector<GameData> gamesData = showUI();

		if (gamesData.size() <= 0)
		{
			dprintf("Failed to search for a game\n");
			goto exitFailed;
		}

		for (std::vector<GameData>::const_iterator game = gamesData.begin(); game != gamesData.end(); ++game)
		{
			dprintf("Downloading %s\n", game->selectedGameName);
			int status = parseGameData(*game, usedOutputFolders);

			if (status != EXIT_SUCCESS)
			{
				allDownloadsSucceeded = false;
				break;
			}
		}

		if (allDownloadsSucceeded)
			return EXIT_SUCCESS;

	exitFailed:
		dprintf("Something went wrong! Press Y to search again, X to dump the log file, or B to exit\n");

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
				else if (state.Gamepad.wButtons & XINPUT_GAMEPAD_X)
				{
					// dump debuginfo.txt
					std::stringstream debugFileContents;

					std::ifstream debugFile(LOG_FILE_PATH);

					debugFileContents << debugFile.rdbuf();

					debugFile.close();

					ClearConsole();
					dprintf("%s\n\n###END OF DEBUG FILE###\n", str_lastN(debugFileContents.str(), 3000 ).c_str());

					goto exitFailed;
				}
			}

			Sleep(50);
		}
	}

	return EXIT_FAILURE;
}
