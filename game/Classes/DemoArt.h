#pragma once

#include <algorithm>

#include <cocos2d.h>
#include "core/Content.h"

namespace game::art {

inline constexpr auto kMenu = "art/SC-01.png";
inline constexpr auto kArena = "art/SC-03.png";
inline constexpr auto kMap = "art/SC-Mountain.png";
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

inline constexpr auto kDisplayFont = "fonts/zw-ZCOOLXiaoWei-Regular.ttf";

inline cocos2d::Sprite* Hero(cocos2d::Node& parent, unsigned id, cocos2d::Vec2 at,
                             cocos2d::Size bounds) {
    if (id < 2) return Place(parent,id == 0 ? kWarrior : kMage,at,bounds);
    if (id > 3) return nullptr;
    // Both portraits share a sheet. The wider shield occupies the right 848 px.
    const cocos2d::Rect frame = id == 2 ? cocos2d::Rect(0,0,600,1086) :
                                          cocos2d::Rect(600,0,848,1086);
    auto* sprite = cocos2d::Sprite::create("art/CH-03-04.png",frame);
    if (!sprite) return nullptr;
    sprite->setScale(std::min(bounds.width/frame.size.width,bounds.height/frame.size.height));
    sprite->setPosition(at);
    parent.addChild(sprite);
    return sprite;
}

// Use texture coordinates rather than separate texture loads per reward.
inline cocos2d::Sprite* Icon(cocos2d::Node& parent, bool relic, unsigned id,
                             cocos2d::Vec2 center, float side) {
    using namespace cocos2d;
    const bool classic = relic && id < 4;
    if ((relic && id > 5) || (!relic && (id < 32 || id > 35))) return nullptr;
    const unsigned cell = relic ? id : id - 32;
    auto* sprite = Sprite::create(classic ? "art/Relics-v2.png" : "art/Rewards-v2.png");
    if (!sprite) return nullptr;
    const auto size = sprite->getContentSize();
    const unsigned columns = classic ? 2 : 3;
    const float w = size.width / columns;
    const float h = size.height / 2;
    // The furnace flame extends a little above the lower row.
    const float top = !classic && cell == 4 ? -16.f : 0.f;
    const float trim = !classic && cell == 1 ? 18.f : 0.f;
    sprite->setTextureRect({(cell % columns)*w, (cell / columns)*h + top, w, h - trim});
    sprite->setPosition(center);
    sprite->setScale(side / std::max(w,h));
    parent.addChild(sprite);
    return sprite;
}

// Original cards share illustrations by primary effect. New cards use their own atlas cells.
inline cocos2d::Sprite* CardImage(cocos2d::Node& parent, const core::CardDef& card,
                                  cocos2d::Vec2 center, cocos2d::Size bounds) {
    if (card.id >= 32) return Icon(parent,false,card.id,center,std::min(bounds.width,bounds.height));
    const auto& effect = card.effects[0];
    using core::EffectVerb;
    const bool strike = effect.verb == EffectVerb::Damage && effect.kind == core::DamageKind::Phys;
    const bool shield = effect.verb == EffectVerb::Shield;
    auto* image = Place(parent,strike ? "art/CA-01.png" : shield ? "art/CA-02.png" : "art/CA-09.png",
                        center,bounds);
    if (!image) return nullptr;
    switch (effect.verb) {
    case EffectVerb::Heal: case EffectVerb::Regen: image->setColor({155,255,191}); break;
    case EffectVerb::Poison: image->setColor({184,255,109}); break;
    case EffectVerb::Energy: case EffectVerb::Draw: image->setColor({255,213,128}); break;
    default: break;
    }
    return image;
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
