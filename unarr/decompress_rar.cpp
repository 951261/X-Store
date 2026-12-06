#include <xtl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "../OutputConsole.h"
extern "C" {
#include "common/unarr-imp.h"
}
#include "decompress_rar.h"

namespace {

struct RarSplitPart {
    HANDLE h;
    uint64_t startOff;
    uint64_t size;
};

struct RarSplitStream {
    std::vector<RarSplitPart> parts;
    uint64_t totalSize;
    uint64_t pos;
};

static void rar_split_close(void *data) {
    RarSplitStream *s = (RarSplitStream *)data;
    if (!s) return;
    for (size_t i = 0; i < s->parts.size(); ++i) {
        if (s->parts[i].h != INVALID_HANDLE_VALUE)
            CloseHandle(s->parts[i].h);
    }
    delete s;
}

static size_t rar_split_read(void *data, void *buffer, size_t count) {
    RarSplitStream *s = (RarSplitStream *)data;
    if (!s || !buffer || count == 0 || s->pos >= s->totalSize) return 0;
    uint8_t *dst = (uint8_t *)buffer;
    size_t totalRead = 0;
    while (count > 0 && s->pos < s->totalSize) {
        size_t pIdx = 0;
        for (; pIdx < s->parts.size(); ++pIdx) {
            if (s->pos >= s->parts[pIdx].startOff && s->pos < s->parts[pIdx].startOff + s->parts[pIdx].size)
                break;
        }
        if (pIdx >= s->parts.size()) break;
        RarSplitPart &part = s->parts[pIdx];
        uint64_t rel = s->pos - part.startOff;
        uint64_t avail = part.size - rel;
        DWORD toRead = (count < avail) ? (DWORD)count : (DWORD)avail;
        LARGE_INTEGER li;
        li.QuadPart = (LONGLONG)rel;
        if (!SetFilePointerEx(part.h, li, NULL, FILE_BEGIN)) break;
        DWORD got = 0;
        if (!ReadFile(part.h, dst, toRead, &got, NULL) || got == 0) break;
        dst += got;
        s->pos += got;
        count -= got;
        totalRead += got;
    }
    return totalRead;
}

static bool rar_split_seek(void *data, off64_t offset, int origin) {
    RarSplitStream *s = (RarSplitStream *)data;
    if (!s) return false;
    int64_t target = 0;
    if (origin == SEEK_SET) target = offset;
    else if (origin == SEEK_CUR) target = (int64_t)s->pos + offset;
    else if (origin == SEEK_END) target = (int64_t)s->totalSize + offset;
    else return false;
    if (target < 0) target = 0;
    if ((uint64_t)target > s->totalSize) target = (int64_t)s->totalSize;
    s->pos = (uint64_t)target;
    return true;
}

static off64_t rar_split_tell(void *data) {
    RarSplitStream *s = (RarSplitStream *)data;
    return s ? (off64_t)s->pos : 0;
}

static ar_stream *OpenRarSplitOrSingle(const char *path) {
    if (!path || !path[0]) return NULL;
    RarSplitStream *s = new RarSplitStream();
    s->totalSize = 0;
    s->pos = 0;

    std::string p1 = std::string(path) + ".001";
    HANDLE hFirst = CreateFileA(p1.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFirst != INVALID_HANDLE_VALUE) {
        for (int idx = 1; idx <= 99; ++idx) {
            HANDLE h = (idx == 1) ? hFirst : INVALID_HANDLE_VALUE;
            if (idx > 1) {
                char buf[512];
                _snprintf(buf, sizeof(buf), "%s.%03d", path, idx);
                h = CreateFileA(buf, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
                if (h == INVALID_HANDLE_VALUE) break;
            }
            LARGE_INTEGER sz;
            if (!GetFileSizeEx(h, &sz) || sz.QuadPart <= 0) {
                CloseHandle(h);
                break;
            }
            RarSplitPart part;
            part.h = h;
            part.startOff = s->totalSize;
            part.size = (uint64_t)sz.QuadPart;
            s->totalSize += part.size;
            s->parts.push_back(part);
        }
    } else {
        HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE) {
            delete s;
            return NULL;
        }
        LARGE_INTEGER sz;
        if (!GetFileSizeEx(h, &sz) || sz.QuadPart <= 0) {
            CloseHandle(h);
            delete s;
            return NULL;
        }
        RarSplitPart part;
        part.h = h;
        part.startOff = 0;
        part.size = (uint64_t)sz.QuadPart;
        s->totalSize = part.size;
        s->parts.push_back(part);
    }

    if (s->parts.empty()) {
        delete s;
        return NULL;
    }
    return ar_open_stream(s, rar_split_close, rar_split_read, rar_split_seek, rar_split_tell);
}

static std::string SanitizeFatxSegment(const std::string &seg) {
    std::string clean;
    for (size_t i = 0; i < seg.size(); ++i) {
        unsigned char c = (unsigned char)seg[i];
        if (c < 32 || c >= 127 || c == '<' || c == '>' || c == ':' || c == '"' || c == '/' || c == '\\' || c == '|' || c == '?' || c == '*')
            clean += '_';
        else
            clean += (char)c;
    }
    while (!clean.empty() && (clean[clean.size() - 1] == ' ' || clean[clean.size() - 1] == '.'))
        clean.resize(clean.size() - 1);
    if (clean.empty()) clean = "file";
    if (clean.size() > 40) {
        size_t dot = clean.find_last_of('.');
        if (dot != std::string::npos && dot > 0 && clean.size() - dot <= 8) {
            std::string ext = clean.substr(dot);
            clean = clean.substr(0, 40 - ext.size()) + ext;
        } else {
            clean.resize(40);
        }
    }
    return clean;
}

static void EnsureDirTree(const std::string &dirPath) {
    std::string cur;
    for (size_t i = 0; i < dirPath.size(); ++i) {
        char c = dirPath[i];
        if (c == '/') c = '\\';
        cur += c;
        if (c == '\\' && cur.size() > 3 && cur[cur.size() - 2] != ':') {
            CreateDirectoryA(cur.c_str(), NULL);
        }
    }
    if (cur.size() > 3) CreateDirectoryA(cur.c_str(), NULL);
}

} // namespace

extern "C" int decompressRarFile(const char *rarPath, const char *destDir, int preserveSubdirs) {
    if (!rarPath || !destDir) return EXIT_FAILURE;

    ar_stream *stream = OpenRarSplitOrSingle(rarPath);
    if (!stream) {
        dprintf("Error: failed to open RAR archive: %s\n", rarPath);
        return EXIT_FAILURE;
    }

    ar_archive *ar = ar_open_rar_archive(stream);
    if (!ar) {
        dprintf("Error: not a supported RAR archive (RAR5 or corrupt?): %s\n", rarPath);
        ar_close(stream);
        return EXIT_FAILURE;
    }

    std::string baseDest = destDir;
    while (!baseDest.empty() && (baseDest[baseDest.size() - 1] == '\\' || baseDest[baseDest.size() - 1] == '/'))
        baseDest.resize(baseDest.size() - 1);
    EnsureDirTree(baseDest);

    const uint64_t kSplitLimit = 0xF0000000ULL;
    std::vector<uint8_t> buf(262144);
    int filesExtracted = 0;
    bool hadError = false;

    while (ar_parse_entry(ar)) {
        const char *entryName = ar_entry_get_name(ar);
        if (!entryName || !entryName[0]) continue;
        size_t uSize = ar_entry_get_size(ar);

        // Build safe destination path
        std::string rel = entryName;
        for (size_t i = 0; i < rel.size(); ++i) if (rel[i] == '/') rel[i] = '\\';
        while (!rel.empty() && rel[0] == '\\') rel.erase(rel.begin());
        if (rel.empty() || rel[rel.size() - 1] == '\\') continue; // directory entry

        std::string outPath = baseDest;
        if (preserveSubdirs) {
            size_t pos = 0;
            while (pos < rel.size()) {
                size_t next = rel.find('\\', pos);
                std::string seg = (next == std::string::npos) ? rel.substr(pos) : rel.substr(pos, next - pos);
                if (!seg.empty() && seg != "." && seg != "..") {
                    outPath += "\\";
                    outPath += SanitizeFatxSegment(seg);
                    if (next != std::string::npos) CreateDirectoryA(outPath.c_str(), NULL);
                }
                if (next == std::string::npos) break;
                pos = next + 1;
            }
        } else {
            size_t slash = rel.find_last_of('\\');
            std::string fname = (slash == std::string::npos) ? rel : rel.substr(slash + 1);
            outPath += "\\";
            outPath += SanitizeFatxSegment(fname);
        }

        dprintf("Extracting RAR: %s (%u KB)...\n", entryName, (unsigned int)(uSize / 1024U));

        bool needSplit = ((uint64_t)uSize > kSplitLimit);
        int partNum = 1;
        uint64_t partWritten = 0;
        std::string curOutPath = needSplit ? (outPath + ".001") : outPath;
        HANDLE hOut = CreateFileA(curOutPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (hOut == INVALID_HANDLE_VALUE) {
            dprintf("Error: failed to create output file: %s\n", curOutPath.c_str());
            hadError = true;
            break;
        }

        size_t rem = uSize;
        while (rem > 0) {
            size_t chunk = (rem < buf.size()) ? rem : buf.size();
            if (!ar_entry_uncompress(ar, &buf.front(), chunk)) {
                dprintf("Error: RAR decompression failed on %s\n", entryName);
                hadError = true;
                break;
            }
            if (needSplit && partWritten + chunk > kSplitLimit) {
                CloseHandle(hOut);
                partNum++;
                partWritten = 0;
                char pbuf[512];
                _snprintf(pbuf, sizeof(pbuf), "%s.%03d", outPath.c_str(), partNum);
                hOut = CreateFileA(pbuf, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
                if (hOut == INVALID_HANDLE_VALUE) {
                    hadError = true;
                    break;
                }
            }
            DWORD written = 0;
            if (!WriteFile(hOut, &buf.front(), (DWORD)chunk, &written, NULL) || written != (DWORD)chunk) {
                dprintf("Error: disk write failed while extracting RAR %s\n", entryName);
                hadError = true;
                break;
            }
            partWritten += written;
            rem -= chunk;
        }
        if (hOut != INVALID_HANDLE_VALUE) CloseHandle(hOut);
        if (hadError) break;
        filesExtracted++;
    }

    bool atEof = ar_at_eof(ar);
    ar_close_archive(ar);
    ar_close(stream);

    if (hadError || (!atEof && filesExtracted == 0)) {
        return EXIT_FAILURE;
    }
    dprintf("RAR extraction complete (%d file(s)).\n", filesExtracted);
    return EXIT_SUCCESS;
}
