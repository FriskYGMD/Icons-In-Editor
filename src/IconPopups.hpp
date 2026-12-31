#pragma once

#include "IconBaker.hpp"
#include "IconData.hpp"
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <functional>
#include <string>
#include <vector>

class IconGridPopup : public geode::Popup {
protected:
    IconConfig m_previewCfg;
    std::vector<std::string> m_customNames;
    cocos2d::CCMenu* m_gridMenu = nullptr;
    cocos2d::CCLabelBMFont* m_pageLabel = nullptr;
    std::function<void(int, std::string const&)> m_onSelect;
    int m_page = 0;
    int m_totalPages = 1;

    bool init(IconConfig const& cfg, std::function<void(int, std::string const&)> onSelect);
    void loadPage(int page);

public:
    static IconGridPopup* create(IconConfig const& cfg, std::function<void(int, std::string const&)> onSelect);
};

class IconPickerPopup : public geode::Popup {
protected:
    geode::Ref<TextGameObject> m_editTarget;
    IconConfig m_cfg;
    BakeQuality m_quality = BakeQuality::Ultra;
    int m_colorChannel = 0;
    int m_presetSlot = 0;
    bool m_editingRider = false;
    bool m_syncingInputs = false;

    cocos2d::CCNode* m_previewHolder = nullptr;
    cocos2d::CCLabelBMFont* m_nameLabel = nullptr;
    cocos2d::CCLabelBMFont* m_channelLabel = nullptr;
    cocos2d::CCLabelBMFont* m_riderLabel = nullptr;
    CCMenuItemSpriteExtra* m_removeRiderBtn = nullptr;
    geode::TextInput* m_idInput = nullptr;
    geode::TextInput* m_hexInput = nullptr;

    bool init(TextGameObject* editTarget);
    void stepIcon(int delta);
    void refreshPreview();
    void refreshAll();
    void placeAnchorObject();

    int activeColor() const;
    void setActiveColor(int value);

public:
    static IconPickerPopup* create(TextGameObject* editTarget = nullptr);
};