#pragma once

#include <algorithm>

#include <cocos2d.h>
#include "core/Content.h"

namespace game::art {

inline constexpr auto kMenu = "art/SC-01.png";
inline constexpr auto kArena = "art/SC-Guard.png";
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


// Faceted red enamel framed in gold. The caller owns the hit rectangle.
inline void Banner(cocos2d::Node& parent, cocos2d::Vec2 at, float width, float height) {
    using namespace cocos2d;
    auto* plate = DrawNode::create();
    plate->setPosition(at);
    parent.addChild(plate);
    auto fill = [&](float inset, Color4F c) {
        const float x = width/2-inset, y = height/2-inset;
        Vec2 v[] = {{-x,0},{-x+15,-y},{x-15,-y},{x,0},{x-15,y},{-x+15,y}};
        plate->drawSolidPoly(v,6,c);
    };
    fill(0,{0.93f,0.66f,0.31f,1});
    fill(1.4f,{0.14f,0.055f,0.06f,1});
    fill(4,{0.39f,0.105f,0.105f,1});
    for (float d : {-1.f,1.f}) {
        const float x = d*(width/2-20);
        Vec2 gem[] = {{x-4,0},{x,7},{x+4,0},{x,-7}};
        plate->drawSolidPoly(gem,4,{1,0.76f,0.4f,1});
    }
}

inline void Hall(cocos2d::Node& parent, bool victory = true) {
    using namespace cocos2d;
    Backdrop(parent,kMenu);
    Panel(parent,{480,300},{960,600},victory ? Color4B(35,10,19,43) : Color4B(19,21,49,101));
    auto* crest = DrawNode::create();
    parent.addChild(crest);
    const Color4F light{1,0.79f,0.4f,1}, dim{0.8f,0.46f,0.19f,0.53f};
    const Vec2 c(480,492);
    for (int i=0;i<32;++i) {
        const auto dir = Vec2::forAngle(i*0.19634954f);
        crest->drawSegment(c+dir*30,c+dir*(i%4 ? 35.f : 45.f),0.8f,dim);
    }
    crest->drawCircle(c,26,0,48,false,dim);
    for (float d : {-1.f,1.f}) {
        crest->drawSegment(c+Vec2(d*48,0),c+Vec2(d*141,0),0.8f,dim);
        crest->drawTriangle(c+Vec2(0,24),c+Vec2(12*d,0),c-Vec2(0,24),d>0?light:dim);
        crest->drawTriangle(c+Vec2(24*d,0),c+Vec2(0,7),c-Vec2(0,7),light);
    }
    // Offset the cycles so the particles never rise as one row.
    for (int i=0;i<38;++i) {
        auto* ember = DrawNode::create();
        const float x = 18.f+(i*157)%925;
        ember->setPosition(x,30.f+(i*97)%430);
        ember->drawSolidCircle(Vec2::ZERO,0.9f+0.45f*(i%3),0,8,light);
        parent.addChild(ember);
        ember->setOpacity(0);
        const Vec2 drift(8.f-i%17,55.f+i%39);
        ember->runAction(RepeatForever::create(Sequence::create(
            DelayTime::create(0.11f*(i%13)),Spawn::create(MoveBy::create(3,drift),
            Sequence::create(FadeTo::create(1,205),FadeOut::create(2),nullptr),nullptr),
            MoveBy::create(0,-drift),nullptr)));
    }
}

inline void Title(cocos2d::Node& parent, const std::string& text, bool victory = true) {
    using namespace cocos2d;
    auto* label = Label::createWithTTF(text,kDisplayFont,66);
    label->setTextColor(victory ? Color4B(255,222,148,255) : Color4B(255,158,128,255));
    label->enableOutline({57,22,15,255},2);
    label->enableShadow({30,6,8,230},{0,-5});
    label->setPosition(480,407);
    parent.addChild(label);
    label->setScale(0.86f);
    label->runAction(EaseBackOut::create(ScaleTo::create(0.42f,1)));
}

}  // namespace game::art
