#include "IconPopups.hpp"
#include "IconRenderer.hpp"
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace {
    constexpr int kGridCols = 9;
    constexpr int kGridRows = 4;
    constexpr int kGridPageSize = kGridCols * kGridRows;

    const char* modeLabel(IconType type) {
        return type == IconType::Ship ? "Ship" : "UFO";
    }

    const char* qualityLabel(BakeQuality quality) {
        switch (quality) {
            case BakeQuality::Low:    return "Bake: Low";
            case BakeQuality::Medium: return "Bake: Med";
            default:                  return "Bake: UHD";
        }
    }
}

IconGridPopup* IconGridPopup::create(IconConfig const& cfg, std::function<void(int, std::string const&)> onSelect) {
    auto* ret = new IconGridPopup();
    if (ret->init(cfg, std::move(onSelect))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool IconGridPopup::init(IconConfig const& cfg, std::function<void(int, std::string const&)> onSelect) {
    if (!Popup::init(380.f, 240.f, "GJ_square02.png")) return false;

    setTitle("Select Icon");
    m_previewCfg = cfg;
    m_previewCfg.riderCubeID = 0;
    m_previewCfg.customRider.clear();
    m_onSelect = std::move(onSelect);
    m_customNames = icon_renderer::getCustomIconNames(m_previewCfg.type);

    m_gridMenu = CCMenu::create();
    m_gridMenu->setContentSize({ 330.f, 152.f });
    m_gridMenu->setLayout(
        RowLayout::create()
            ->setGrowCrossAxis(true)
            ->setCrossAxisOverflow(false)
            ->setGap(4.f)
    );
    m_mainLayer->addChildAtPosition(m_gridMenu, Anchor::Center, { 0.f, 4.f });

    auto* navMenu = CCMenu::create();
    navMenu->setContentSize({ 220.f, 28.f });
    navMenu->setLayout(RowLayout::create()->setGap(16.f));

    auto* prevSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    prevSpr->setScale(0.62f);
    auto* prevBtn = CCMenuItemExt::createSpriteExtra(prevSpr, [this](CCObject*) { loadPage(m_page - 1); });

    m_pageLabel = CCLabelBMFont::create("Page 1 / 1", "goldFont.fnt");
    m_pageLabel->setScale(0.5f);

    auto* nextSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    nextSpr->setFlipX(true);
    nextSpr->setScale(0.62f);
    auto* nextBtn = CCMenuItemExt::createSpriteExtra(nextSpr, [this](CCObject*) { loadPage(m_page + 1); });

    navMenu->addChild(prevBtn);
    navMenu->addChild(m_pageLabel);
    navMenu->addChild(nextBtn);
    navMenu->updateLayout();
    m_mainLayer->addChildAtPosition(navMenu, Anchor::Bottom, { 0.f, 22.f });

    int vanillaCount = std::max(1, GameManager::get()->countForType(m_previewCfg.type));
    int startIndex = std::max(0, m_previewCfg.iconID - 1);
    if (!m_previewCfg.customIcon.empty()) {
        if (auto it = std::ranges::find(m_customNames, m_previewCfg.customIcon); it != m_customNames.end()) {
            startIndex = vanillaCount + static_cast<int>(std::distance(m_customNames.begin(), it));
        }
    }

    loadPage(startIndex / kGridPageSize);
    return true;
}

void IconGridPopup::loadPage(int page) {
    if (!m_gridMenu) return;
    m_gridMenu->removeAllChildren();

    int vanillaCount = std::max(1, GameManager::get()->countForType(m_previewCfg.type));
    int totalCount = vanillaCount + static_cast<int>(m_customNames.size());

    m_totalPages = std::max(1, (totalCount + kGridPageSize - 1) / kGridPageSize);
    m_page = ((page % m_totalPages) + m_totalPages) % m_totalPages;

    int startIdx = m_page * kGridPageSize;
    int endIdx = std::min(totalCount, startIdx + kGridPageSize);

    for (int idx = startIdx; idx < endIdx; ++idx) {
        bool isCustom = idx >= vanillaCount;
        IconConfig cellCfg = m_previewCfg;
        cellCfg.iconID = isCustom ? 1 : (idx + 1);
        cellCfg.customIcon = isCustom ? m_customNames[idx - vanillaCount] : "";

        auto* holder = CCNode::create();
        holder->setContentSize({ 32.f, 32.f });

        auto* iconNode = icon_renderer::buildIconNode(cellCfg);
        iconNode->setScale(0.8f);
        holder->addChildAtPosition(iconNode, Anchor::Center);

        auto* btn = CCMenuItemExt::createSpriteExtra(holder, [this, id = cellCfg.iconID, custom = cellCfg.customIcon](CCObject*) {
            if (m_onSelect) m_onSelect(id, custom);
            this->onClose(nullptr);
        });
        m_gridMenu->addChild(btn);
    }

    m_gridMenu->updateLayout();
    if (m_pageLabel) {
        m_pageLabel->setString(fmt::format("Page {} / {}", m_page + 1, m_totalPages).c_str());
    }
}
IconPickerPopup* IconPickerPopup::create(TextGameObject* editTarget) {
    auto* ret = new IconPickerPopup();
    if (ret->init(editTarget)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

int IconPickerPopup::activeColor() const {
    if (m_colorChannel == 0) return m_cfg.color1;
    if (m_colorChannel == 1) return m_cfg.color2;
    return m_cfg.glowColor;
}

void IconPickerPopup::setActiveColor(int value) {
    if (m_colorChannel == 0) m_cfg.color1 = value;
    else if (m_colorChannel == 1) m_cfg.color2 = value;
    else m_cfg.glowColor = value;
}

bool IconPickerPopup::init(TextGameObject* editTarget) {
    if (!Popup::init(420.f, 290.f, "GJ_square01.png")) return false;

    setTitle("Select Player Icon");
    m_editTarget = editTarget;

    if (m_editTarget) {
        icon_data::deserialize(m_editTarget->m_text, m_cfg);
    } else {
        m_cfg = icon_renderer::getEquippedKit(IconType::Cube, false);
    }

    struct ModeTab { IconType type; const char* sprite; };
    static constexpr ModeTab kModes[] = {
        { IconType::Cube,   "gj_iconBtn_on_001.png" },
        { IconType::Ship,   "gj_shipBtn_on_001.png" },
        { IconType::Ball,   "gj_ballBtn_on_001.png" },
        { IconType::Ufo,    "gj_birdBtn_on_001.png" },
        { IconType::Wave,   "gj_dartBtn_on_001.png" },
        { IconType::Robot,  "gj_robotBtn_on_001.png" },
        { IconType::Spider, "gj_spiderBtn_on_001.png" },
        { IconType::Swing,  "gj_swingBtn_on_001.png" }
    };

    auto* modeMenu = CCMenu::create();
    modeMenu->setContentSize({ 340.f, 28.f });
    modeMenu->setLayout(RowLayout::create()->setGap(4.f));

    for (auto const& mode : kModes) {
        auto* spr = CCSprite::createWithSpriteFrameName(mode.sprite);
        if (!spr) spr = CCSprite::createWithSpriteFrameName("GJ_plusBtn_001.png");
        spr->setScale(0.68f);

        modeMenu->addChild(CCMenuItemExt::createSpriteExtra(spr, [this, type = mode.type](CCObject*) {
            m_cfg.type = type;
            m_cfg.iconID = icon_renderer::getEquippedVanillaID(type);
            m_cfg.customIcon = icon_renderer::getActiveCustomIconName(type);
            m_cfg.riderCubeID = 0;
            m_cfg.customRider.clear();
            m_editingRider = false;
            refreshAll();
        }));
    }
    modeMenu->updateLayout();
    m_mainLayer->addChildAtPosition(modeMenu, Anchor::Top, { 0.f, -46.f });

    m_previewHolder = CCNode::create();
    m_previewHolder->setScale(1.6f);
    m_mainLayer->addChildAtPosition(m_previewHolder, Anchor::Center, { 0.f, 52.f });

    m_nameLabel = CCLabelBMFont::create("Icon #1", "goldFont.fnt");
    m_nameLabel->setScale(0.50f);
    m_mainLayer->addChildAtPosition(m_nameLabel, Anchor::Center, { 0.f, 14.f });

    auto* arrowMenu = CCMenu::create();
    arrowMenu->setContentSize({ 240.f, 34.f });
    arrowMenu->setLayout(RowLayout::create()->setGap(16.f));

    auto makeArrow = [](const char* frame, float scale, bool flipX, auto callback) {
        auto* spr = CCSprite::createWithSpriteFrameName(frame);
        spr->setScale(scale);
        spr->setFlipX(flipX);
        return CCMenuItemExt::createSpriteExtra(spr, std::move(callback));
    };

    arrowMenu->addChild(makeArrow("GJ_arrow_02_001.png", 0.6f, false, [this](CCObject*) { stepIcon(-10); }));
    arrowMenu->addChild(makeArrow("GJ_arrow_01_001.png", 0.7f, false, [this](CCObject*) { stepIcon(-1); }));

    auto* spacer = CCNode::create();
    spacer->setContentSize({ 76.f, 1.f });
    arrowMenu->addChild(spacer);

    arrowMenu->addChild(makeArrow("GJ_arrow_01_001.png", 0.7f, true, [this](CCObject*) { stepIcon(1); }));
    arrowMenu->addChild(makeArrow("GJ_arrow_02_001.png", 0.6f, true, [this](CCObject*) { stepIcon(10); }));
    arrowMenu->updateLayout();
    m_mainLayer->addChildAtPosition(arrowMenu, Anchor::Center, { 0.f, 52.f });

    auto* riderMenu = CCMenu::create();
    riderMenu->setContentSize({ 84.f, 64.f });
    riderMenu->setLayout(ColumnLayout::create()->setGap(4.f)->setAxisReverse(true));

    auto* comboSpr = ButtonSprite::create("+ Cube", "goldFont.fnt", "GJ_button_05.png", 0.45f);
    comboSpr->setScale(0.82f);
    riderMenu->addChild(CCMenuItemExt::createSpriteExtra(comboSpr, [this](CCObject*) {
        if (!m_cfg.supportsRider()) {
            m_cfg.type = IconType::Ship;
            m_cfg.iconID = icon_renderer::getEquippedVanillaID(IconType::Ship);
            m_cfg.customIcon = icon_renderer::getActiveCustomIconName(IconType::Ship);
            m_cfg.riderCubeID = icon_renderer::getEquippedVanillaID(IconType::Cube);
            m_cfg.customRider = icon_renderer::getActiveCustomIconName(IconType::Cube);
            m_editingRider = false;
        } else if (!m_cfg.hasRider()) {
            m_cfg.riderCubeID = icon_renderer::getEquippedVanillaID(IconType::Cube);
            m_cfg.customRider = icon_renderer::getActiveCustomIconName(IconType::Cube);
            m_editingRider = true;
        } else {
            m_editingRider = !m_editingRider;
        }
        refreshAll();
    }));

    m_riderLabel = CCLabelBMFont::create("", "bigFont.fnt");
    m_riderLabel->setScale(0.28f);
    riderMenu->addChild(m_riderLabel);

    auto* remSpr = ButtonSprite::create("- Cube", "goldFont.fnt", "GJ_button_06.png", 0.40f);
    remSpr->setScale(0.75f);
    m_removeRiderBtn = CCMenuItemExt::createSpriteExtra(remSpr, [this](CCObject*) {
        m_cfg.riderCubeID = 0;
        m_cfg.customRider.clear();
        m_editingRider = false;
        refreshAll();
    });
    riderMenu->addChild(m_removeRiderBtn);
    riderMenu->updateLayout();
    m_mainLayer->addChildAtPosition(riderMenu, Anchor::Left, { 52.f, 48.f });

    auto* rightMenu = CCMenu::create();
    rightMenu->setContentSize({ 112.f, 142.f });
    rightMenu->setLayout(ColumnLayout::create()->setGap(4.f)->setAxisReverse(true));

    auto* kitSpr = ButtonSprite::create("My Kit", "goldFont.fnt", "GJ_button_04.png", 0.42f);
    kitSpr->setScale(0.76f);
    rightMenu->addChild(CCMenuItemExt::createSpriteExtra(kitSpr, [this](CCObject*) {
        m_cfg = icon_renderer::getEquippedKit(m_cfg.type, m_cfg.hasRider());
        refreshAll();
    }));

    m_idInput = TextInput::create(74.f, "ID / Name", "bigFont.fnt");
    m_idInput->setScale(0.58f);
    m_idInput->setCallback([this](std::string const& str) {
        if (m_syncingInputs || str.empty()) return;
        bool editCube = m_cfg.hasRider() && m_editingRider;
        IconType targetType = editCube ? IconType::Cube : m_cfg.type;
        int& targetID = editCube ? m_cfg.riderCubeID : m_cfg.iconID;
        std::string& targetCustom = editCube ? m_cfg.customRider : m_cfg.customIcon;

        if (auto parsed = numFromString<int>(str)) {
            int maxID = std::max(1, GameManager::get()->countForType(targetType));
            targetID = std::clamp(parsed.unwrap(), 1, maxID);
            targetCustom.clear();
            refreshPreview();
        } else if (icon_renderer::hasCustomIcon(str, targetType)) {
            targetID = 1;
            targetCustom = str;
            refreshPreview();
        }
    });
    rightMenu->addChild(m_idInput);

    auto* gridSpr = ButtonSprite::create("Grid", "goldFont.fnt", "GJ_button_05.png", 0.45f);
    gridSpr->setScale(0.75f);
    rightMenu->addChild(CCMenuItemExt::createSpriteExtra(gridSpr, [this](CCObject*) {
        bool editCube = m_cfg.hasRider() && m_editingRider;
        IconConfig popupCfg = m_cfg;
        if (editCube) {
            popupCfg.type = IconType::Cube;
            popupCfg.iconID = std::max(1, m_cfg.riderCubeID);
            popupCfg.customIcon = m_cfg.customRider;
        }
        if (auto* grid = IconGridPopup::create(popupCfg, [this, editCube](int id, std::string const& custom) {
            if (editCube) {
                m_cfg.riderCubeID = id;
                m_cfg.customRider = custom;
            } else {
                m_cfg.iconID = id;
                m_cfg.customIcon = custom;
            }
            refreshAll();
        })) {
            grid->show();
        }
    }));

    auto* favoriteSpr = ButtonSprite::create("Add / Next Fav", "goldFont.fnt", "GJ_button_04.png", 0.36f);
    favoriteSpr->setScale(0.70f);
    rightMenu->addChild(CCMenuItemExt::createSpriteExtra(favoriteSpr, [this](CCObject*) {
        if (icon_data::cycleFavorite(m_cfg)) refreshAll();
    }));

    auto* slotSpr = ButtonSprite::create("Preset 1", "goldFont.fnt", "GJ_button_05.png", 0.40f);
    slotSpr->setScale(0.72f);
    rightMenu->addChild(CCMenuItemExt::createSpriteExtra(slotSpr, [this, slotSpr](CCObject*) {
        m_presetSlot = (m_presetSlot + 1) % 3;
        slotSpr->setString(fmt::format("Preset {}", m_presetSlot + 1).c_str());
    }));

    auto* saveSpr = ButtonSprite::create("Save Preset", "goldFont.fnt", "GJ_button_01.png", 0.38f);
    saveSpr->setScale(0.70f);
    rightMenu->addChild(CCMenuItemExt::createSpriteExtra(saveSpr, [this](CCObject*) {
        icon_data::savePreset(m_presetSlot, m_cfg);
    }));

    auto* loadSpr = ButtonSprite::create("Load Preset", "goldFont.fnt", "GJ_button_02.png", 0.38f);
    loadSpr->setScale(0.70f);
    rightMenu->addChild(CCMenuItemExt::createSpriteExtra(loadSpr, [this](CCObject*) {
        if (icon_data::loadPreset(m_presetSlot, m_cfg)) {
            m_editingRider = false;
            refreshAll();
        }
    }));

    rightMenu->updateLayout();
    m_mainLayer->addChildAtPosition(rightMenu, Anchor::Right, { -60.f, 15.f });

    auto* channelMenu = CCMenu::create();
    channelMenu->setContentSize({ 390.f, 24.f });
    channelMenu->setLayout(RowLayout::create()->setGap(6.f));

    m_channelLabel = CCLabelBMFont::create("Edit: Col 1", "bigFont.fnt");
    m_channelLabel->setScale(0.32f);
    channelMenu->addChild(m_channelLabel);

    static constexpr const char* kChannelNames[] = { "Col 1", "Col 2", "Glow" };
    for (int c = 0; c < 3; ++c) {
        auto* spr = ButtonSprite::create(kChannelNames[c], "goldFont.fnt", "GJ_button_04.png", 0.40f);
        spr->setScale(0.72f);
        channelMenu->addChild(CCMenuItemExt::createSpriteExtra(spr, [this, c](CCObject*) {
            m_colorChannel = c;
            m_channelLabel->setString(fmt::format("Edit: {}", kChannelNames[c]).c_str());
            refreshAll();
        }));
    }

    auto* noGlowSpr = ButtonSprite::create("No Glow", "goldFont.fnt", "GJ_button_06.png", 0.38f);
    noGlowSpr->setScale(0.70f);
    channelMenu->addChild(CCMenuItemExt::createSpriteExtra(noGlowSpr, [this](CCObject*) {
        m_cfg.glowColor = -1;
        refreshAll();
    }));

    m_hexInput = TextInput::create(70.f, "#HEX", "bigFont.fnt");
    m_hexInput->setMaxCharCount(7);
    m_hexInput->setFilter("0123456789abcdefABCDEF#");
    m_hexInput->setScale(0.55f);
    m_hexInput->setCallback([this](std::string const& str) {
        if (m_syncingInputs) return;
        ccColor3B parsed;
        if (icon_data::parseHex(str, parsed)) {
            setActiveColor(icon_data::packCustomColor(parsed));
            refreshPreview();
        }
    });
    channelMenu->addChild(m_hexInput);
    channelMenu->updateLayout();
    m_mainLayer->addChildAtPosition(channelMenu, Anchor::Center, { 0.f, -8.f });

    auto* swatchMenu = CCMenu::create();
    swatchMenu->setContentSize({ 374.f, 78.f });
    swatchMenu->setLayout(
        RowLayout::create()
            ->setGrowCrossAxis(true)
            ->setCrossAxisOverflow(false)
            ->setGap(2.f)
    );

    auto* gm = GameManager::get();
    for (int idx = 0; idx < 107; ++idx) {
        auto* swatch = CCSprite::createWithSpriteFrameName("GJ_colorBtn_001.png");
        if (!swatch) swatch = CCSprite::create("square.png");
        swatch->setColor(gm->colorForIdx(idx));
        swatch->setScale(0.41f);

        swatchMenu->addChild(CCMenuItemExt::createSpriteExtra(swatch, [this, idx](CCObject*) {
            setActiveColor(idx);
            refreshAll();
        }));
    }
    swatchMenu->updateLayout();
    m_mainLayer->addChildAtPosition(swatchMenu, Anchor::Center, { 0.f, -58.f });

    auto* actionMenu = CCMenu::create();
    actionMenu->setContentSize({ 390.f, 32.f });
    actionMenu->setLayout(RowLayout::create()->setGap(10.f));

    auto* placeSpr = ButtonSprite::create("Place Mod Icon", "goldFont.fnt", "GJ_button_01.png", 0.55f);
    actionMenu->addChild(CCMenuItemExt::createSpriteExtra(placeSpr, [this](CCObject*) {
        placeAnchorObject();
        this->onClose(nullptr);
    }));

    auto* bakeSpr = ButtonSprite::create("Bake Vanilla", "goldFont.fnt", "GJ_button_02.png", 0.55f);
    actionMenu->addChild(CCMenuItemExt::createSpriteExtra(bakeSpr, [this](CCObject*) {
        icon_baker::bakeIntoEditor(m_cfg, m_quality, m_editTarget);
        this->onClose(nullptr);
    }));

    auto* qualSpr = ButtonSprite::create(qualityLabel(m_quality), "goldFont.fnt", "GJ_button_05.png", 0.46f);
    actionMenu->addChild(CCMenuItemExt::createSpriteExtra(qualSpr, [this, qualSpr](CCObject*) {
        m_quality = static_cast<BakeQuality>((static_cast<int>(m_quality) + 1) % 3);
        qualSpr->setString(qualityLabel(m_quality));
    }));

    actionMenu->updateLayout();
    m_mainLayer->addChildAtPosition(actionMenu, Anchor::Bottom, { 0.f, 22.f });

    refreshAll();
    return true;
}

void IconPickerPopup::stepIcon(int delta) {
    bool editCube = m_cfg.hasRider() && m_editingRider;
    IconType targetType = editCube ? IconType::Cube : m_cfg.type;
    int& targetID = editCube ? m_cfg.riderCubeID : m_cfg.iconID;
    std::string& targetCustom = editCube ? m_cfg.customRider : m_cfg.customIcon;

    int vanillaCount = std::max(1, GameManager::get()->countForType(targetType));
    auto customNames = icon_renderer::getCustomIconNames(targetType);
    int total = vanillaCount + static_cast<int>(customNames.size());

    int linear = std::clamp(targetID - 1, 0, vanillaCount - 1);
    if (!targetCustom.empty()) {
        if (auto it = std::ranges::find(customNames, targetCustom); it != customNames.end()) {
            linear = vanillaCount + static_cast<int>(std::distance(customNames.begin(), it));
        }
    }

    linear = ((linear + delta) % total + total) % total;
    if (linear < vanillaCount) {
        targetID = linear + 1;
        targetCustom.clear();
    } else {
        targetID = 1;
        targetCustom = customNames[linear - vanillaCount];
    }
    refreshAll();
}

void IconPickerPopup::refreshPreview() {
    m_previewHolder->removeAllChildren();
    m_previewHolder->addChild(icon_renderer::buildIconNode(m_cfg));

    std::string mainName = !m_cfg.customIcon.empty() ? m_cfg.customIcon : fmt::format("#{}", m_cfg.iconID);
    if (m_cfg.hasRider()) {
        std::string riderName = !m_cfg.customRider.empty() ? m_cfg.customRider : fmt::format("#{}", m_cfg.riderCubeID);
        m_nameLabel->setString(fmt::format("{} {} + Cube {}", modeLabel(m_cfg.type), mainName, riderName).c_str());
        m_riderLabel->setString(m_editingRider ? "Arrows: Cube" : fmt::format("Arrows: {}", modeLabel(m_cfg.type)).c_str());
    } else {
        m_nameLabel->setString(!m_cfg.customIcon.empty() ? m_cfg.customIcon.c_str() : fmt::format("Icon #{}", m_cfg.iconID).c_str());
        m_riderLabel->setString("");
    }
    if (m_removeRiderBtn) {
        m_removeRiderBtn->setVisible(m_cfg.hasRider());
    }
}

void IconPickerPopup::refreshAll() {
    refreshPreview();
    m_syncingInputs = true;

    if (m_idInput) {
        bool editCube = m_cfg.hasRider() && m_editingRider;
        if (editCube) {
            m_idInput->setString(!m_cfg.customRider.empty() ? m_cfg.customRider : fmt::format("{}", m_cfg.riderCubeID));
        } else {
            m_idInput->setString(!m_cfg.customIcon.empty() ? m_cfg.customIcon : fmt::format("{}", m_cfg.iconID));
        }
    }

    if (m_hexInput) {
        m_hexInput->setString(icon_data::colorToHex(activeColor()));
    }
    m_syncingInputs = false;
}

void IconPickerPopup::placeAnchorObject() {
    auto* lel = LevelEditorLayer::get();
    if (!lel || !lel->m_editorUI) return;

    std::string serialized = icon_data::serialize(m_cfg);
    if (m_editTarget) {
        m_editTarget->updateTextObject(serialized, false);
        lel->m_editorUI->selectObject(m_editTarget, true);
        lel->m_editorUI->updateButtons();
        return;
    }

    auto winSize = CCDirector::get()->getWinSize();
    auto centerPos = lel->m_objectLayer->convertToNodeSpace(winSize / 2.f);
    centerPos.x = std::floor(centerPos.x / 30.f) * 30.f + 15.f;
    centerPos.y = std::floor(centerPos.y / 30.f) * 30.f + 15.f;

    if (auto* obj = static_cast<TextGameObject*>(lel->createObject(icon_data::kAnchorObjectID, centerPos, false))) {
        obj->updateTextObject(serialized, false);
        lel->m_editorUI->selectObject(obj, true);
        lel->m_editorUI->updateButtons();
    }
}
