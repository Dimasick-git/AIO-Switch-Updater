#pragma once

#include <borealis.hpp>
#include <vector>

#include "ryazhenka_palette.hpp"

namespace ryazhenka {

class SettingsScreen : public brls::List {
public:
    SettingsScreen();

private:
    void refreshBackground();
    brls::ListItem* backgroundToggle = nullptr;
};

}  // namespace ryazhenka
