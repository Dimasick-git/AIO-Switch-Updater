/*
 * Ryazhenka Updater — the pages of the tab «Tools» and of the «+» menu.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <string>

namespace tools {

std::string LanguageName();                   ///< the language of the program as the menu shows it
void OpenLanguage();
void OpenHide();                              ///< which cards are not shown
void OpenAbout();
void OpenModules();                           ///< system modules
void OpenBackups();
void OpenHealth();                            ///< diagnostics
void OpenColours(bool pro);                   ///< Joy-Con or the Pro Controller
void OpenPayloads();
void OpenNetwork();
bool Hidden(const char *key);                 ///< hide_tabs.json
void HiddenChanged();                         ///< the file was written: read it again

}
