#pragma once

#include <algorithm>

#include <cocos2d.h>

namespace game::art {

inline constexpr auto kMenu = "art/SC-01.png";
inline constexpr auto kArena = "art/SC-03.png";
inline constexpr auto kMap = "art/SC-04.png";
inline constexpr auto kResult = "art/SC-06.png";
inline constexpr auto kWarrior = "art/CH-01.png";
inline constexpr auto kMage = "art/CH-02.png";
inline constexpr auto kEnemy = "art/EN-01.png";
inline constexpr auto kCardFrame = "art/CD-01.png";
inline const cocos2d::Color3B kText{232, 230, 227};
inline const cocos2d::Color3B kFocus{232, 189, 93};
inline const cocos2d::Color4B kPanel{24, 17, 14, 226};

inline cocos2d::Sprite* Place(cocos2d::Node& parent, const char* path,
                            cocos2d::Vec2 center, cocos2d::Size bounds, bool cover = false) {
    auto* sprite = cocos2d::Sprite::create(path);
    if (!sprite) {
        return nullptr;
    }
    const auto size = sprite->getContentSize();
    const float width = bounds.width / size.width;
    const float height = bounds.height / size.height;
    sprite->setScale(cover ? std::max(width, height) : std::min(width, height));
    sprite->setPosition(center);
    parent.addChild(sprite);
    return sprite;
}

inline void Panel(cocos2d::Node& parent, cocos2d::Vec2 center, cocos2d::Size size,
                  cocos2d::Color4B color = kPanel) {
    auto* panel = cocos2d::LayerColor::create(color, size.width, size.height);
    panel->setPosition(center - cocos2d::Vec2(size.width / 2, size.height / 2));
    parent.addChild(panel);
}

inline void Backdrop(cocos2d::Node& parent, const char* path) {
    const auto* director = cocos2d::Director::getInstance();
    const auto size = director->getVisibleSize();
    const auto center = director->getVisibleOrigin() + cocos2d::Vec2(size.width / 2, size.height / 2);
    Panel(parent, center, size, cocos2d::Color4B(20, 18, 16, 255));
    Place(parent, path, center, size, true);
}

}  // namespace game::art
