#ifndef XBLA_PARSING_H
#define XBLA_PARSING_H

char *findXblaTitleIdDir(const char *extractedRoot);
// Returns the containing directory or NULL. The caller frees the returned path.
char *findTitleUpdateContainingDir(const char *extractedRoot, char* titleID);
int copyDirectory(const char *srcDir, const char *dstDir);

#endif
