#include "IconBaker.hpp"
#include "IconRenderer.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace geode::prelude;

namespace {
    struct PixelCell {
        bool solid = false;
        uint8_t r = 0;
        uint8_t g = 0;
        uint8_t b = 0;
        bool visited = false;
    };

    int resolutionForQuality(BakeQuality quality) {
        switch (quality) {
            case BakeQuality::Low:    return 64;
            case BakeQuality::Medium: return 112;
            default:                  return 192;
        }
    }

    uint8_t quantizeChannel(int value) {
        return static_cast<uint8_t>(std::min(255, ((value + 16) / 32) * 32));
    }

    bool matchesPixel(PixelCell const& a, PixelCell const& b) {
        return b.solid && !b.visited && a.r == b.r && a.g == b.g && a.b == b.b;
    }
}

namespace icon_baker {
    bool bakeIntoEditor(IconConfig const& cfg, BakeQuality quality, TextGameObject* replaceTarget) {
        auto* lel = LevelEditorLayer::get();
        if (!lel || !lel->m_editorUI || !lel->m_levelSettings || !lel->m_levelSettings->m_effectManager) {
            return false;
        }

        int res = resolutionForQuality(quality);
        auto* rt = CCRenderTexture::create(res, res, kCCTexture2DPixelFormat_RGBA8888);
        if (!rt) return false;

        auto* node = icon_renderer::buildIconNode(cfg);
        if (!node) return false;
        node->setPosition({ res * 0.5f, res * 0.5f });
        float baseFit = static_cast<float>(res) / 56.f;
        node->setScale(baseFit * (cfg.type != IconType::Cube ? icon_data::kNonCubeScale : 1.0f));

        node->onEnter();
        rt->beginWithClear(0.f, 0.f, 0.f, 0.f);
        node->visit();
        rt->end();
        node->onExit();

        auto* image = rt->newCCImage();
        if (!image) return false;

        unsigned char* raw = image->getData();
        int width = image->getWidth();
        int height = image->getHeight();
        if (!raw || width <= 0 || height <= 0) {
            image->release();
            return false;
        }

        int minX = width, maxX = -1, minY = height, maxY = -1;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                int idx = ((height - 1 - y) * width + x) * 4;
                if (raw[idx + 3] >= 140) {
                    minX = std::min(minX, x);
                    maxX = std::max(maxX, x);
                    minY = std::min(minY, y);
                    maxY = std::max(maxY, y);
                }
            }
        }

        if (maxX < minX || maxY < minY) {
            image->release();
            return false;
        }

        int boxW = maxX - minX + 1;
        int boxH = maxY - minY + 1;
        std::vector<PixelCell> grid(boxW * boxH);

        for (int y = 0; y < boxH; ++y) {
            for (int x = 0; x < boxW; ++x) {
                int idx = ((height - 1 - (minY + y)) * width + (minX + x)) * 4;
                unsigned char alpha = raw[idx + 3];
                if (alpha < 140) continue;

                int r = std::min(255, (static_cast<int>(raw[idx + 0]) * 255) / alpha);
int g = std::min(255, (static_cast<int>(raw[idx + 1]) * 255) / alpha);
int b = std::min(255, (static_cast<int>(raw[idx + 2]) * 255) / alpha);
grid[y * boxW + x] = { true, quantizeChannel(r), quantizeChannel(g), quantizeChannel(b), false };
}
}
image->release();
CCPoint centerPos;
if (replaceTarget) {
centerPos = replaceTarget->getPosition();
} else {
auto winSize = CCDirector::get()->getWinSize();
centerPos = lel->m_objectLayer->convertToNodeSpace(winSize / 2.f);
centerPos.x = std::floor(centerPos.x / 30.f) * 30.f + 15.f;
centerPos.y = std::floor(centerPos.y / 30.f) * 30.f + 15.f;
}
const float pixelSize = 30.f / static_cast<float>(std::max(boxW, boxH));
const float blockScale = pixelSize / 30.f;
auto* effectManager = lel->m_levelSettings->m_effectManager;
std::unordered_map<uint32_t, int> paletteChannels;
std::unordered_set<int> usedChannels;
if (lel->m_objects) {
for (auto* obj : CCArrayExt<GameObject*>(lel->m_objects)) {
if (obj->m_baseColor && obj->m_baseColor->m_colorID > 0 && obj->m_baseColor->m_colorID < 1000) {
usedChannels.insert(obj->m_baseColor->m_colorID);
}
if (obj->m_detailColor && obj->m_detailColor->m_colorID > 0 && obj->m_detailColor->m_colorID < 1000) {
usedChannels.insert(obj->m_detailColor->m_colorID);
}
}
}
std::unordered_set<uint32_t> requiredColors;
for (auto const& pixel : grid) {
if (pixel.solid) {
uint32_t key = (static_cast<uint32_t>(pixel.r) << 16) |
               (static_cast<uint32_t>(pixel.g) << 8) | pixel.b;
requiredColors.insert(key);
}
}
int availableChannels = 0;
for (int channel = 100; channel < 900; ++channel) {
if (!usedChannels.contains(channel)) ++availableChannels;
}
if (static_cast<int>(requiredColors.size()) > availableChannels) {
return false;
}
int nextChannel = 100;
auto allocateChannel = [&](uint8_t r, uint8_t g, uint8_t b) -> int {
uint32_t key = (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | b;
if (auto it = paletteChannels.find(key); it != paletteChannels.end()) {
return it->second;
}
while (nextChannel < 900 && usedChannels.contains(nextChannel)) {
++nextChannel;
}
int channel = nextChannel++;
usedChannels.insert(channel);
if (auto* action = effectManager->getColorAction(channel)) {
action->m_colorID = channel;
action->m_fromColor = ccColor3B{ r, g, b };
action->m_color = ccColor3B{ r, g, b };
action->m_fromOpacity = 1.f;
action->m_currentOpacity = 1.f;
action->m_blending = false;
action->m_playerColor = -1;
action->m_copyID = 0;
}
paletteChannels[key] = channel;
return channel;
};
auto* created = CCArray::create();
for (int y = 0; y < boxH; ++y) {
for (int x = 0; x < boxW; ++x) {
auto& origin = grid[y * boxW + x];
if (!origin.solid || origin.visited) continue;
int rectW = 1;
while (x + rectW < boxW && rectW < 64 && matchesPixel(origin, grid[y * boxW + (x + rectW)])) {
++rectW;
}
int rectH = 1;
while (y + rectH < boxH && rectH < 64) {
bool rowValid = true;
for (int dx = 0; dx < rectW; ++dx) {
if (!matchesPixel(origin, grid[(y + rectH) * boxW + (x + dx)])) {
rowValid = false;
break;
}
}
if (!rowValid) break;
++rectH;
}
for (int dy = 0; dy < rectH; ++dy) {
for (int dx = 0; dx < rectW; ++dx) {
grid[(y + dy) * boxW + (x + dx)].visited = true;
}
}
float worldX = centerPos.x + ((x + rectW * 0.5f) - boxW * 0.5f) * pixelSize;
float worldY = centerPos.y + ((y + rectH * 0.5f) - boxH * 0.5f) * pixelSize;
if (auto* block = lel->createObject(icon_data::kPixelBlockID, { worldX, worldY }, false)) {
block->updateCustomScaleX(blockScale * (rectW + 0.08f));
block->updateCustomScaleY(blockScale * (rectH + 0.08f));
block->updateOrientedBox();
block->m_zLayer = ZLayer::T1;
block->m_zOrder = 10;
int ch = allocateChannel(origin.r, origin.g, origin.b);
if (block->m_baseColor) {
block->m_baseColor->m_colorID = ch;
block->m_baseColor->m_usesHSV = false;
}
block->setObjectColor({ origin.r, origin.g, origin.b });
created->addObject(block);
}
}
}
if (created->count() == 0) return false;
if (replaceTarget) {
lel->removeObject(replaceTarget, false);
}
lel->m_editorUI->selectObjects(created, true);
lel->m_editorUI->updateButtons();
Notification::create(fmt::format("Baked {} objects", created->count()), NotificationIcon::Success)->show();
return true;
}
}