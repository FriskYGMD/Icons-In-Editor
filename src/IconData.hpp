#pragma once

#include <Geode/Geode.hpp>
#include <string>
#include <string_view>
#include <vector>

struct IconConfig {
    IconType type = IconType::Cube;
    int iconID = 1;
    int color1 = 0;
    int color2 = 3;
    int glowColor = -1;
    int riderCubeID = 0;
    std::string customIcon;
    std::string customRider;

    bool supportsRider() const {
        return type == IconType::Ship || type == IconType::Ufo;
    }

    bool hasRider() const {
        return supportsRider() && (riderCubeID > 0 || !customRider.empty());
    }
};

namespace icon_data {
    constexpr int kAnchorObjectID = 914;
    constexpr int kPixelBlockID = 211;
    constexpr float kNonCubeScale = 1.40f;

    std::string serialize(IconConfig const& cfg);
    bool deserialize(std::string_view text, IconConfig& out);

    int packCustomColor(cocos2d::ccColor3B color);
    cocos2d::ccColor3B resolveColor(int colorIdx);
    std::string colorToHex(int colorIdx);
    bool parseHex(std::string_view raw, cocos2d::ccColor3B& out);

    bool cycleFavorite(IconConfig& cfg);
    void savePreset(int slot, IconConfig const& cfg);
    bool loadPreset(int slot, IconConfig& cfg);
}