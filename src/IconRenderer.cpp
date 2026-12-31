#include "IconRenderer.hpp"
#include <Geode/loader/Dispatch.hpp>
#include <hiimjustin000.more_icons/IconInfo.hpp>
#include <algorithm>

using namespace geode::prelude;

namespace {
    template <typename Fn>
    Fn queryMoreIconsFn(std::string eventID) {
        Fn ptr = nullptr;
        geode::Dispatch<Fn*>(std::move(eventID)).send(&ptr);
        return ptr;
    }

    std::vector<IconInfo>* fetchCustomIconList(IconType type) {
        using Fn = std::vector<IconInfo>*(*)(IconType);
        static auto fn = queryMoreIconsFn<Fn>("hiimjustin000.more_icons/getIcons");
        return fn ? fn(type) : nullptr;
    }

    IconInfo* findCustomIcon(std::string_view name, IconType type) {
        using Fn = IconInfo*(*)(std::string_view, IconType);
        static auto fn = queryMoreIconsFn<Fn>("hiimjustin000.more_icons/getIcon");
        return fn ? fn(name, type) : nullptr;
    }

    IconInfo* fetchActiveCustomIcon(IconType type) {
        using Fn = IconInfo*(*)(IconType, bool);
        static auto fn = queryMoreIconsFn<Fn>("hiimjustin000.more_icons/activeIcon");
        return fn ? fn(type, false) : nullptr;
    }

    std::string readCustomIconName(IconInfo const* info) {
        if (!info) return "";
        using Fn = const std::string& (IconInfo::*)() const;
        static auto fn = queryMoreIconsFn<Fn>("hiimjustin000.more_icons/IconInfo::getName");
        return fn ? (info->*fn)() : std::string{};
    }

    void applyCustomIconToPlayer(SimplePlayer* player, IconInfo* info) {
        if (!player || !info) return;
        using Fn = void(*)(SimplePlayer*, IconInfo*);
        static auto fn = queryMoreIconsFn<Fn>("hiimjustin000.more_icons/updateSimplePlayer");
        if (fn) fn(player, info);
    }

    void applyColors(SimplePlayer* player, IconConfig const& cfg) {
        if (!player) return;
        player->setColor(icon_data::resolveColor(cfg.color1));
        player->setSecondColor(icon_data::resolveColor(cfg.color2));
        player->m_hasGlowOutline = (cfg.glowColor >= 0);
        player->updateColors();

        if (cfg.glowColor >= 0) {
            player->setGlowOutline(icon_data::resolveColor(cfg.glowColor));
        } else {
            player->disableGlowOutline();
        }
    }
}

namespace icon_renderer {
    std::vector<std::string> getCustomIconNames(IconType type) {
        std::vector<std::string> names;
        if (auto* icons = fetchCustomIconList(type)) {
            names.reserve(icons->size());
            for (auto const& info : *icons) {
                names.push_back(readCustomIconName(&info));
            }
        }
        return names;
    }

    std::string getActiveCustomIconName(IconType type) {
        return readCustomIconName(fetchActiveCustomIcon(type));
    }

    bool hasCustomIcon(std::string_view name, IconType type) {
        return !name.empty() && findCustomIcon(name, type) != nullptr;
    }

    int getEquippedVanillaID(IconType type) {
        auto* gm = GameManager::get();
        switch (type) {
            case IconType::Ship:   return std::max(1, gm->getPlayerShip());
            case IconType::Ball:   return std::max(1, gm->getPlayerBall());
            case IconType::Ufo:    return std::max(1, gm->getPlayerBird());
            case IconType::Wave:   return std::max(1, gm->getPlayerDart());
            case IconType::Robot:  return std::max(1, gm->getPlayerRobot());
            case IconType::Spider: return std::max(1, gm->getPlayerSpider());
            case IconType::Swing:  return std::max(1, gm->getPlayerSwing());
            default:               return std::max(1, gm->getPlayerFrame());
        }
    }

    IconConfig getEquippedKit(IconType type, bool includeRider) {
        auto* gm = GameManager::get();
        IconConfig cfg;
        cfg.type = type;
        cfg.iconID = getEquippedVanillaID(type);
        cfg.customIcon = getActiveCustomIconName(type);
        cfg.color1 = gm->getPlayerColor();
        cfg.color2 = gm->getPlayerColor2();
        cfg.glowColor = gm->getPlayerGlow() ? gm->getPlayerGlowColor() : -1;

        if (includeRider && cfg.supportsRider()) {
            cfg.riderCubeID = getEquippedVanillaID(IconType::Cube);
            cfg.customRider = getActiveCustomIconName(IconType::Cube);
        }
        return cfg;
    }

    CCNode* buildIconNode(IconConfig const& cfg) {
        auto* gm = GameManager::get();
        auto* container = CCNode::create();
        if (!gm || !container) return container;

        if (cfg.hasRider()) {
            int riderID = std::max(1, cfg.riderCubeID);
            gm->loadIcon(riderID, static_cast<int>(IconType::Cube), -1);
            auto* rider = SimplePlayer::create(riderID);
            if (rider) {
                rider->updatePlayerFrame(riderID, IconType::Cube);
                if (!cfg.customRider.empty()) {
                    applyCustomIconToPlayer(rider, findCustomIcon(cfg.customRider, IconType::Cube));
                }
                applyColors(rider, cfg);
                rider->setScale(0.55f);
                rider->setPosition({ 0.f, (cfg.type == IconType::Ship) ? 10.f : 7.f });
                container->addChild(rider, 1);
            }
        }

        int mainID = std::max(1, cfg.iconID);
        gm->loadIcon(mainID, static_cast<int>(cfg.type), -1);
        auto* mainPlayer = SimplePlayer::create(mainID);
        if (mainPlayer) {
            mainPlayer->updatePlayerFrame(mainID, cfg.type);
            if (!cfg.customIcon.empty()) {
                applyCustomIconToPlayer(mainPlayer, findCustomIcon(cfg.customIcon, cfg.type));
            }
            applyColors(mainPlayer, cfg);
            mainPlayer->setPosition({ 0.f, 0.f });
            container->addChild(mainPlayer, 2);
        }

        return container;
    }
}