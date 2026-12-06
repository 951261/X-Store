#ifndef GOD_UI_H
#define GOD_UI_H

#include "ui.h"

bool isGodFormatEnabled();
void setGodFormatEnabled(bool enabled);
bool ShowLocalGodBrowser(GameData &outGame);

// Navigation helpers implemented in ui.cpp
void WaitForControllerButtonsRelease();
int GetVerticalNavigationDirection(const XINPUT_STATE &state);

#endif
