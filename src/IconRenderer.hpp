#pragma once

#include "IconData.hpp"
#include <string>
#include <string_view>
#include <vector>

namespace icon_renderer {
    std::vector<std::string> getCustomIconNames(IconType type);
    std::string getActiveCustomIconName(IconType type);
    bool hasCustomIcon(std::string_view name, IconType type);

    int getEquippedVanillaID(IconType type);
    IconConfig getEquippedKit(IconType type, bool includeRider);

    cocos2d::CCNode* buildIconNode(IconConfig const& cfg);
}