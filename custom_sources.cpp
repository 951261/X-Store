#include "custom_sources.h"

#include <stdio.h>
#include <string.h>
#include <ctype.h>

static std::string TrimWhitespaceCS(const std::string &s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) a++;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) b--;
    return s.substr(a, b - a);
}

std::string ToLowerCS(const std::string &s) {
    std::string r = s;
    for (size_t i = 0; i < r.size(); ++i)
        if (r[i] >= 'A' && r[i] <= 'Z') r[i] = (char)(r[i] - 'A' + 'a');
    return r;
}

static std::string StripQuotesCS(const std::string &s) {
    std::string t = TrimWhitespaceCS(s);
    if (t.size() >= 2 && ((t[0] == '"' && t[t.size() - 1] == '"') || (t[0] == '\'' && t[t.size() - 1] == '\'')))
        return t.substr(1, t.size() - 2);
    return t;
}

std::string NormalizeXboxPathCS(const std::string &rawPath) {
    std::string p = StripQuotesCS(rawPath);
    for (size_t i = 0; i < p.size(); ++i) if (p[i] == '/') p[i] = '\\';
    // X-Store mounts Harddisk0\Partition1 as "Hdd:"; normalize "Hdd1:" -> "Hdd:"
    if (p.size() >= 5 && _strnicmp(p.c_str(), "Hdd1:", 5) == 0) {
        p = "Hdd:" + p.substr(5);
    }
    while (p.size() > 3 && p[p.size() - 1] == '\\') p.resize(p.size() - 1);
    return p;
}

std::string ExtractArchiveOrgIdCS(const std::string &rawUrl) {
    std::string u = StripQuotesCS(rawUrl);
    size_t q = u.find('?');
    if (q != std::string::npos) u = u.substr(0, q);
    if (u.empty()) return "";

    // Preserve direct bundle/directory URLs ending with '/' (e.g. .../NES.zip/, .../pack.tar/, http://server/roms/)
    std::string lu = ToLowerCS(u);
    if ((lu.find("http://") == 0 || lu.find("https://") == 0) && u[u.size() - 1] == '/') {
        if (lu.find(".zip/") != std::string::npos || lu.find(".tar/") != std::string::npos ||
            lu.find("archive.org") == std::string::npos) {
            return TrimWhitespaceCS(u);
        }
    }

    while (!u.empty() && (u[u.size() - 1] == '/' || u[u.size() - 1] == '\\')) u.resize(u.size() - 1);
    if (u.empty()) return "";

    lu = ToLowerCS(u);
    const char *markers[] = { "/download/", "/details/", "/metadata/" };
    for (int i = 0; i < 3; ++i) {
        size_t pos = lu.find(markers[i]);
        if (pos != std::string::npos) {
            std::string rest = u.substr(pos + strlen(markers[i]));
            size_t slash = rest.find('/');
            if (slash != std::string::npos) rest = rest.substr(0, slash);
            return TrimWhitespaceCS(rest);
        }
    }
    size_t slash = u.find_last_of('/');
    if (slash != std::string::npos) return TrimWhitespaceCS(u.substr(slash + 1));
    return TrimWhitespaceCS(u);
}

bool IsXboxConsoleTypeCS(const std::string &consoleType) {
    std::string t = ToLowerCS(TrimWhitespaceCS(consoleType));
    return (t == "xbox" || t == "ogxbox" || t == "xbox1" || t == "xbox360" || t == "360" || t == "xbla");
}

std::vector<CustomSourceEntry> LoadCustomSourcesFromFile() {
    std::vector<CustomSourceEntry> out;
    const char *paths[] = { "game:\\CustomSources.txt", "Hdd:\\CustomSources.txt" };
    FILE *f = NULL;
    for (int i = 0; i < 2 && !f; ++i) {
        f = fopen(paths[i], "rb");
    }
    if (!f) return out;

    char lineBuf[1024];
    bool inEntry = false;
    CustomSourceEntry cur;

    while (fgets(lineBuf, sizeof(lineBuf), f)) {
        std::string line = TrimWhitespaceCS(lineBuf);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;

        if (line.size() >= 3 && line[0] == '[' && line[line.size() - 1] == ']') {
            if (inEntry && !cur.menuItemName.empty() && !cur.archiveOrgIds.empty()) {
                out.push_back(cur);
            }
            cur = CustomSourceEntry();
            cur.menuItemName = TrimWhitespaceCS(line.substr(1, line.size() - 2));
            inEntry = !cur.menuItemName.empty();
            continue;
        }
        if (line == "@") {
            if (inEntry && !cur.menuItemName.empty() && !cur.archiveOrgIds.empty()) {
                out.push_back(cur);
            }
            inEntry = true;
            cur = CustomSourceEntry();
            continue;
        }
        if (line == "@@") {
            if (inEntry && !cur.menuItemName.empty() && !cur.archiveOrgIds.empty()) {
                out.push_back(cur);
            }
            inEntry = false;
            continue;
        }
        if (!inEntry) continue;

        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = ToLowerCS(TrimWhitespaceCS(line.substr(0, eq)));
        std::string val = TrimWhitespaceCS(line.substr(eq + 1));

        if (key == "menuitemname" || key == "name") {
            cur.menuItemName = StripQuotesCS(val);
        } else if (key == "console" || key == "targetconsoletype") {
            cur.targetConsoleType = StripQuotesCS(val);
        } else if (key == "ext" || key == "exts" || key == "targetfiletypeextensions" || key == "targetfiletypeextension") {
            std::string listStr = StripQuotesCS(val);
            std::string lowList = ToLowerCS(listStr);
            if (lowList == "*" || lowList == "all" || lowList == "folder") continue;
            size_t pos = 0;
            while (pos < listStr.size()) {
                size_t comma = listStr.find(',', pos);
                std::string ext = TrimWhitespaceCS((comma == std::string::npos) ? listStr.substr(pos) : listStr.substr(pos, comma - pos));
                if (!ext.empty()) {
                    ext = ToLowerCS(ext);
                    if (ext[0] != '.') ext = "." + ext;
                    cur.targetExtensions.push_back(ext);
                }
                if (comma == std::string::npos) break;
                pos = comma + 1;
            }
        } else if (key == "path" || key == "targetextractionpath") {
            cur.targetExtractionPath = NormalizeXboxPathCS(val);
        } else if (key == "subfolder" || key == "subfolders") {
            std::string lv = ToLowerCS(StripQuotesCS(val));
            cur.useSubfolder = !(lv == "no" || lv == "false" || lv == "0");
        } else if (key == "url" || key == "webaddress") {
            std::string id = ExtractArchiveOrgIdCS(val);
            if (!id.empty()) cur.archiveOrgIds.push_back(id);
        }
    }

    if (inEntry && !cur.menuItemName.empty() && !cur.archiveOrgIds.empty()) {
        out.push_back(cur);
    }

    fclose(f);
    return out;
}
