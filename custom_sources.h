#ifndef CUSTOM_SOURCES_H
#define CUSTOM_SOURCES_H

#include <string>
#include <vector>

struct CustomSourceEntry {
    std::string menuItemName;
    std::string targetConsoleType;
    std::vector<std::string> targetExtensions;
    std::string targetExtractionPath;
    std::vector<std::string> archiveOrgIds;
    bool useSubfolder;
    CustomSourceEntry() : useSubfolder(true) {}
};

std::string ToLowerCS(const std::string &s);
std::string NormalizeXboxPathCS(const std::string &rawPath);
std::string ExtractArchiveOrgIdCS(const std::string &rawUrl);
bool IsXboxConsoleTypeCS(const std::string &consoleType);
std::vector<CustomSourceEntry> LoadCustomSourcesFromFile();

#endif
