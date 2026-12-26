#include "RewardPopup.h"
#include "CardText.h"
#include "DemoArt.h"

#include <array>
#include <string>
#include <utility>

#include <cocos2d.h>

#include "core/Core.h"

namespace game {
namespace {
using namespace cocos2d;
using Key = EventKeyboard::KeyCode;
constexpr auto kFont = art::kDisplayFont;

const char* TimingText(core::RelicTiming timing) {
    switch (timing) {
    case core::RelicTiming::BattleStart: return "战斗开始";
    case core::RelicTiming::CardPlayed: return "打出攻击牌时";
    case core::RelicTiming::TurnEnd: return "自身回合结束";
    case core::RelicTiming::Passive: return "持续生效";
    }
    return "";
}

Label* Text(Node& parent, const std::string& text, float size, Vec2 at) {
    auto* label = Label::createWithTTF(text, kFont, size);
    label->setAlignment(TextHAlignment::CENTER);
    label->setTextColor(size >= 22 ? Color4B(art::kFocus) : Color4B(250,235,213,255));
    label->setPosition(at);
    parent.addChild(label);
    return label;
}

class RewardPopup final : public Node {
public:
    RewardPopup(std::function<void(std::uint8_t)> onPick,
                std::function<void()> onSkip)
        : onPick_(std::move(onPick)), onSkip_(std::move(onSkip)) {}

    bool Init(const core::RewardChoice& reward) {
        if (!Node::init()) return false;
        setName("章节奖励");
        count_ = reward.count;
        halfHeight_ = reward.kind == core::RewardKind::Card ? 143.f : 121.f;
        const auto size = Director::getInstance()->getVisibleSize();
        const auto origin = Director::getInstance()->getVisibleOrigin();
        const auto center = origin + Vec2{size.width / 2, size.height / 2};
        auto* shade = LayerColor::create({5, 8, 16, 225}, size.width, size.height);
        shade->setPosition(origin);
        addChild(shade);
        if (reward.kind == core::RewardKind::Relic)
            art::Place(*this,"art/ICON-open.png",center+Vec2{-210,180},{64,64});
        const bool canSkip = static_cast<bool>(onSkip_);
        Text(*this, reward.kind == core::RewardKind::Card
                        ? (canSkip ? "战斗奖励 / 选一张牌或跳过" : "战斗奖励 / 选一张牌")
                        : (canSkip ? "宝箱 / 选一件遗物或跳过" : "宝箱 / 选一件遗物"),
             28, center + Vec2{0, 180});
        Text(*this, canSkip ? "A、D 移动    /    Enter 确认    /    X 跳过"
                            : "点击确认    /    A、D 移动    /    Enter 确认",
             17, center + Vec2{0, -166});
        for (std::uint8_t i = 0; i < count_; ++i) {
            const float x = center.x + (i - (count_ - 1) / 2.0f) * 247;
            auto* card = cards_[i] = Node::create();
            card->setPosition(x,center.y);
            addChild(card);
            if (reward.kind == core::RewardKind::Relic) {
                art::Panel(*card,{0,0},{208,242},{175,125,69,255});
                art::Panel(*card,{0,0},{204,238},{39,24,26,255});
            }
            DrawRewardDetails(*card,reward,i,0,0);
        }
        if (canSkip) {
            skipBounds_ = {center.x - 90, center.y - 245, 180, 42};
            art::Banner(*this,{center.x,center.y-224},180,42);
            Text(*this, "跳过奖励  X", 18, {skipBounds_.getMidX(), skipBounds_.getMidY()});
        }
        Focus(0);
        return true;
    }

    void onEnter() override {
        Node::onEnter();
        auto* keys = EventListenerKeyboard::create();
        keys->onKeyPressed = [this](Key key, Event* event) {
            event->stopPropagation();
            switch (key) {
            case Key::KEY_A: case Key::KEY_W: case Key::KEY_LEFT_ARROW:
                Focus((index_ + count_ - 1) % count_);
                break;
            case Key::KEY_D: case Key::KEY_S: case Key::KEY_RIGHT_ARROW:
                Focus((index_ + 1) % count_);
                break;
            case Key::KEY_ENTER: case Key::KEY_F:
                Pick(index_);
                break;
            case Key::KEY_X:
                Skip();
                break;
            default: break;
            }
        };
        auto* touch = EventListenerTouchOneByOne::create();
        touch->setSwallowTouches(true);
        touch->onTouchBegan = [this](Touch* touchPoint, Event*) {
            const auto point = convertToNodeSpace(touchPoint->getLocation());
            skipPressed_ = skipEnabled() && skipBounds_.containsPoint(point);
            pressed_ = skipPressed_ ? -1 : Hit(point);
            if (pressed_ >= 0) Focus(pressed_);
            return true;
        };
        touch->onTouchEnded = [this](Touch* touchPoint, Event*) {
            const auto point = convertToNodeSpace(touchPoint->getLocation());
            if (skipPressed_ && skipEnabled() && skipBounds_.containsPoint(point)) {
                skipPressed_ = false;
                Skip();
                return;
            }
            skipPressed_ = false;
            const auto at = Hit(point);
            if (at >= 0 && at == pressed_) Pick(at);
        };
        auto* mouse = EventListenerMouse::create();
        mouse->onMouseDown = [](EventMouse* event) { event->stopPropagation(); };
        mouse->onMouseUp = [](EventMouse* event) { event->stopPropagation(); };
        mouse->onMouseMove = [this](EventMouse* event) {
            event->stopPropagation();
            const auto at = Hit(convertToNodeSpace({event->getCursorX(), event->getCursorY()}));
            if (at >= 0) Focus(at);
        };
        listeners_ = {keys, touch, mouse};
        for (auto* listener : listeners_) getEventDispatcher()->addEventListenerWithFixedPriority(listener, -1);
    }

    void onExit() override {
        for (auto* listener : listeners_) getEventDispatcher()->removeEventListener(listener);
        Node::onExit();
    }

private:
    int Hit(Vec2 point) const {
        for (int i = 0; i < count_; ++i) {
            const auto p = cards_[i]->convertToNodeSpace(convertToWorldSpace(point));
            if (Rect(-102,-halfHeight_,204,2*halfHeight_).containsPoint(p)) return i;
        }
        return -1;
    }

    void Focus(int index) {
        if (index_ == index) return;
        index_ = index;
        for (int i=0;i<count_;++i) {
            auto* card = cards_[i];
            const bool active = i == index;
            card->stopAllActions();
            card->setLocalZOrder(active ? 2 : 1);
            card->runAction(Spawn::create(ScaleTo::create(0.12f,active ? 1.04f : 0.94f),
                MoveTo::create(0.12f,{card->getPositionX(),active ? 308.f : 294.f}),nullptr));
        }
    }

    void Pick(int index) {
        if (picked_) return;
        picked_ = true;
        onPick_(static_cast<std::uint8_t>(index));
    }

    bool skipEnabled() const {
        return static_cast<bool>(onSkip_);
    }

    void Skip() {
        if (picked_ || !onSkip_) return;
        picked_ = true;
        onSkip_();
    }

    std::function<void(std::uint8_t)> onPick_;
    std::function<void()> onSkip_;
    std::array<Node*, core::kMaxRewardChoices> cards_{};
    float halfHeight_ = 143;
    std::array<EventListener*, 3> listeners_{};
    Rect skipBounds_{};
    int count_ = 0;
    int index_ = -1;
    int pressed_ = -1;
    bool skipPressed_ = false;
    bool picked_ = false;
};
}  // namespace

void DrawRewardDetails(cocos2d::Node& parent, const core::RewardChoice& reward,
                       std::uint8_t i, float x, float y) {
    if (reward.kind == core::RewardKind::Card) {
        const auto& card = core::kCards[reward.cards[i]];
        art::Place(parent,art::kCardFrame,{x,y},{204,286});
        auto* name = Text(parent,card.name,21,{x+10,y+116});
        name->setTextColor({65,31,23,255});
        auto* cost = Text(parent,std::to_string(card.cost),20,{x-78,y+116});
        cost->setTextColor({54,24,19,255});
        art::Panel(parent,{x,y+27},{178,118},{38,23,26,255});
        art::CardImage(parent,card,{x,y+27},{176,112});
        const auto count = card.effectCount + (card.lifestealPct > 0 ? 1 : 0);
        for (int j=0; j<count; ++j) {
            const auto line = j<card.effectCount ? cardtext::EffectText(card.effects[j]) :
                "吸血 / 实际伤害的" + std::to_string(card.lifestealPct) + "%";
            const float row = 88.f/count;
            auto* description = Text(parent,line,15,{x,y-46-row*(j+0.5f)});
            const auto size = description->getContentSize();
            description->setScale(std::min({1.f,182/size.width,(row-2)/size.height}));
        }
    } else {
        const auto& relic = core::kRelics[reward.relics[i]];
        art::Icon(parent,true,relic.id,{x,y+67},77);
        Text(parent, relic.name, 24, {x, y + 10});
        Text(parent, TimingText(relic.timing), 17, {x, y - 22});
        Text(parent, cardtext::EffectText(relic.effect), 15, {x, y - 62});
    }
}

cocos2d::Node* CreateRewardPopup(const core::RewardChoice& reward,
                                 const std::function<void(std::uint8_t)>& onPick,
                                 const std::function<void()>& onSkip) {
    if (!onPick || !reward.pending || reward.count == 0 || reward.count > core::kMaxRewardChoices ||
        (reward.kind != core::RewardKind::Card && reward.kind != core::RewardKind::Relic)) {
        return nullptr;
    }
    for (std::uint8_t i = 0; i < reward.count; ++i) {
        if (reward.kind == core::RewardKind::Card && reward.cards[i] >= core::kCardCount) return nullptr;
        if (reward.kind == core::RewardKind::Relic && reward.relics[i] >= core::kRelicCount) return nullptr;
    }
    auto* popup = new RewardPopup(onPick, onSkip);
    if (!popup->Init(reward)) {
        delete popup;
        return nullptr;
    }
    popup->autorelease();
    return popup;
}
}  // namespace game
