// The mod's pages in the game's menu (menu.cpp)
#pragma once
#include <string>
void MenuEarly(); void MenuTick(); void MenuRefresh(const char* msg); void MenuPrompt(const std::string& title); void MenuClose(); bool MenuOpen();
void SettingsChanged();      // a setting is another one now: whoever has to do something about it does it
