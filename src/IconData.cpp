#include "IconData.hpp"
#include <algorithm>
#include <cstdint>
#include <iterator>

using namespace geode::prelude;

namespace {
    constexpr std::string_view kPrefix = "gdicon";

    std::string encodeInt16(int value) {
        auto shifted = static_cast<uint16_t>(std::clamp(value + 100, 0, 65535));
        return fmt::format("{:04x}", shifted);
    }

    int decodeInt16(std::string_view text, size_t offset) {
        if (offset + 4 > text.size()) return 0;
        auto parsed = numFromString<uint16_t>(text.substr(offset, 4), 16);
        return parsed ? static_cast<int>(parsed.unwrap()) - 100 : 0;
    }

    std::string stripPipes(std::string value) {
        std::erase(value, '|');
        return value;
    }
}

namespace icon_data {
    std::string serialize(IconConfig const& cfg) {
        std::string result = fmt::format(
            "{}{}{}{}{}{}{}",
            kPrefix,
            encodeInt16(static_cast<int>(cfg.type)),
            encodeInt16(cfg.iconID),
            encodeInt16(cfg.color1),
            encodeInt16(cfg.color2),
            encodeInt16(cfg.glowColor),
            encodeInt16(cfg.riderCubeID)
        );

        if (!cfg.customIcon.empty() || !cfg.customRider.empty()) {
            result += fmt::format("|{}|{}", stripPipes(cfg.customIcon), stripPipes(cfg.customRider));
        }
        return result;
    }

    bool deserialize(std::string_view text, IconConfig& out) {
        if (text.size() < 30 || !text.starts_with(kPrefix)) return false;

        int rawType = decodeInt16(text, 6);
        if (rawType < 0 || rawType > 8) return false;

        out.type = static_cast<IconType>(rawType);
        out.iconID = std::max(1, decodeInt16(text, 10));
        out.color1 = decodeInt16(text, 14);
        out.color2 = decodeInt16(text, 18);
        out.glowColor = decodeInt16(text, 22);
        out.riderCubeID = std::max(0, decodeInt16(text, 26));
        out.customIcon.clear();
        out.customRider.clear();

        if (text.size() > 30 && text[30] == '|') {
            size_t split = text.find('|', 31);
            if (split == std::string_view::npos) {
                out.customIcon = std::string(text.substr(31));
            } else {
                out.customIcon = std::string(text.substr(31, split - 31));
                out.customRider = std::string(text.substr(split + 1));
            }
        }
        return true;
    }

    int packCustomColor(ccColor3B color) {
        int r5 = (color.r >> 3) & 0x1F;
        int g5 = (color.g >> 3) & 0x1F;
        int b5 = (color.b >> 3) & 0x1F;
        return 1000 + ((r5 << 10) | (g5 << 5) | b5);
    }

    ccColor3B resolveColor(int colorIdx) {
        if (colorIdx >= 1000) {
            int packed = colorIdx - 1000;
            uint8_t r5 = (packed >> 10) & 0x1F;
            uint8_t g5 = (packed >> 5) & 0x1F;
            uint8_t b5 = packed & 0x1F;
            return ccColor3B{
                static_cast<uint8_t>((r5 << 3) | (r5 >> 2)),
                static_cast<uint8_t>((g5 << 3) | (g5 >> 2)),
                static_cast<uint8_t>((b5 << 3) | (b5 >> 2))
            };
        }
        return GameManager::get()->colorForIdx(std::max(0, colorIdx));
    }

    std::string colorToHex(int colorIdx) {
        if (colorIdx < 0) return "";
        auto c = resolveColor(colorIdx);
        return fmt::format("{:02X}{:02X}{:02X}", c.r, c.g, c.b);
    }

    bool cycleFavorite(IconConfig& cfg) {
        auto favorites = Mod::get()->getSavedValue<std::vector<std::string>>("favorites", {});
        auto current = serialize(cfg);
        auto it = std::ranges::find(favorites, current);
        if (it == favorites.end()) {
            favorites.push_back(current);
            if (favorites.size() > 50) favorites.erase(favorites.begin());
            Mod::get()->setSavedValue("favorites", favorites);
            return true;
        }

        if (favorites.empty()) return false;
        auto next = std::next(it);
        if (next == favorites.end()) next = favorites.begin();
        IconConfig selected;
        if (!deserialize(*next, selected)) return false;
        cfg = std::move(selected);
        return true;
    }

    void savePreset(int slot, IconConfig const& cfg) {
        if (slot < 0 || slot >= 3) return;
        Mod::get()->setSavedValue<std::string>(fmt::format("preset-{}", slot), serialize(cfg));
    }

    bool loadPreset(int slot, IconConfig& cfg) {
        if (slot < 0 || slot >= 3) return false;
        auto saved = Mod::get()->getSavedValue<std::string>(fmt::format("preset-{}", slot), "");
        return !saved.empty() && deserialize(saved, cfg);
    }

    bool parseHex(std::string_view raw, ccColor3B& out) {
        if (!raw.empty() && raw.front() == '#') raw.remove_prefix(1);
        if (raw.size() != 6) return false;

        auto r = numFromString<uint8_t>(raw.substr(0, 2), 16);
        auto g = numFromString<uint8_t>(raw.substr(2, 2), 16);
        auto b = numFromString<uint8_t>(raw.substr(4, 2), 16);
        if (!r || !g || !b) return false;

        out = ccColor3B{ r.unwrap(), g.unwrap(), b.unwrap() };
        return true;
    }
}