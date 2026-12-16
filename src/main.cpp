#include <Geode/Geode.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/TextGameObject.hpp>
#include <Geode/loader/Dispatch.hpp>
#include <hiimjustin000.more_icons/IconInfo.hpp>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
#include <cstdint>

using namespace geode::prelude;

namespace {
    constexpr int TEXT_OBJECT_ID = 914;
    constexpr int PIXEL_BLOCK_ID = 211;
    constexpr float NON_CUBE_SCALE = 1.40f;
    constexpr int GRID_COLS = 9;
    constexpr int GRID_ROWS = 4;
    constexpr int GRID_PER_PAGE = GRID_COLS * GRID_ROWS;
}

namespace mi_bridge {
    inline std::vector<IconInfo>* getIcons(IconType type) {
        using FnType = std::vector<IconInfo>*(*)(IconType);
        static auto fn = geode::geode_internal::callEventExportListener<FnType>(std::string("hiimjustin000.more_icons/getIcons"));
        return fn ? fn(type) : nullptr;
    }
    inline IconInfo* getIcon(std::string_view name, IconType type) {
        using FnType = IconInfo*(*)(std::string_view, IconType);
        static auto fn = geode::geode_internal::callEventExportListener<FnType>(std::string("hiimjustin000.more_icons/getIcon"));
        return fn ? fn(name, type) : nullptr;
    }
    inline IconInfo* activeIcon(IconType type, bool dual = false) {
        using FnType = IconInfo*(*)(IconType, bool);
        static auto fn = geode::geode_internal::callEventExportListener<FnType>(std::string("hiimjustin000.more_icons/activeIcon"));
        return fn ? fn(type, dual) : nullptr;
    }
    inline std::string getName(IconInfo const* info) {
        if (!info) return "";
        using FnType = const std::string& (IconInfo::*)() const;
        static auto fn = geode::geode_internal::callEventExportListener<FnType>(std::string("hiimjustin000.more_icons/IconInfo::getName"));
        return fn ? fn(info) : std::string();
    }
    inline void updateSimplePlayer(SimplePlayer* player, IconInfo* info) {
        if (!player || !info) return;
        using FnType = void(*)(SimplePlayer*, IconInfo*);
        static auto fn = geode::geode_internal::callEventExportListener<FnType>(std::string("hiimjustin000.more_icons/updateSimplePlayer"));
        if (fn) fn(player, info);
    }
    inline std::vector<std::string> getCustomIconNames(IconType type) {
        std::vector<std::string> names;
        if (auto* icons = getIcons(type)) {
            names.reserve(icons->size());
            for (auto& info : *icons) names.push_back(getName(&info));
        }
        return names;
    }
    inline std::string getActiveCustomIconName(IconType type) {
        if (auto* info = activeIcon(type, false)) return getName(info);
        return "";
    }
}
static std::string encodeVal(int val) {
    uint16_t shifted = static_cast<uint16_t>(std::clamp(val + 100, 0, 65535));
    return fmt::format("{:04x}", shifted);
}

static int decodeVal(std::string_view s, size_t offset) {
    if (offset + 4 > s.size()) return 0;
    auto parsed = numFromString<uint16_t>(s.substr(offset, 4), 16);
    if (!parsed) return 0;
    return static_cast<int>(parsed.unwrap()) - 100;
}

static std::string sanitizeCustomName(std::string s) {
    s.erase(std::remove(s.begin(), s.end(), '|'), s.end());
    return s;
}

static std::string serializeIcon(
    IconType type, int iconID, int col1, int col2, int glowCol, int riderCubeID,
    std::string const& customIcon = "", std::string const& customRider = ""
) {
    std::string base = fmt::format("gdicon{}{}{}{}{}{}",
        encodeVal(static_cast<int>(type)), encodeVal(iconID), encodeVal(col1),
        encodeVal(col2), encodeVal(glowCol), encodeVal(riderCubeID)
    );
    if (!customIcon.empty() || !customRider.empty()) {
        base += fmt::format("|{}|{}", sanitizeCustomName(customIcon), sanitizeCustomName(customRider));
    }
    return base;
}

static bool deserializeIcon(
    std::string const& str, IconType& type, int& iconID, int& col1, int& col2, int& glowCol, int& riderCubeID,
    std::string& customIcon, std::string& customRider
) {
    if (str.size() < 30 || str.rfind("gdicon", 0) != 0) return false;
    int rawType = decodeVal(str, 6);
    if (rawType < 0 || rawType > 8) return false;
    type = static_cast<IconType>(rawType);
    iconID = std::max(1, decodeVal(str, 10));
    col1 = decodeVal(str, 14);
    col2 = decodeVal(str, 18);
    glowCol = decodeVal(str, 22);
    riderCubeID = std::max(0, decodeVal(str, 26));
    customIcon.clear();
    customRider.clear();
    if (str.size() > 30 && str[30] == '|') {
        size_t secondPipe = str.find('|', 31);
        if (secondPipe == std::string::npos) customIcon = str.substr(31);
        else { customIcon = str.substr(31, secondPipe - 31); customRider = str.substr(secondPipe + 1); }
    }
    return true;
}
static int packCustomColor(ccColor3B c) {
    int r5 = (c.r >> 3) & 0x1F;
    int g5 = (c.g >> 3) & 0x1F;
    int b5 = (c.b >> 3) & 0x1F;
    return 1000 + ((r5 << 10) | (g5 << 5) | b5);
}

static ccColor3B resolveColorIdx(int idx) {
    if (idx >= 1000) {
        int packed = idx - 1000;
        uint8_t r5 = (packed >> 10) & 0x1F;
        uint8_t g5 = (packed >> 5) & 0x1F;
        uint8_t b5 = packed & 0x1F;
        return ccColor3B{
            static_cast<uint8_t>((r5 << 3) | (r5 >> 2)),
            static_cast<uint8_t>((g5 << 3) | (g5 >> 2)),
            static_cast<uint8_t>((b5 << 3) | (b5 >> 2))
        };
    }
    return GameManager::sharedState()->colorForIdx(std::max(0, idx));
}

static std::string colorIdxToHex(int idx) {
    if (idx < 0) return "";
    auto c = resolveColorIdx(idx);
    return fmt::format("{:02X}{:02X}{:02X}", c.r, c.g, c.b);
}

static bool parseHexColor(std::string const& raw, ccColor3B& out) {
    std::string s = raw;
    if (!s.empty() && s[0] == '#') s.erase(0, 1);
    if (s.size() != 6) return false;
    auto r = numFromString<uint8_t>(s.substr(0, 2), 16);
    auto g = numFromString<uint8_t>(s.substr(2, 2), 16);
    auto b = numFromString<uint8_t>(s.substr(4, 2), 16);
    if (!r || !g || !b) return false;
    out = ccColor3B{ r.unwrap(), g.unwrap(), b.unwrap() };
    return true;
}

static void applyColorsToPlayer(SimplePlayer* player, int col1, int col2, int glowCol) {
    if (!player) return;
    player->setColor(resolveColorIdx(col1));
    player->setSecondColor(resolveColorIdx(col2));
    player->m_hasGlowOutline = (glowCol >= 0);
    player->updateColors();
    if (glowCol >= 0) player->setGlowOutline(resolveColorIdx(glowCol));
    else player->disableGlowOutline();
}

static int getEquippedIconForType(IconType type) {
    auto gm = GameManager::sharedState();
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

static CCNode* buildIconNode(
    IconType type, int iconID, int col1, int col2, int glowCol, int riderCubeID,
    std::string const& customIcon = "", std::string const& customRider = ""
) {
    auto gm = GameManager::sharedState();
    auto container = CCNode::create();

    if ((type == IconType::Ship || type == IconType::Ufo) && (riderCubeID > 0 || !customRider.empty())) {
        int baseRiderID = std::max(1, riderCubeID);
        gm->loadIcon(baseRiderID, static_cast<int>(IconType::Cube), -1);
        auto rider = SimplePlayer::create(baseRiderID);
        rider->updatePlayerFrame(baseRiderID, IconType::Cube);
        if (!customRider.empty()) {
            if (auto* info = mi_bridge::getIcon(customRider, IconType::Cube)) {
                mi_bridge::updateSimplePlayer(rider, info);
            }
        }
        applyColorsToPlayer(rider, col1, col2, glowCol);
        rider->setScale(0.55f);
        rider->setPosition({ 0.f, (type == IconType::Ship) ? 10.f : 7.f });
        container->addChild(rider, 1);
    }

    int baseMainID = std::max(1, iconID);
    gm->loadIcon(baseMainID, static_cast<int>(type), -1);
    auto mainPlayer = SimplePlayer::create(baseMainID);
    mainPlayer->updatePlayerFrame(baseMainID, type);
    if (!customIcon.empty()) {
        if (auto* info = mi_bridge::getIcon(customIcon, type)) {
            mi_bridge::updateSimplePlayer(mainPlayer, info);
        }
    }
    applyColorsToPlayer(mainPlayer, col1, col2, glowCol);
    mainPlayer->setPosition({ 0.f, 0.f });
    container->addChild(mainPlayer, 2);

    return container;
}

class $modify(IconBaseGameLayer, GJBaseGameLayer) {
    struct Fields {
        std::unordered_map<Ref<GameObject>, Ref<CCNode>> trackedIcons;
    };

    void tryAttachIcon(GameObject* obj) {
        if (!obj || obj->m_objectID != 914 || !m_objectLayer) return;
        detachIcon(obj);

        auto textObj = static_cast<TextGameObject*>(obj);
        IconType type;
        int iconID, col1, col2, glowCol, riderCubeID;
        std::string customIcon, customRider;
        if (!deserializeIcon(textObj->m_text, type, iconID, col1, col2, glowCol, riderCubeID, customIcon, customRider)) return;

        obj->setContentSize({ 30.f, 30.f });
        obj->m_width = 30.f;
        obj->m_height = 30.f;
        obj->updateOrientedBox();
        for (auto* child : CCArrayExt<CCNode*>(obj->getChildren())) child->setVisible(false);

        auto node = buildIconNode(type, iconID, col1, col2, glowCol, riderCubeID, customIcon, customRider);
        node->setPosition(obj->getPosition());
        m_objectLayer->addChild(node, 50);
        m_fields->trackedIcons[obj] = node;
    }

    void detachIcon(GameObject* obj) {
        if (!obj) return;
        auto it = m_fields->trackedIcons.find(obj);
        if (it != m_fields->trackedIcons.end()) {
            if (it->second) it->second->removeFromParent();
            m_fields->trackedIcons.erase(it);
        }
    }

    void syncIcons() {
        for (auto it = m_fields->trackedIcons.begin(); it != m_fields->trackedIcons.end(); ) {
            auto* anchor = it->first.data();
            auto& container = it->second;
            if (!anchor || !container || (!m_objects && !anchor->getParent())) {
                if (container) container->removeFromParent();
                it = m_fields->trackedIcons.erase(it);
                continue;
            }
            bool visible = (anchor->getParent() != nullptr) && !anchor->m_isGroupDisabled && !anchor->m_isHide;
            container->setVisible(visible);
            if (visible) {
                for (auto* child : CCArrayExt<CCNode*>(anchor->getChildren())) child->setVisible(false);
                GLubyte alpha = anchor->getOpacity();
                for (auto* child : CCArrayExt<CCNode*>(container->getChildren())) {
                    if (auto* rgba = typeinfo_cast<CCNodeRGBA*>(child)) {
                        rgba->setCascadeOpacityEnabled(true);
                        rgba->setOpacity(alpha);
                    }
                }
                container->setPosition(anchor->getPosition());
                container->setRotation(anchor->getRotation());
                auto const& txt = static_cast<TextGameObject*>(anchor)->m_text;
                float modeScale = (txt.size() >= 10 && txt.substr(6, 4) != "0064") ? 1.40f : 1.0f;
                container->setScaleX(anchor->getScaleX() * modeScale * (anchor->isFlipX() ? -1.f : 1.f));
                container->setScaleY(anchor->getScaleY() * modeScale * (anchor->isFlipY() ? -1.f : 1.f));
            }
            ++it;
        }
    }
};
class IconGridPopup : public FLAlertLayer {
protected:
    IconType m_type;
    int m_col1, m_col2, m_glowCol, m_page = 0, m_totalPages = 1;
    std::vector<std::string> m_customNames;
    CCMenu* m_gridMenu = nullptr;
    CCLabelBMFont* m_pageLabel = nullptr;
    std::function<void(int, std::string const&)> m_onSelect;
    bool m_closing = false;

    void loadPage(int page) {
        if (!m_gridMenu) return;
        m_gridMenu->removeAllChildren();
        int vanillaMax = std::max(1, GameManager::sharedState()->countForType(m_type));
        int totalIcons = vanillaMax + static_cast<int>(m_customNames.size());
        int cols = 9, rows = 4, perPage = cols * rows;
        m_totalPages = std::max(1, (totalIcons + perPage - 1) / perPage);
        m_page = ((page % m_totalPages) + m_totalPages) % m_totalPages;
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        float cellW = 36.f, cellH = 38.f;
        float startX = winSize.width / 2.f - (cols - 1) * cellW * 0.5f;
        float startY = winSize.height / 2.f + 56.f;
        int startIdx = m_page * perPage, endIdx = std::min(totalIcons, startIdx + perPage);
        for (int linearIdx = startIdx; linearIdx < endIdx; linearIdx++) {
            int slot = linearIdx - startIdx, r = slot / cols, c = slot % cols;
            bool isCustom = (linearIdx >= vanillaMax);
            int vanillaID = isCustom ? 1 : (linearIdx + 1);
            std::string customName = isCustom ? m_customNames[linearIdx - vanillaMax] : "";
            auto holder = CCNode::create();
            holder->setContentSize({ 32.f, 32.f });
            auto iconNode = buildIconNode(m_type, vanillaID, m_col1, m_col2, m_glowCol, 0, customName, "");
            iconNode->setScale(0.82f);
            iconNode->setPosition({ 16.f, 16.f });
            holder->addChild(iconNode);
            auto btn = CCMenuItemExt::createSpriteExtra(holder, [this, vanillaID, customName](CCObject*) {
                if (m_closing) return;
                m_closing = true;
                if (m_onSelect) m_onSelect(vanillaID, customName);
                this->keyBackClicked();
            });
            btn->setPosition({ startX + c * cellW, startY - r * cellH });
            m_gridMenu->addChild(btn);
        }
        if (m_pageLabel) m_pageLabel->setString(fmt::format("Page {} / {}", m_page + 1, m_totalPages).c_str());
    }

    bool init(IconType type, int currentID, std::string const& currentCustom, int col1, int col2, int glowCol, std::function<void(int, std::string const&)> onSelect) {
        if (!FLAlertLayer::init(180)) return false;
        m_type = type; m_col1 = col1; m_col2 = col2; m_glowCol = glowCol; m_onSelect = std::move(onSelect);
        m_customNames = mi_bridge::getCustomIconNames(m_type);
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto bg = CCScale9Sprite::create("GJ_square02.png");
        bg->setContentSize({ 380.f, 240.f }); bg->setPosition(winSize / 2.f); m_mainLayer->addChild(bg);
        auto title = CCLabelBMFont::create("Select Icon", "goldFont.fnt");
        title->setScale(0.72f); title->setPosition({ winSize.width / 2.f, winSize.height / 2.f + 102.f }); m_mainLayer->addChild(title);
        m_buttonMenu = CCMenu::create(); m_buttonMenu->setPosition({ 0.f, 0.f }); m_mainLayer->addChild(m_buttonMenu);
        m_gridMenu = CCMenu::create(); m_gridMenu->setPosition({ 0.f, 0.f }); m_mainLayer->addChild(m_gridMenu);
        auto closeSpr = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png"); closeSpr->setScale(0.72f);
        auto closeBtn = CCMenuItemExt::createSpriteExtra(closeSpr, [this](CCObject*) { this->keyBackClicked(); });
        closeBtn->setPosition({ winSize.width / 2.f - 172.f, winSize.height / 2.f + 102.f }); m_buttonMenu->addChild(closeBtn);
        auto prevSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png"); prevSpr->setScale(0.65f);
        auto prevBtn = CCMenuItemExt::createSpriteExtra(prevSpr, [this](CCObject*) { loadPage(m_page - 1); });
        prevBtn->setPosition({ winSize.width / 2.f - 75.f, winSize.height / 2.f - 98.f }); m_buttonMenu->addChild(prevBtn);
        auto nextSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png"); nextSpr->setFlipX(true); nextSpr->setScale(0.65f);
        auto nextBtn = CCMenuItemExt::createSpriteExtra(nextSpr, [this](CCObject*) { loadPage(m_page + 1); });
        nextBtn->setPosition({ winSize.width / 2.f + 75.f, winSize.height / 2.f - 98.f }); m_buttonMenu->addChild(nextBtn);
        m_pageLabel = CCLabelBMFont::create("Page 1 / 1", "goldFont.fnt"); m_pageLabel->setScale(0.5f);
        m_pageLabel->setPosition({ winSize.width / 2.f, winSize.height / 2.f - 98.f }); m_mainLayer->addChild(m_pageLabel);
        int vanillaMax = std::max(1, GameManager::sharedState()->countForType(m_type));
        int initialLinear = std::max(0, currentID - 1);
        if (!currentCustom.empty()) {
            auto it = std::find(m_customNames.begin(), m_customNames.end(), currentCustom);
            if (it != m_customNames.end()) initialLinear = vanillaMax + static_cast<int>(std::distance(m_customNames.begin(), it));
        }
        loadPage(initialLinear / 36);
        return true;
    }

public:
    static IconGridPopup* create(IconType type, int currentID, std::string const& currentCustom, int col1, int col2, int glowCol, std::function<void(int, std::string const&)> onSelect) {
        auto ret = new IconGridPopup();
        if (ret->init(type, currentID, currentCustom, col1, col2, glowCol, std::move(onSelect))) { ret->autorelease(); return ret; }
        delete ret; return nullptr;
    }
};
class IconPickerPopup : public FLAlertLayer {
protected:
    CCNode* m_previewHolder = nullptr;
    CCLabelBMFont* m_idLabel = nullptr;
    CCLabelBMFont* m_channelLabel = nullptr;
    CCLabelBMFont* m_riderStatusLabel = nullptr;
    CCMenuItemSpriteExtra* m_removeRiderBtn = nullptr;
    geode::TextInput* m_idInput = nullptr;
    geode::TextInput* m_hexInput = nullptr;
    bool m_updatingHex = false;
    bool m_updatingIdInput = false;

    Ref<TextGameObject> m_editingTarget = nullptr;
    IconType m_type = IconType::Cube;
    int m_iconID = 1;
    std::string m_customIconName = "";
    int m_riderCubeID = 0;
    std::string m_customRiderName = "";
    bool m_editingRider = false;
    int m_col1 = 0;
    int m_col2 = 3;
    int m_glowCol = -1;
    int m_activeChannel = 0;
    int m_bakeQuality = 2;

    int getActiveChannelColor() const {
        if (m_activeChannel == 0) return m_col1;
        if (m_activeChannel == 1) return m_col2;
        return m_glowCol;
    }

    void setActiveChannelColor(int val) {
        if (m_activeChannel == 0) m_col1 = val;
        else if (m_activeChannel == 1) m_col2 = val;
        else m_glowCol = val;
    }

    void syncHexInputFromChannel() {
        if (!m_hexInput) return;
        m_updatingHex = true;
        m_hexInput->setString(colorIdxToHex(getActiveChannelColor()));
        m_updatingHex = false;
    }

    bool hasRiderSupport() const {
        return m_type == IconType::Ship || m_type == IconType::Ufo;
    }

    bool hasActiveRider() const {
        return hasRiderSupport() && (m_riderCubeID > 0 || !m_customRiderName.empty());
    }

    void loadEquippedKit() {
        auto gm = GameManager::sharedState();
        m_iconID = getEquippedIconForType(m_type);
        m_customIconName = mi_bridge::getActiveCustomIconName(m_type);
        m_col1 = gm->getPlayerColor();
        m_col2 = gm->getPlayerColor2();
        m_glowCol = gm->getPlayerGlow() ? gm->getPlayerGlowColor() : -1;
        if (hasActiveRider()) {
            m_riderCubeID = getEquippedIconForType(IconType::Cube);
            m_customRiderName = mi_bridge::getActiveCustomIconName(IconType::Cube);
        }
    }

    bool init() {
        if (!FLAlertLayer::init(150)) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto gm = GameManager::sharedState();
        m_iconID = std::max(1, gm->getPlayerFrame());
        m_customIconName = mi_bridge::getActiveCustomIconName(IconType::Cube);
        m_col1 = gm->getPlayerColor();
        m_col2 = gm->getPlayerColor2();
        m_glowCol = gm->getPlayerGlow() ? gm->getPlayerGlowColor() : -1;

        auto bg = CCScale9Sprite::create("GJ_square01.png");
        bg->setContentSize({ 420.f, 290.f });
        bg->setPosition(winSize / 2.f);
        m_mainLayer->addChild(bg);

        auto title = CCLabelBMFont::create("Select Player Icon", "goldFont.fnt");
        title->setScale(0.75f);
        title->setPosition({ winSize.width / 2.f, winSize.height / 2.f + 125.f });
        m_mainLayer->addChild(title);

        m_previewHolder = CCNode::create();
        m_previewHolder->setPosition({ winSize.width / 2.f, winSize.height / 2.f + 50.f });
        m_previewHolder->setScale(1.6f);
        m_mainLayer->addChild(m_previewHolder);

        m_idLabel = CCLabelBMFont::create("Icon #1", "goldFont.fnt");
        m_idLabel->setScale(0.50f);
        m_idLabel->setPosition({ winSize.width / 2.f, winSize.height / 2.f + 12.f });
        m_mainLayer->addChild(m_idLabel);

        struct ModeTab { IconType type; const char* sprite; };
        std::vector<ModeTab> modes = {
            { IconType::Cube, "gj_iconBtn_on_001.png" },
            { IconType::Ship, "gj_shipBtn_on_001.png" },
            { IconType::Ball, "gj_ballBtn_on_001.png" },
            { IconType::Ufo, "gj_birdBtn_on_001.png" },
            { IconType::Wave, "gj_dartBtn_on_001.png" },
            { IconType::Robot, "gj_robotBtn_on_001.png" },
            { IconType::Spider, "gj_spiderBtn_on_001.png" },
            { IconType::Swing, "gj_swingBtn_on_001.png" }
        };

        auto modeMenu = CCMenu::create();
        modeMenu->setPosition({ winSize.width / 2.f, winSize.height / 2.f + 95.f });
        modeMenu->setContentSize({ 340.f, 28.f });
        modeMenu->setLayout(RowLayout::create()->setGap(4.f));

        for (auto& m : modes) {
            auto spr = CCSprite::createWithSpriteFrameName(m.sprite);
            if (!spr) spr = CCSprite::createWithSpriteFrameName("GJ_plusBtn_001.png");
            spr->setScale(0.68f);
            auto tabBtn = CCMenuItemExt::createSpriteExtra(spr, [this, type = m.type](CCObject*) {
                m_type = type;
                m_iconID = getEquippedIconForType(type);
                m_customIconName = mi_bridge::getActiveCustomIconName(type);
                m_riderCubeID = 0;
                m_customRiderName.clear();
                m_editingRider = false;
                updatePreview();
            });
            modeMenu->addChild(tabBtn);
        }
        modeMenu->updateLayout();
        m_mainLayer->addChild(modeMenu);
        m_buttonMenu = CCMenu::create();
        m_buttonMenu->setPosition({ 0.f, 0.f });
        m_mainLayer->addChild(m_buttonMenu);

        auto comboSpr = ButtonSprite::create("+ Cube", "goldFont.fnt", "GJ_button_05.png", 0.48f);
        comboSpr->setScale(0.85f);
        auto comboBtn = CCMenuItemExt::createSpriteExtra(comboSpr, [this](CCObject*) {
            if (!hasRiderSupport()) {
                m_type = IconType::Ship;
                m_iconID = getEquippedIconForType(IconType::Ship);
                m_customIconName = mi_bridge::getActiveCustomIconName(IconType::Ship);
                m_riderCubeID = getEquippedIconForType(IconType::Cube);
                m_customRiderName = mi_bridge::getActiveCustomIconName(IconType::Cube);
                m_editingRider = false;
            } else if (!hasActiveRider()) {
                m_riderCubeID = getEquippedIconForType(IconType::Cube);
                m_customRiderName = mi_bridge::getActiveCustomIconName(IconType::Cube);
                m_editingRider = true;
            } else {
                m_editingRider = !m_editingRider;
            }
            updatePreview();
        });
        comboBtn->setPosition({ winSize.width / 2.f - 158.f, winSize.height / 2.f + 62.f });
        m_buttonMenu->addChild(comboBtn);

        m_riderStatusLabel = CCLabelBMFont::create("", "bigFont.fnt");
        m_riderStatusLabel->setScale(0.28f);
        m_riderStatusLabel->setPosition({ winSize.width / 2.f - 158.f, winSize.height / 2.f + 41.f });
        m_mainLayer->addChild(m_riderStatusLabel);

        auto remRiderSpr = ButtonSprite::create("- Cube", "goldFont.fnt", "GJ_button_06.png", 0.40f);
        remRiderSpr->setScale(0.75f);
        m_removeRiderBtn = CCMenuItemExt::createSpriteExtra(remRiderSpr, [this](CCObject*) {
            m_riderCubeID = 0;
            m_customRiderName.clear();
            m_editingRider = false;
            updatePreview();
        });
        m_removeRiderBtn->setPosition({ winSize.width / 2.f - 158.f, winSize.height / 2.f + 22.f });
        m_removeRiderBtn->setVisible(false);
        m_buttonMenu->addChild(m_removeRiderBtn);

        auto myKitSpr = ButtonSprite::create("My Kit", "goldFont.fnt", "GJ_button_04.png", 0.42f);
        myKitSpr->setScale(0.76f);
        auto myKitBtn = CCMenuItemExt::createSpriteExtra(myKitSpr, [this](CCObject*) {
            loadEquippedKit();
            updatePreview();
        });
        myKitBtn->setPosition({ winSize.width / 2.f + 158.f, winSize.height / 2.f + 78.f });
        m_buttonMenu->addChild(myKitBtn);

        auto closeSpr = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
        closeSpr->setScale(0.75f);
        auto closeBtn = CCMenuItemExt::createSpriteExtra(closeSpr, [this](CCObject*) { this->keyBackClicked(); });
        closeBtn->setPosition({ winSize.width / 2.f - 185.f, winSize.height / 2.f + 125.f });
        m_buttonMenu->addChild(closeBtn);

        auto stepIcon = [this](int delta) {
            bool editCube = hasActiveRider() && m_editingRider;
            IconType targetType = editCube ? IconType::Cube : m_type;
            int& targetID = editCube ? m_riderCubeID : m_iconID;
            std::string& targetCustom = editCube ? m_customRiderName : m_customIconName;

            int vanillaMax = std::max(1, GameManager::sharedState()->countForType(targetType));
            auto customNames = mi_bridge::getCustomIconNames(targetType);
            int total = vanillaMax + static_cast<int>(customNames.size());

            int linearIdx = std::clamp(targetID - 1, 0, vanillaMax - 1);
            if (!targetCustom.empty()) {
                auto it = std::find(customNames.begin(), customNames.end(), targetCustom);
                if (it != customNames.end()) {
                    linearIdx = vanillaMax + static_cast<int>(std::distance(customNames.begin(), it));
                }
            }

            linearIdx = ((linearIdx + delta) % total + total) % total;
            if (linearIdx < vanillaMax) {
                targetID = linearIdx + 1;
                targetCustom.clear();
            } else {
                targetID = 1;
                targetCustom = customNames[linearIdx - vanillaMax];
            }
            updatePreview();
        };

        auto leftSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        leftSpr->setScale(0.7f);
        auto leftBtn = CCMenuItemExt::createSpriteExtra(leftSpr, [stepIcon](CCObject*) { stepIcon(-1); });
        leftBtn->setPosition({ winSize.width / 2.f - 65.f, winSize.height / 2.f + 50.f });
        m_buttonMenu->addChild(leftBtn);

        auto fastLeftSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_02_001.png");
        fastLeftSpr->setScale(0.6f);
        auto fastLeftBtn = CCMenuItemExt::createSpriteExtra(fastLeftSpr, [stepIcon](CCObject*) { stepIcon(-10); });
        fastLeftBtn->setPosition({ winSize.width / 2.f - 105.f, winSize.height / 2.f + 50.f });
        m_buttonMenu->addChild(fastLeftBtn);

        auto rightSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        rightSpr->setFlipX(true);
        rightSpr->setScale(0.7f);
        auto rightBtn = CCMenuItemExt::createSpriteExtra(rightSpr, [stepIcon](CCObject*) { stepIcon(1); });
        rightBtn->setPosition({ winSize.width / 2.f + 65.f, winSize.height / 2.f + 50.f });
        m_buttonMenu->addChild(rightBtn);

        auto fastRightSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_02_001.png");
        fastRightSpr->setFlipX(true);
        fastRightSpr->setScale(0.6f);
        auto fastRightBtn = CCMenuItemExt::createSpriteExtra(fastRightSpr, [stepIcon](CCObject*) { stepIcon(10); });
        fastRightBtn->setPosition({ winSize.width / 2.f + 105.f, winSize.height / 2.f + 50.f });
        m_buttonMenu->addChild(fastRightBtn);
        m_idInput = geode::TextInput::create(74.f, "ID / Name", "bigFont.fnt");
        m_idInput->setScale(0.58f);
        m_idInput->setString("1");
        m_idInput->setPosition({ winSize.width / 2.f + 158.f, winSize.height / 2.f + 50.f });
        m_idInput->setCallback([this](std::string const& str) {
            if (m_updatingIdInput || str.empty()) return;
            bool editCube = hasActiveRider() && m_editingRider;
            IconType targetType = editCube ? IconType::Cube : m_type;
            int& targetID = editCube ? m_riderCubeID : m_iconID;
            std::string& targetCustom = editCube ? m_customRiderName : m_customIconName;

            if (auto parsed = numFromString<int>(str)) {
                int maxIcons = std::max(1, GameManager::sharedState()->countForType(targetType));
                targetID = std::clamp(parsed.unwrap(), 1, maxIcons);
                targetCustom.clear();
                refreshPreviewVisualOnly();
            } else if (auto* info = mi_bridge::getIcon(str, targetType)) {
                targetID = 1;
                targetCustom = mi_bridge::getName(info);
                refreshPreviewVisualOnly();
            }
        });
        m_mainLayer->addChild(m_idInput);

        auto gridSpr = ButtonSprite::create("Grid", "goldFont.fnt", "GJ_button_05.png", 0.45f);
        gridSpr->setScale(0.75f);
        auto gridBtn = CCMenuItemExt::createSpriteExtra(gridSpr, [this](CCObject*) {
            bool editCube = hasActiveRider() && m_editingRider;
            IconType targetType = editCube ? IconType::Cube : m_type;
            int curID = editCube ? m_riderCubeID : m_iconID;
            std::string curCustom = editCube ? m_customRiderName : m_customIconName;

            if (auto grid = IconGridPopup::create(
                targetType, curID, curCustom, m_col1, m_col2, m_glowCol,
                [this, editCube](int pickedID, std::string const& pickedCustom) {
                    if (editCube) {
                        m_riderCubeID = pickedID;
                        m_customRiderName = pickedCustom;
                    } else {
                        m_iconID = pickedID;
                        m_customIconName = pickedCustom;
                    }
                    updatePreview();
                }
            )) {
                grid->show();
            }
        });
        gridBtn->setPosition({ winSize.width / 2.f + 158.f, winSize.height / 2.f + 22.f });
        m_buttonMenu->addChild(gridBtn);

        m_channelLabel = CCLabelBMFont::create("Edit: Col 1", "bigFont.fnt");
        m_channelLabel->setScale(0.32f);
        m_channelLabel->setPosition({ winSize.width / 2.f - 158.f, winSize.height / 2.f - 8.f });
        m_mainLayer->addChild(m_channelLabel);

        static constexpr const char* chNames[] = { "Col 1", "Col 2", "Glow" };
        for (int c = 0; c < 3; c++) {
            auto chSpr = ButtonSprite::create(chNames[c], "goldFont.fnt", "GJ_button_04.png", 0.42f);
            chSpr->setScale(0.76f);
            auto chBtn = CCMenuItemExt::createSpriteExtra(chSpr, [this, c](CCObject*) {
                m_activeChannel = c;
                m_channelLabel->setString(fmt::format("Edit: {}", chNames[c]).c_str());
                syncHexInputFromChannel();
            });
            chBtn->setPosition({ winSize.width / 2.f - 86.f + c * 50.f, winSize.height / 2.f - 8.f });
            m_buttonMenu->addChild(chBtn);
        }

        auto noGlowSpr = ButtonSprite::create("No Glow", "goldFont.fnt", "GJ_button_06.png", 0.40f);
        noGlowSpr->setScale(0.74f);
        auto noGlowBtn = CCMenuItemExt::createSpriteExtra(noGlowSpr, [this](CCObject*) {
            m_glowCol = -1;
            updatePreview();
        });
        noGlowBtn->setPosition({ winSize.width / 2.f + 72.f, winSize.height / 2.f - 8.f });
        m_buttonMenu->addChild(noGlowBtn);

        m_hexInput = geode::TextInput::create(74.f, "#HEX", "bigFont.fnt");
        m_hexInput->setMaxCharCount(7);
        m_hexInput->setFilter("0123456789abcdefABCDEF#");
        m_hexInput->setScale(0.55f);
        m_hexInput->setPosition({ winSize.width / 2.f + 154.f, winSize.height / 2.f - 8.f });
        m_hexInput->setCallback([this](std::string const& str) {
            if (m_updatingHex) return;
            ccColor3B parsed;
            if (parseHexColor(str, parsed)) {
                setActiveChannelColor(packCustomColor(parsed));
                refreshPreviewVisualOnly();
            }
        });
        m_mainLayer->addChild(m_hexInput);

        int totalColors = 107;
        int colsPerRow = 22;
        float startX = winSize.width / 2.f - (colsPerRow - 1) * 8.5f;
        float startY = winSize.height / 2.f - 30.f;

        for (int idx = 0; idx < totalColors; idx++) {
            int row = idx / colsPerRow;
            int col = idx % colsPerRow;
            auto swatch = CCSprite::createWithSpriteFrameName("GJ_colorBtn_001.png");
            if (!swatch) swatch = CCSprite::create("square.png");
            swatch->setColor(gm->colorForIdx(idx));
            swatch->setScale(0.42f);

            auto swatchBtn = CCMenuItemExt::createSpriteExtra(swatch, [this, idx](CCObject*) {
                setActiveChannelColor(idx);
                updatePreview();
            });
            swatchBtn->setPosition({ startX + col * 17.f, startY - row * 15.5f });
            m_buttonMenu->addChild(swatchBtn);
        }

        auto placeSpr = ButtonSprite::create("Place Mod Icon", "goldFont.fnt", "GJ_button_01.png", 0.58f);
        auto placeBtn = CCMenuItemExt::createSpriteExtra(placeSpr, [this](CCObject*) {
            placeIconInEditor();
            this->keyBackClicked();
        });
        placeBtn->setPosition({ winSize.width / 2.f - 122.f, winSize.height / 2.f - 122.f });
        m_buttonMenu->addChild(placeBtn);

        auto bakeSpr = ButtonSprite::create("Bake Vanilla", "goldFont.fnt", "GJ_button_02.png", 0.58f);
        auto bakeBtn = CCMenuItemExt::createSpriteExtra(bakeSpr, [this](CCObject*) {
            bakeVanillaIconInEditor();
            this->keyBackClicked();
        });
        bakeBtn->setPosition({ winSize.width / 2.f + 22.f, winSize.height / 2.f - 122.f });
        m_buttonMenu->addChild(bakeBtn);

        auto qualSpr = ButtonSprite::create("Bake: UHD", "goldFont.fnt", "GJ_button_05.png", 0.48f);
        auto qualBtn = CCMenuItemExt::createSpriteExtra(qualSpr, [this, qualSpr](CCObject*) {
            m_bakeQuality = (m_bakeQuality + 1) % 3;
            static constexpr const char* labels[] = { "Bake: Low", "Bake: Med", "Bake: UHD" };
            qualSpr->setString(labels[m_bakeQuality]);
        });
        qualBtn->setPosition({ winSize.width / 2.f + 148.f, winSize.height / 2.f - 122.f });
        m_buttonMenu->addChild(qualBtn);

        updatePreview();
        return true;
    }
    void refreshPreviewVisualOnly() {
        m_previewHolder->removeAllChildren();
        m_previewHolder->addChild(buildIconNode(
            m_type, m_iconID, m_col1, m_col2, m_glowCol, m_riderCubeID,
            m_customIconName, m_customRiderName
        ));

        std::string mainDisp = !m_customIconName.empty() ? m_customIconName : fmt::format("#{}", m_iconID);
        if (hasActiveRider()) {
            const char* modeName = (m_type == IconType::Ship) ? "Ship" : "UFO";
            std::string riderDisp = !m_customRiderName.empty() ? m_customRiderName : fmt::format("#{}", m_riderCubeID);
            m_idLabel->setString(fmt::format("{} {} + Cube {}", modeName, mainDisp, riderDisp).c_str());
            m_riderStatusLabel->setString(m_editingRider ? "Arrows: Cube" : fmt::format("Arrows: {}", modeName).c_str());
        } else {
            m_idLabel->setString(
                !m_customIconName.empty() ? m_customIconName.c_str() : fmt::format("Icon #{}", m_iconID).c_str()
            );
            m_riderStatusLabel->setString("");
        }
        if (m_removeRiderBtn) m_removeRiderBtn->setVisible(hasActiveRider());
    }

    void updatePreview() {
        refreshPreviewVisualOnly();
        if (m_idInput) {
            bool editCube = hasActiveRider() && m_editingRider;
            m_updatingIdInput = true;
            if (editCube) {
                m_idInput->setString(!m_customRiderName.empty() ? m_customRiderName : fmt::format("{}", m_riderCubeID));
            } else {
                m_idInput->setString(!m_customIconName.empty() ? m_customIconName : fmt::format("{}", m_iconID));
            }
            m_updatingIdInput = false;
        }
        syncHexInputFromChannel();
    }

    void placeIconInEditor() {
        auto lel = LevelEditorLayer::get();
        if (!lel || !lel->m_editorUI) return;

        auto serialized = serializeIcon(
            m_type, m_iconID, m_col1, m_col2, m_glowCol, m_riderCubeID,
            m_customIconName, m_customRiderName
        );

        if (m_editingTarget) {
            m_editingTarget->updateTextObject(serialized, false);
            lel->m_editorUI->selectObject(m_editingTarget, true);
            lel->m_editorUI->updateButtons();
            return;
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto centerPos = lel->m_objectLayer->convertToNodeSpace(winSize / 2.f);
        centerPos.x = std::floor(centerPos.x / 30.f) * 30.f + 15.f;
        centerPos.y = std::floor(centerPos.y / 30.f) * 30.f + 15.f;

        auto obj = static_cast<TextGameObject*>(lel->createObject(914, centerPos, false));
        if (!obj) return;

        obj->updateTextObject(serialized, false);

        lel->m_editorUI->selectObject(obj, true);
        lel->m_editorUI->updateButtons();
    }

    void bakeVanillaIconInEditor() {
        auto lel = LevelEditorLayer::get();
        if (!lel || !lel->m_editorUI || !lel->m_levelSettings || !lel->m_levelSettings->m_effectManager) return;

        static constexpr int resOptions[] = { 64, 112, 192 };
        const int res = resOptions[std::clamp(m_bakeQuality, 0, 2)];
        auto rt = CCRenderTexture::create(res, res, kCCTexture2DPixelFormat_RGBA8888);
        if (!rt) return;

        auto node = buildIconNode(
            m_type, m_iconID, m_col1, m_col2, m_glowCol, m_riderCubeID,
            m_customIconName, m_customRiderName
        );
        node->setPosition({ res * 0.5f, res * 0.5f });
        float fitScale = res / 56.f;
        node->setScale(fitScale * ((m_type != IconType::Cube) ? 1.40f : 1.0f));

        node->onEnter();
        rt->beginWithClear(0.f, 0.f, 0.f, 0.f);
        node->visit();
        rt->end();
        node->onExit();

        auto img = rt->newCCImage();
        if (!img) return;

        unsigned char* data = img->getData();
        int w = img->getWidth();
        int h = img->getHeight();

        int minX = w, maxX = -1, minY = h, maxY = -1;
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                int idx = ((h - 1 - y) * w + x) * 4;
                if (data[idx + 3] >= 140) {
                    minX = std::min(minX, x);
                    maxX = std::max(maxX, x);
                    minY = std::min(minY, y);
                    maxY = std::max(maxY, y);
                }
            }
        }
        if (maxX < minX || maxY < minY) {
            img->release();
            return;
        }
        int bw = maxX - minX + 1;
        int bh = maxY - minY + 1;
        struct Pixel { bool solid = false; uint8_t r = 0, g = 0, b = 0; bool visited = false; };
        std::vector<Pixel> grid(bw * bh);

        for (int y = 0; y < bh; y++) {
            for (int x = 0; x < bw; x++) {
                int idx = ((h - 1 - (minY + y)) * w + (minX + x)) * 4;
                unsigned char a = data[idx + 3];
                if (a < 140) continue;

                int r = std::min(255, (int(data[idx + 0]) * 255) / a);
                int g = std::min(255, (int(data[idx + 1]) * 255) / a);
                int b = std::min(255, (int(data[idx + 2]) * 255) / a);

                uint8_t qr = static_cast<uint8_t>(std::min(255, ((r + 16) / 32) * 32));
                uint8_t qg = static_cast<uint8_t>(std::min(255, ((g + 16) / 32) * 32));
                uint8_t qb = static_cast<uint8_t>(std::min(255, ((b + 16) / 32) * 32));

                grid[y * bw + x] = { true, qr, qg, qb, false };
            }
        }
        img->release();

        CCPoint centerPos;
        if (m_editingTarget) {
            centerPos = m_editingTarget->getPosition();
        } else {
            auto winSize = CCDirector::sharedDirector()->getWinSize();
            centerPos = lel->m_objectLayer->convertToNodeSpace(winSize / 2.f);
            centerPos.x = std::floor(centerPos.x / 30.f) * 30.f + 15.f;
            centerPos.y = std::floor(centerPos.y / 30.f) * 30.f + 15.f;
        }

        const float targetBlockSize = 30.f;
        const float pixelSize = targetBlockSize / static_cast<float>(std::max(bw, bh));
        const float baseScale = pixelSize / 30.f;

        auto em = lel->m_levelSettings->m_effectManager;
        std::unordered_map<uint32_t, int> paletteToChannel;
        std::unordered_set<int> usedChannels;

        if (lel->m_objects) {
            for (auto* obj : CCArrayExt<GameObject*>(lel->m_objects)) {
                if (obj->m_detailColor && obj->m_detailColor->m_colorID > 0 && obj->m_detailColor->m_colorID < 1000) {
                    usedChannels.insert(obj->m_detailColor->m_colorID);
                }
                if (obj->m_baseColor && obj->m_baseColor->m_colorID > 0 && obj->m_baseColor->m_colorID < 1000) {
                    usedChannels.insert(obj->m_baseColor->m_colorID);
                }
            }
        }

        int nextFreeChannel = 100;
        auto getChannelForRGB = [&](uint8_t r, uint8_t g, uint8_t b) -> int {
            uint32_t key = (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | b;
            auto it = paletteToChannel.find(key);
            if (it != paletteToChannel.end()) return it->second;

            while (nextFreeChannel < 900 && usedChannels.count(nextFreeChannel)) nextFreeChannel++;
            int ch = std::min(900, nextFreeChannel++);
            usedChannels.insert(ch);

            if (auto action = em->getColorAction(ch)) {
                action->m_colorID = ch;
                action->m_fromColor = ccColor3B{ r, g, b };
                action->m_color = ccColor3B{ r, g, b };
                action->m_fromOpacity = 1.f;
                action->m_currentOpacity = 1.f;
                action->m_blending = false;
                action->m_playerColor = -1;
                action->m_copyID = 0;
            }
            paletteToChannel[key] = ch;
            return ch;
        };

        auto sameColor = [](Pixel const& a, Pixel const& b) {
            return b.solid && !b.visited && a.r == b.r && a.g == b.g && a.b == b.b;
        };

        auto createdObjs = CCArray::create();
        for (int y = 0; y < bh; y++) {
            for (int x = 0; x < bw; x++) {
                auto& start = grid[y * bw + x];
                if (!start.solid || start.visited) continue;

                int rectW = 1;
                while (x + rectW < bw && rectW < 64 && sameColor(start, grid[y * bw + (x + rectW)])) rectW++;

                int rectH = 1;
                while (y + rectH < bh && rectH < 64) {
                    bool rowMatches = true;
                    for (int dx = 0; dx < rectW; dx++) {
                        if (!sameColor(start, grid[(y + rectH) * bw + (x + dx)])) { rowMatches = false; break; }
                    }
                    if (!rowMatches) break;
                    rectH++;
                }

                for (int dy = 0; dy < rectH; dy++) {
                    for (int dx = 0; dx < rectW; dx++) grid[(y + dy) * bw + (x + dx)].visited = true;
                }

                float worldX = centerPos.x + ((x + rectW * 0.5f) - bw * 0.5f) * pixelSize;
                float worldY = centerPos.y + ((y + rectH * 0.5f) - bh * 0.5f) * pixelSize;

                auto block = lel->createObject(211, { worldX, worldY }, false);
                if (block) {
                    block->updateCustomScaleX(baseScale * (rectW + 0.08f));
                    block->updateCustomScaleY(baseScale * (rectH + 0.08f));
                    block->updateOrientedBox();
                    block->m_zLayer = ZLayer::T1;
                    block->m_zOrder = 10;

                    int ch = getChannelForRGB(start.r, start.g, start.b);
                    if (block->m_baseColor) {
                        block->m_baseColor->m_colorID = ch;
                        block->m_baseColor->m_usesHSV = false;
                    }
                    block->setObjectColor({ start.r, start.g, start.b });
                    createdObjs->addObject(block);
                }
            }
        }

        if (createdObjs->count() > 0) {
            if (m_editingTarget) {
                lel->removeObject(m_editingTarget, false);
                m_editingTarget = nullptr;
            }
            lel->m_editorUI->selectObjects(createdObjs, true);
            lel->m_editorUI->updateButtons();
            Notification::create(fmt::format("Baked {} objects", createdObjs->count()), NotificationIcon::Success)->show();
        }
    }

public:
    void loadExisting(
        TextGameObject* target, IconType type, int iconID, int col1, int col2, int glowCol, int riderCubeID,
        std::string const& customIcon = "", std::string const& customRider = ""
    ) {
        m_editingTarget = target;
        m_type = type;
        m_iconID = iconID;
        m_customIconName = customIcon;
        m_col1 = col1;
        m_col2 = col2;
        m_glowCol = glowCol;
        m_riderCubeID = riderCubeID;
        m_customRiderName = customRider;
        updatePreview();
    }

    static IconPickerPopup* create() {
        auto ret = new IconPickerPopup();
        if (ret->init()) { ret->autorelease(); return ret; }
        delete ret;
        return nullptr;
    }
};

class $modify(IconTextGameObject, TextGameObject) {
    void updateTextObject(std::string text, bool p1) {
        TextGameObject::updateTextObject(text, p1);
        if (auto layer = GJBaseGameLayer::get()) static_cast<IconBaseGameLayer*>(layer)->tryAttachIcon(this);
    }
};

class $modify(MyLevelEditorLayer, LevelEditorLayer) {
    void onExit() {
        static_cast<IconBaseGameLayer*>(static_cast<GJBaseGameLayer*>(this))->m_fields->trackedIcons.clear();
        LevelEditorLayer::onExit();
    }
    void postUpdate(float dt) {
        LevelEditorLayer::postUpdate(dt);
        static_cast<IconBaseGameLayer*>(static_cast<GJBaseGameLayer*>(this))->syncIcons();
    }
    void addSpecial(GameObject* obj) {
        LevelEditorLayer::addSpecial(obj);
        static_cast<IconBaseGameLayer*>(static_cast<GJBaseGameLayer*>(this))->tryAttachIcon(obj);
    }
    void reattachMissingIcons() {
        if (!m_objects) return;
        auto base = static_cast<IconBaseGameLayer*>(static_cast<GJBaseGameLayer*>(this));
        for (auto* obj : CCArrayExt<GameObject*>(m_objects)) {
            if (obj->m_objectID == 914 && !base->m_fields->trackedIcons.count(obj)) base->tryAttachIcon(obj);
        }
    }
    void undoLastAction() { LevelEditorLayer::undoLastAction(); reattachMissingIcons(); }
    void redoLastAction() { LevelEditorLayer::redoLastAction(); reattachMissingIcons(); }
    void removeObject(GameObject* obj, bool noUndo) {
        static_cast<IconBaseGameLayer*>(static_cast<GJBaseGameLayer*>(this))->detachIcon(obj);
        LevelEditorLayer::removeObject(obj, noUndo);
    }
    void removeSpecial(GameObject* obj) {
        static_cast<IconBaseGameLayer*>(static_cast<GJBaseGameLayer*>(this))->detachIcon(obj);
        LevelEditorLayer::removeSpecial(obj);
    }
    bool init(GJGameLevel* level, bool noUI) {
        if (!LevelEditorLayer::init(level, noUI)) return false;
        if (m_objects) {
            auto base = static_cast<IconBaseGameLayer*>(static_cast<GJBaseGameLayer*>(this));
            for (auto* obj : CCArrayExt<GameObject*>(m_objects)) base->tryAttachIcon(obj);
        }
        return true;
    }
};

class $modify(MyPlayLayer, PlayLayer) {
    void onExit() {
        static_cast<IconBaseGameLayer*>(static_cast<GJBaseGameLayer*>(this))->m_fields->trackedIcons.clear();
        PlayLayer::onExit();
    }
    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        static_cast<IconBaseGameLayer*>(static_cast<GJBaseGameLayer*>(this))->syncIcons();
    }
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        if (m_objects) {
            auto base = static_cast<IconBaseGameLayer*>(static_cast<GJBaseGameLayer*>(this));
            for (auto* obj : CCArrayExt<GameObject*>(m_objects)) base->tryAttachIcon(obj);
        }
    }
};

class $modify(MyEditorUI, EditorUI) {
    void editObjectSpecial(int p0) {
        if (m_selectedObject && m_selectedObject->m_objectID == TEXT_OBJECT_ID) {
            auto textObj = static_cast<TextGameObject*>(m_selectedObject);
            IconType t;
            int id, c1, c2, g, r;
            std::string customIcon, customRider;
            if (deserializeIcon(textObj->m_text, t, id, c1, c2, g, r, customIcon, customRider)) {
                if (auto popup = IconPickerPopup::create()) {
                    popup->loadExisting(textObj, t, id, c1, c2, g, r, customIcon, customRider);
                    popup->show();
                }
                return;
            }
        }
        EditorUI::editObjectSpecial(p0);
    }

    CCArray* pasteObjects(std::string str, bool p1, bool p2) {
        auto objs = EditorUI::pasteObjects(str, p1, p2);
        if (objs && m_editorLayer) {
            auto base = static_cast<IconBaseGameLayer*>(static_cast<GJBaseGameLayer*>(m_editorLayer));
            for (auto* obj : CCArrayExt<GameObject*>(objs)) base->tryAttachIcon(obj);
        }
        return objs;
    }

    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;
        auto spr = ButtonSprite::create("ICONS", "goldFont.fnt", "GJ_button_01.png", 0.55f);
        auto btn = CCMenuItemExt::createSpriteExtra(spr, [](CCObject*) {
            if (auto popup = IconPickerPopup::create()) popup->show();
        });
        btn->setID("place-player-icon-btn"_spr);
        if (auto menu = this->getChildByID("editor-buttons-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        } else if (auto topMenu = this->getChildByID("settings-menu")) {
            topMenu->addChild(btn);
            topMenu->updateLayout();
        } else {
            auto winSize = CCDirector::sharedDirector()->getWinSize();
            auto fallbackMenu = CCMenu::create();
            fallbackMenu->setID("place-player-icon-menu"_spr);
            fallbackMenu->setPosition({ winSize.width - 185.f, winSize.height - 80.f });
            fallbackMenu->addChild(btn);
            this->addChild(fallbackMenu, 999);
        }
        return true;
    }
};
