#ifndef ISO2GOD_H
#define ISO2GOD_H

int convertPathToGod(const char *sourcePath, const char *contentRoot, const char *fallbackTitleName);

// Direct single-pass streaming ZIP -> GOD (skips extracting the 7.3 GiB temp ISO to disk).
// Returns: 0 = success, 2 = not eligible (caller should fall back to extract-then-convert), 1 = error.
int convertZipToGod(const char *zipFirstPartPath, const char *contentRoot, const char *fallbackTitleName);

// Direct single-pass streaming ZIP -> Extracted Folder (XEX/XBE mode, skips temp ISO when XISO dirs precede file data).
// Returns: 0 = success, 2 = not eligible / out-of-order XISO (caller should fall back to extract-then-extractIso), 1 = error.
int convertZipToFolder(const char *zipFirstPartPath, const char *outputFolder, const char *fallbackTitleName);

#endif
