#include "RewardPopup.h"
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

const char* TargetText(core::TargetKind target) {
    switch (target) {
    case core::TargetKind::Self: return "自身";
    case core::TargetKind::SingleEnemy: return "单个敌人";
    case core::TargetKind::AllEnemies: return "全体敌人";
    case core::TargetKind::SingleAlly: return "单个友方";
    case core::TargetKind::AllAllies: return "全体友方";
    }
    return "";
}

std::string EffectText(const core::EffectDef& effect) {
    const std::string target = TargetText(effect.target);
    const auto amount = std::to_string(effect.amount);
    const auto basis = effect.kind == core::DamageKind::Magic ? "施放者魔法攻击力的" : "施放者物理攻击力的";
    const auto value = effect.pct ? basis + std::to_string(effect.pct) + "%" : amount + " 点";
    switch (effect.verb) {
    case core::EffectVerb::Damage: return target + " / 基础伤害\n" + value;
    case core::EffectVerb::Shield: return target + " / 获得护盾\n" + value;
    case core::EffectVerb::Heal: return target + " / 低于半血时\n基础回复 " + value + "生命";
    case core::EffectVerb::Draw: return target + " 抽 " + amount + " 张牌";
    case core::EffectVerb::Energy: return target + " 获得 " + value + "能量";
    case core::EffectVerb::Poison: return target + " 中毒 " + amount + " 层";
    case core::EffectVerb::Vulnerable: return target + " 脆弱 " + amount + " 层";
    case core::EffectVerb::Regen: return target + " 再生 " + amount + " 层";
    case core::EffectVerb::DamageBonus: return target + " 伤害 +" + amount;
    }
    return {};
}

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
            const float x = center.x + (i - (count_ - 1) / 2.0f) * 220;
            bounds_[i] = {x - 102, center.y - 103, 204, 238};
            art::Panel(*this,{x,center.y+16},{208,242},{175,125,69,255});
            cards_[i] = LayerColor::create({39, 24, 26, 255}, 204, 238);
            cards_[i]->setPosition(bounds_[i].origin);
            addChild(cards_[i]);
            DrawRewardDetails(*this,reward,i,x,center.y);
        }
        if (canSkip) {
            skipBounds_ = {center.x - 82, center.y - 244, 164, 40};
            auto* button = LayerColor::create({70, 43, 35, 255},
                                              skipBounds_.size.width, skipBounds_.size.height);
            button->setPosition(skipBounds_.origin);
            addChild(button);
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
        for (int i = 0; i < count_; ++i) if (bounds_[i].containsPoint(point)) return i;
        return -1;
    }

    void Focus(int index) {
        cards_[index_]->setColor({39, 24, 26});
        index_ = index;
        cards_[index_]->setColor({101, 54, 36});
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
    std::array<LayerColor*, core::kMaxRewardChoices> cards_{};
    std::array<Rect, core::kMaxRewardChoices> bounds_{};
    std::array<EventListener*, 3> listeners_{};
    Rect skipBounds_{};
    int count_ = 0;
    int index_ = 0;
    int pressed_ = -1;
    bool skipPressed_ = false;
    bool picked_ = false;
};
}  // namespace

void DrawRewardDetails(cocos2d::Node& parent, const core::RewardChoice& reward,
                       std::uint8_t i, float x, float y) {
    if (reward.kind == core::RewardKind::Card) {
        const auto& card = core::kCards[reward.cards[i]];
        const bool illustrated = art::CardImage(parent,card,{x-68,y+76},{54,54}) != nullptr;
        Text(parent, card.name, 24, {x + (illustrated ? 17 : 0), y + 91});
        Text(parent, std::to_string(card.cost) + " 能量", 18, {x + (illustrated ? 17 : 0), y + 56});
        for (std::uint8_t j = 0; j < card.effectCount; ++j) {
            Text(parent, EffectText(card.effects[j]), 15, {x, y + 15 - j * 44.0f});
        }
        if (card.lifestealPct > 0) {
            Text(parent, "自身回复实际扣血量的" + std::to_string(card.lifestealPct) + "%", 15,
                 {x, y - 73});
        }
    } else {
        const auto& relic = core::kRelics[reward.relics[i]];
        art::Icon(parent,true,relic.id,{x,y+67},77);
        Text(parent, relic.name, 24, {x, y + 10});
        Text(parent, TimingText(relic.timing), 17, {x, y - 22});
        Text(parent, EffectText(relic.effect), 15, {x, y - 62});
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
