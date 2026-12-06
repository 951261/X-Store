#include "JSON_parser.h"
#include "../updater/cJSON.h"
#include "ui.h"
#include "OutputConsole.h"
#include <algorithm>
#include <string>
#include <cctype>

// https://stackoverflow.com/questions/3152241/case-insensitive-stdstring-find
/// Try to find in the Haystack the Needle - ignore case
bool findStringIC(const std::string & strHaystack, const std::string & strNeedle)
{
  auto it = std::search(
    strHaystack.begin(), strHaystack.end(),
    strNeedle.begin(),   strNeedle.end(),
    [](unsigned char ch1, unsigned char ch2) { return std::toupper(ch1) == std::toupper(ch2); }
  );
  return (it != strHaystack.end() );
}

static bool EndsWithIC(const std::string &str, const std::string &suffix)
{
    if (suffix.empty() || str.size() < suffix.size()) return false;
    size_t off = str.size() - suffix.size();
    for (size_t i = 0; i < suffix.size(); ++i) {
        if (std::toupper((unsigned char)str[off + i]) != std::toupper((unsigned char)suffix[i]))
            return false;
    }
    return true;
}

static bool EqualsIC(const std::string &a, const std::string &b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::toupper((unsigned char)a[i]) != std::toupper((unsigned char)b[i]))
            return false;
    }
    return true;
}

std::vector<GameEntry> parse_JSON_search_results(const char *JSON_text_buffer, const std::string searchString, const std::string metadataPath, const std::vector<std::string> *extraExtensions)
{
    std::vector<GameEntry> gamesList;
    std::string gameDownloadURLBase;

    cJSON *json = cJSON_Parse(JSON_text_buffer);

    if(json == NULL) {
        dprintf("JSON parsing failed with error : %s\n", cJSON_GetErrorPtr());
        return gamesList;
    }

    cJSON *files = cJSON_GetObjectItemCaseSensitive(json, "files");
    cJSON* alternate_locations = cJSON_GetObjectItemCaseSensitive(json, "alternate_locations");
    cJSON *workable_download_servers = cJSON_GetObjectItemCaseSensitive(alternate_locations, "workable");

    if(cJSON_IsArray(workable_download_servers)) {
        cJSON *first_workable_server = cJSON_GetArrayItem(workable_download_servers, 0);
        if(first_workable_server != NULL) {
            cJSON *server_domain = cJSON_GetObjectItemCaseSensitive(first_workable_server, "server");
            cJSON *dir_path = cJSON_GetObjectItemCaseSensitive(first_workable_server, "dir");
            
            if(cJSON_IsString(server_domain) && cJSON_IsString(dir_path) && server_domain->valuestring != NULL && dir_path->valuestring != NULL) {
                gameDownloadURLBase = std::string("https://") + std::string(server_domain->valuestring) + std::string(dir_path->valuestring);
            } else {
                log_printf("Server domain/path is not a string\n");
                dprintf("Warning: JSON file does not contain a valid download server\n");
                cJSON_Delete(json); // clean up
                return gamesList;
            }
        } else {
            log_printf("workable is NULL\n");
            dprintf("Warning: JSON file does not contain a valid download server\n");
            cJSON_Delete(json); // clean up
            return gamesList;
        }
    } else {
        log_printf("Workable is not an array, trying \"server\" \n");

        cJSON* server = cJSON_GetObjectItemCaseSensitive(json, "server");
        cJSON* dir = cJSON_GetObjectItemCaseSensitive(json, "dir");
        if(cJSON_IsString(server) && server->valuestring != NULL && 
           cJSON_IsString(dir) && dir->valuestring != NULL) {

            gameDownloadURLBase = "https://" + std::string(server->valuestring) + std::string(dir->valuestring);
        } else {
            dprintf("Warning: JSON file does not contain a valid download server\n");
            cJSON_Delete(json); // clean up
            return gamesList;
        }
    }

    cJSON *fileName = NULL;
    cJSON_ArrayForEach(fileName, files)
    {
        cJSON *gameName = cJSON_GetObjectItemCaseSensitive(fileName, "name");
        cJSON *fileFormat = cJSON_GetObjectItemCaseSensitive(fileName, "format");
        if (cJSON_IsString(gameName) && (gameName->valuestring != NULL))
        {
            std::string nameStr = gameName->valuestring;
            if (!findStringIC(nameStr, searchString))
                continue;

            std::string rawFmt = (cJSON_IsString(fileFormat) && fileFormat->valuestring != NULL)
                                     ? std::string(fileFormat->valuestring)
                                     : std::string();

            std::string normFmt;
            if (EndsWithIC(nameStr, ".zip") || EqualsIC(rawFmt, "ZIP")) {
                normFmt = "ZIP";
            } else if (EndsWithIC(nameStr, ".7z") || EqualsIC(rawFmt, "7Z") || EqualsIC(rawFmt, "7-Zip")) {
                normFmt = "7Z";
            } else if (EndsWithIC(nameStr, ".rar") || EqualsIC(rawFmt, "RAR")) {
                normFmt = "RAR";
            } else if (EndsWithIC(nameStr, ".tar")) {
                normFmt = "TAR_DIR";
            } else if (extraExtensions && !extraExtensions->empty()) {
                for (size_t ei = 0; ei < extraExtensions->size(); ++ei) {
                    if (EndsWithIC(nameStr, (*extraExtensions)[ei])) {
                        normFmt = "RAW";
                        break;
                    }
                }
            }

            if (normFmt.empty())
                continue;

            GameEntry game;
            if (normFmt == "TAR_DIR") {
                game.name = "[TAR] " + nameStr;
                game.downloadURL = std::string("https://archive.org/download/") + std::string(metadataPath) + "/" + UrlEncodeQuery(nameStr) + "/";
            } else {
                game.name = nameStr;
                game.downloadURL = gameDownloadURLBase + std::string("/") + UrlEncodeQuery(game.name);
            }
            game.fileFormat = normFmt;
            game.metadataPath.assign(metadataPath); // where the game was found

            gamesList.push_back(game); // append the game data to the vector
        }
    }

    cJSON_Delete(json); // clean up
    return gamesList;
}


