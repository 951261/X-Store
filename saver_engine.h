#ifndef SAVER_ENGINE_H
#define SAVER_ENGINE_H

#include "AtgConsole.h"

void SaverLoadSettings();
void SaverRunScreen(ATG::Console &con, const char *headline = NULL, const char *detail = NULL, bool fireworksSuccessMode = false, const char *previewHudLine = NULL);
void SaverShowSettingsMenu(ATG::Console &con, const char *appTitle);
void SaverStartQueueMonitor(ATG::Console &con);
void SaverStopQueueMonitor(ATG::Console &con);
void SaverSetQueueProgress(const char *itemId, unsigned int curIdx, unsigned int totalCount, const char *gameName);

#endif
