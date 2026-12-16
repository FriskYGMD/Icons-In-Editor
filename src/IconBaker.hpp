#pragma once

#include "IconData.hpp"

enum class BakeQuality : int {
    Low = 0,
    Medium = 1,
    Ultra = 2
};

namespace icon_baker {
    bool bakeIntoEditor(IconConfig const& cfg, BakeQuality quality, TextGameObject* replaceTarget = nullptr);
}