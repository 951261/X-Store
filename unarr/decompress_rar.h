#ifndef DECOMPRESS_RAR_H
#define DECOMPRESS_RAR_H

#ifdef __cplusplus
extern "C" {
#endif

int decompressRarFile(const char *rarPath, const char *destDir, int preserveSubdirs);

#ifdef __cplusplus
}
#endif

#endif
