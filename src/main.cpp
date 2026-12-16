#include "IconData.hpp"
#include "IconPopups.hpp"
#include "IconRenderer.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/TextGameObject.hpp>
#include <unordered_map>

using namespace geode::prelude;

class $modify(IconLayer, GJBaseGameLayer) {
    struct Fields {
        std::unordered_map<Ref<GameObject>, Ref<CCNode>> anchors;
    };

    static IconLayer* get() {
        return static_cast<IconLayer*>(GJBaseGameLayer::get());
    }

    void attachIcon(GameObject* obj) {
        if (!obj || obj->m_objectID != icon_data::kAnchorObjectID || !m_objectLayer) return;
        detachIcon(obj);

        auto* textObj = static_cast<TextGameObject*>(obj);
        IconConfig cfg;
        if (!icon_data::deserialize(textObj->m_text, cfg)) return;

        obj->setContentSize({ 30.f, 30.f });
        obj->m_width = 30.f;
        obj->m_height = 30.f;
        obj->updateOrientedBox();
        for (auto* child : CCArrayExt<CCNode*>(obj->getChildren())) {
            child->setVisible(false);
        }

        auto* node = icon_renderer::buildIconNode(cfg);
        node->setPosition(obj->getPosition());
        m_objectLayer->addChild(node, 50);
        m_fields->anchors[obj] = node;
    }

    void detachIcon(GameObject* obj) {
        if (!obj) return;
        if (auto it = m_fields->anchors.find(obj); it != m_fields->anchors.end()) {
            if (it->second) it->second->removeFromParent();
            m_fields->anchors.erase(it);
        }
    }

    void syncIcons() {
        for (auto it = m_fields->anchors.begin(); it != m_fields->anchors.end(); ) {
            auto* anchor = it->first.data();
            auto& visual = it->second;
            if (!anchor || !visual || (!m_objects && !anchor->getParent())) {
                if (visual) visual->removeFromParent();
                it = m_fields->anchors.erase(it);
                continue;
            }

            bool visible = anchor->getParent() != nullptr && !anchor->m_isGroupDisabled && !anchor->m_isHide;
            visual->setVisible(visible);

            if (visible) {
                for (auto* child : CCArrayExt<CCNode*>(anchor->getChildren())) {
                    child->setVisible(false);
                }
                GLubyte alpha = anchor->getOpacity();
                for (auto* child : CCArrayExt<CCNode*>(visual->getChildren())) {
                    if (auto* rgba = typeinfo_cast<CCNodeRGBA*>(child)) {
                        rgba->setCascadeOpacityEnabled(true);
                        rgba->setOpacity(alpha);
                    }
                }
                visual->setPosition(anchor->getPosition());
                visual->setRotation(anchor->getRotation());

                auto const& txt = static_cast<TextGameObject*>(anchor)->m_text;
                float modeScale = (txt.size() >= 10 && txt.substr(6, 4) != "0064") ? icon_data::kNonCubeScale : 1.0f;
                visual->setScaleX(anchor->getScaleX() * modeScale * (anchor->isFlipX() ? -1.f : 1.f));
                visual->setScaleY(anchor->getScaleY() * modeScale * (anchor->isFlipY() ? -1.f : 1.f));
            }
            ++it;
        }
    }

    void attachAllFrom(CCArray* objects) {
        if (!objects) return;
        for (auto* obj : CCArrayExt<GameObject*>(objects)) {
            if (obj->m_objectID == icon_data::kAnchorObjectID && !m_fields->anchors.contains(obj)) {
                attachIcon(obj);
            }
        }
    }

    void clearAll() {
        m_fields->anchors.clear();
    }
};

class $modify(IconTextHook, TextGameObject) {
    void updateTextObject(std::string text, bool p1) {
        TextGameObject::updateTextObject(text, p1);
        if (auto* layer = IconLayer::get()) {
            layer->attachIcon(this);
        }
    }
};

class $modify(IconEditorLayerHook, LevelEditorLayer) {
    bool init(GJGameLevel* level, bool noUI) {
        if (!LevelEditorLayer::init(level, noUI)) return false;
        if (auto* layer = IconLayer::get()) layer->attachAllFrom(m_objects);
        return true;
    }

    void onExit() {
        if (auto* layer = IconLayer::get()) layer->clearAll();
        LevelEditorLayer::onExit();
    }

    void postUpdate(float dt) {
        LevelEditorLayer::postUpdate(dt);
        if (auto* layer = IconLayer::get()) layer->syncIcons();
    }

    void addSpecial(GameObject* obj) {
        LevelEditorLayer::addSpecial(obj);
        if (auto* layer = IconLayer::get()) layer->attachIcon(obj);
    }

    void removeObject(GameObject* obj, bool noUndo) {
        if (auto* layer = IconLayer::get()) layer->detachIcon(obj);
        LevelEditorLayer::removeObject(obj, noUndo);
    }

    void removeSpecial(GameObject* obj) {
        if (auto* layer = IconLayer::get()) layer->detachIcon(obj);
        LevelEditorLayer::removeSpecial(obj);
    }

    void undoLastAction() {
        LevelEditorLayer::undoLastAction();
        if (auto* layer = IconLayer::get()) layer->attachAllFrom(m_objects);
    }

    void redoLastAction() {
        LevelEditorLayer::redoLastAction();
        if (auto* layer = IconLayer::get()) layer->attachAllFrom(m_objects);
    }
};

class $modify(IconPlayLayerHook, PlayLayer) {
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        if (auto* layer = IconLayer::get()) layer->attachAllFrom(m_objects);
    }

    void onExit() {
        if (auto* layer = IconLayer::get()) layer->clearAll();
        PlayLayer::onExit();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (auto* layer = IconLayer::get()) layer->syncIcons();
    }
};

class $modify(IconEditorUIHook, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto* spr = ButtonSprite::create("ICONS", "goldFont.fnt", "GJ_button_01.png", 0.55f);
        auto* btn = CCMenuItemExt::createSpriteExtra(spr, [](CCObject*) {
            if (auto* popup = IconPickerPopup::create()) popup->show();
        });
        btn->setID("place-player-icon-btn"_spr);

        if (auto* menu = getChildByID("editor-buttons-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        } else if (auto* topMenu = getChildByID("settings-menu")) {
            topMenu->addChild(btn);
            topMenu->updateLayout();
        }
        return true;
    }

    void editObjectSpecial(int p0) {
        if (m_selectedObject && m_selectedObject->m_objectID == icon_data::kAnchorObjectID) {
            auto* textObj = static_cast<TextGameObject*>(m_selectedObject);
            IconConfig cfg;
            if (icon_data::deserialize(textObj->m_text, cfg)) {
                if (auto* popup = IconPickerPopup::create(textObj)) popup->show();
                return;
            }
        }
        EditorUI::editObjectSpecial(p0);
    }

    CCArray* pasteObjects(std::string str, bool p1, bool p2) {
        auto* objs = EditorUI::pasteObjects(str, p1, p2);
        if (auto* layer = IconLayer::get()) layer->attachAllFrom(objs);
        return objs;
    }
};