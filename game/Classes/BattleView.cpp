#include "BattleView.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <deque>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <cocos2d.h>

#include "BattleLog.h"
#include "DemoArt.h"
#include "RelicBar.h"
#include "Scenes.h"

namespace game {
namespace {

using namespace cocos2d;
using namespace std::chrono_literals;
using Key = EventKeyboard::KeyCode;
using core::ActorId;
using core::EventType;
using core::TargetKind;
using std::to_string;
constexpr auto kEnemy = core::kEnemyActorBase;
constexpr auto kFont = "fonts/NotoSansSC-Regular.otf";
const Color3B gold{255, 212, 125}, ivory{255, 241, 212}, jade{134, 235, 216}, red{255, 154, 118};
const Color4F bronze{0.66f, 0.46f, 0.24f, 1}, amber{1, 0.78f, 0.37f, 1};
const Color4F ink{0.09f, 0.065f, 0.068f, 0.96f};
const Rect kEnd{812, 89, 133, 51}, kExit{843, 559, 106, 33};
const Rect kLog{718, 559, 115, 33};

Label* Write(Node& parent, const std::string& text, float size, Vec2 point,
             Color3B color = ivory) {
    auto* label = Label::createWithTTF(text, kFont, size);
    label->setPosition(point);
    label->setTextColor(Color4B(color));
    parent.addChild(label);
    return label;
}

// Coordinates are in the same 960 x 600 design space as the mouse events.
DrawNode* Plate(Node& parent, Vec2 p, float width, float height,
                Color4F fill = ink, Color4F edge = bronze, float border = 1) {
    const float w = width / 2, h = height / 2, cut = std::min(h / 2, 7.0f);
    Vec2 v[] = {{-w+cut,-h},{w-cut,-h},{w,-h+cut},{w,h-cut},
                {w-cut,h},{-w+cut,h},{-w,h-cut},{-w,-h+cut}};
    auto* shape = DrawNode::create();
    shape->drawPolygon(v, 8, fill, border, edge);
    shape->setPosition(p);
    parent.addChild(shape);
    return shape;
}

void Button(Node& parent, const Rect& area, const std::string& name, bool focus, bool enabled) {
    const Vec2 center{area.getMidX(), area.getMidY()};
    Plate(parent, center, area.size.width, area.size.height,
          enabled ? Color4F{0.33f, 0.12f, 0.09f, 1} : ink, focus ? amber : bronze, focus ? 2.f : 1.f);
    Write(parent, name, area.size.height > 40 ? 20.0f : 15.0f, center,
          enabled ? gold : Color3B{174, 160, 144});
}

TargetKind TargetOf(const core::CardDef& card) {
    for (std::uint8_t i = 0; i < card.effectCount; ++i) {
        const auto target = card.effects[i].target;
        if (target == TargetKind::SingleAlly || target == TargetKind::SingleEnemy) {
            return target;
        }
    }
    return TargetKind::Self; // No explicit target for self or whole-side effects.
}

const char* Picture(core::CardId id) {
    switch (id) {
    case 0: case 3: return "art/CA-01.png";
    case 1: case 11: return "art/CA-02.png";
    case 8: case 9: case 10: case 12: case 14: return "art/CA-09.png";
    default: return nullptr;
    }
}

std::string SupportText(const core::SupportPreview& p) {
    std::string text;
    if (p.shield) text += "护盾 +" + to_string(p.shield);
    if (p.heal) text += " 回复 " + to_string(p.heal);
    if (p.draw) text += "抽 " + to_string(p.draw) + " 张";
    if (p.energy) text += "能量 " + std::string(p.energy > 0 ? "+" : "") + to_string(p.energy);
    return text;
}

std::string Status(core::StatusId id) {
    if (id == core::StatusId::Poison) return "中毒";
    if (id == core::StatusId::Vulnerable) return "脆弱";
    return "再生";
}

std::string Extra(const core::CardDef& card) {
    std::string text;
    for (std::uint8_t i = 0; i < card.effectCount; ++i) {
        const auto& e = card.effects[i];
        if (e.verb == core::EffectVerb::Poison || e.verb == core::EffectVerb::Vulnerable) {
            text += "    " + Status(e.status) + " " + to_string(e.amount);
        }
    }
    return text;
}

struct Seat {
    ActorId id;
    float x;
    Sprite* sprite = nullptr;
    Rect Bounds() const { return {x - 106, 243, 212, 302}; }
};

class BattleView final : public Scene {
public:
    explicit BattleView(core::World world, BattleFinished onFinish = {}, std::function<void()> onLeave = {})
        : practice_(std::move(world)), onFinish_(std::move(onFinish)), onLeave_(std::move(onLeave)) {}
    explicit BattleView(std::unique_ptr<net::BattleSession> session)
        : session_(std::move(session)) {}

    bool init() override {
        if (!Scene::init() || !World().IsValid() || State().enemyCount != 1) return false;
        setName("战斗");
        art::Backdrop(*this, art::kArena);
        art::Panel(*this, {480, 300}, {960, 600}, {16, 9, 16, 60});
        art::Panel(*this, {480, 576}, {960, 48}, {25, 18, 20, 247});
        art::Panel(*this, {480, 552}, {960, 2}, {179, 131, 66, 255});
        art::Panel(*this, {480, 116}, {960, 232}, {23, 16, 20, 237});
        art::Panel(*this, {480, 234}, {960, 2}, {179, 131, 66, 255});
        if (session_) seats_ = {{0, 154}, {1, 403}, {kEnemy, 754}};
        else seats_ = {{0, 232}, {kEnemy, 728}};
        for (auto& seat : seats_) {
            auto* shadow = DrawNode::create();
            shadow->drawSolidCircle({seat.x, 311}, 69, 0, 52, 1, 0.13f, {0,0,0,0.48f});
            addChild(shadow);
            const auto& actor = Actor(seat.id);
            const char* image = nullptr;
            if (seat.id == kEnemy) {
                if (actor.enemyId == 0) image = art::kEnemy;
            } else if (actor.characterId < 2) {
                image = actor.characterId == 0 ? art::kWarrior : art::kMage;
            }
            if (image && FileUtils::getInstance()->isFileExist(image)) {
                seat.sprite = art::Place(*this, image, {seat.x, 406}, {177, 223});
            }
            if (!seat.sprite) {
                Plate(*this, {seat.x, 404}, 151, 166);
                Write(*this, Name(seat.id), 24, {seat.x, 404}, seat.id == kEnemy ? red : jade);
            }
        }
        hud_ = Node::create();
        addChild(hud_);
        if (auto* relics = CreateRelicBar(Me(), Player())) {
            // Relic slots stay fixed throughout a battle.
            relics->setPosition(204.f, 554.f);
            addChild(relics, 1);
        }
        log_ = BattleLog::create();
        log_->setVisible(false);
        addChild(log_, 10);
        log_->Append("战斗开始");
        auto* keyboard = EventListenerKeyboard::create();
        keyboard->onKeyPressed = [this](Key key, Event*) { Press(key); };
        getEventDispatcher()->addEventListenerWithSceneGraphPriority(keyboard, this);
        auto* mouse = EventListenerMouse::create();
        mouse->onMouseMove = [this](EventMouse* e) { Point({e->getCursorX(), e->getCursorY()}, false); };
        mouse->onMouseDown = [this](EventMouse* e) {
            if (e->getMouseButton() == EventMouse::MouseButton::BUTTON_RIGHT) {
                if (log_->isVisible()) ToggleLog();
                else Cancel();
            }
            if (e->getMouseButton() == EventMouse::MouseButton::BUTTON_LEFT)
                Point({e->getCursorX(), e->getCursorY()}, true);
        };
        getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
        schedule([this](float dt) { Tick(dt); }, 0.03f, "battle");
        Render();
        return true;
    }

    void SmokeKey(bool attack) {
        // 仅在自动验收中缩短连续跳过回合的播放等待，仍逐条处理事件。
        if (!attack && time_ > 0.05f) time_ = 0.05f;
        if (!CanAct()) return;
        int goal = Player().handCount;
        if (attack) {
            for (int i = 0; i < Player().handCount; ++i) {
                if (core::IsAttackCard(Card(i)) && Card(i).cost <= Player().energy) {
                    goal = i;
                    break;
                }
            }
        }
        const auto key = selected_ || focus_ == goal ? Key::KEY_ENTER :
                         goal == Player().handCount ? Key::KEY_A : Key::KEY_D;
        EventKeyboard event(key, true);
        getEventDispatcher()->dispatchEvent(&event);
    }

private:
    const core::World& World() const { return session_ ? session_->World() : practice_; }
    const core::BattleState& State() const { return World().State(); }
    const core::ActorState& Actor(ActorId id) const { return State().actors[id]; }
    ActorId Me() const { return session_ ? session_->LocalActor() : core::kPlayerActorBase; }
    const core::ActorState& Player() const { return Actor(Me()); }
    const core::CardDef& Card(int index) const { return core::kCards[Player().hand[index]]; }
    bool Pending() const { return session_ && session_->Pending(); }
    bool CanAct() const {
        return !closing_ && !Pending() && events_.empty() && time_ <= 0 &&
               State().outcome == core::Outcome::Ongoing && !Player().hasEndedTurn && Player().hp > 0;
    }
    std::string Name(ActorId id) const {
        if (id == kEnemy) return core::kEnemies[Actor(id).enemyId].name;
        if (id < State().playerCount) return core::kCharacters[Actor(id).characterId].name;
        return "战场";
    }

    void DrawSeat(const Seat& seat) {
        const auto& a = Actor(seat.id);
        const bool enemy = seat.id == kEnemy;
        const bool aimed = CanAct() && selected_ && target_ == seat.id;
        const float x = seat.x;
        if (seat.sprite) seat.sprite->setOpacity(a.hp > 0 ? 255 : 65);
        if (aimed) {
            auto* mark = DrawNode::create();
            const Color4F line = enemy ? Color4F{1,0.43f,0.23f,1} : Color4F{0.45f,1,0.9f,1};
            for (float dx : {-1.f, 1.f}) {
                for (float dy : {-1.f, 1.f}) {
                    Vec2 corner{x + dx * 87, 406 + dy * 97};
                    mark->drawSegment(corner, corner - Vec2{23*dx,0}, 2, line);
                    mark->drawSegment(corner, corner - Vec2{0,23*dy}, 2, line);
                }
            }
            mark->drawTriangle({x-10,512},{x+10,512},{x,500},line);
            hud_->addChild(mark);
        }
        Plate(*hud_, {x, 274}, 210, 58, ink, aimed ? amber : bronze, aimed ? 2.f : 1.f);
        const std::string title = (enemy ? "" : (seat.id == Me() ? "我方 · " : "队友 · ")) + Name(seat.id);
        Write(*hud_, title, 16, {x-37,286}, enemy ? red : ivory);
        Write(*hud_, "盾 " + to_string(a.shield), 15, {x+66,286}, jade);
        art::Panel(*hud_, {x, 261}, {182, 17}, {58, 41, 42, 255});
        const float fill = 182.0f * std::max<int>(0, a.hp) / a.maxHp;
        if (fill > 0) art::Panel(*hud_, {x-91+fill/2,261}, {fill,17},
                                enemy ? Color4B{161,56,43,255} : Color4B{29,112,101,255});
        Write(*hud_, to_string(a.hp) + " / " + to_string(a.maxHp), 14, {x,262});
        std::string info;
        if (enemy) {
            const auto& intent = core::kIntents[a.intent];
            info = std::string("意图  ") + intent.name;
            if (intent.effectCount && intent.effects[0].pct == 0)
                info += " " + to_string(intent.effects[0].amount);
            if (a.intentTarget < State().playerCount && intent.target == TargetKind::SingleEnemy)
                info += "  →  " + Name(a.intentTarget);
        } else {
            info = a.hasEndedTurn ? "已结束回合" : "能量 " + to_string(a.energy);
        }
        for (const auto& status : a.status)
            if (status.layers > 0) info += "   " + Status(status.id) + to_string(status.layers);
        if (a.hp <= 0) info = "已倒下";
        if (aimed) info = enemy ? "点击此处攻击" : "点击此处支援";
        auto* label = Write(*hud_, info, 15, {x,529}, aimed ? gold : enemy ? red : jade);
        float width = label->getContentSize().width;
        if (width > 240) label->setScale(240 / width);
        Plate(*hud_, {x,529}, std::min(240.f,width)+28, 30, ink, aimed ? amber : bronze)
            ->setLocalZOrder(-1);
    }

    std::string Summary(int i) const {
        const auto& card = Card(i);
        if (core::IsAttackCard(card)) {
            const auto f = World().CardFaceDamage(Me(), card.id);
            return "伤害 " + to_string(f.base) + (f.bonus ? "(+" + to_string(f.bonus) + ")" : "");
        }
        const auto text = SupportText(World().PreviewSupport(Me(), card.id, core::kNoActor, Me()));
        return text.empty() ? "技能" : text;
    }

    float Stride() const { return std::min(128.f, 638.f / std::max<int>(1, Player().handCount)); }
    float CardX(int i) const { return 480 + (i - (Player().handCount-1)*0.5f)*Stride(); }

    void DrawCard(int i) {
        const auto& card = Card(i);
        const bool chosen = selected_ == i && CanAct();
        const bool focused = CanAct() && focus_ == i && !selected_;
        const bool ready = CanAct() && card.cost <= Player().energy;
        auto* node = Node::create();
        node->setPosition(CardX(i), chosen ? 113.f : focused ? 107.f : 93.f);
        hud_->addChild(node, chosen || focused ? 2 : 1);
        node->setScale(chosen || focused ? 1.04f : std::min(1.f, (Stride()-7)/118));
        if (chosen || focused) {
            Plate(*node, {0,0}, 120, 169, ink, chosen ? amber : bronze, 2);
        }
        art::Place(*node, art::kCardFrame, {0,0}, {118,165});
        art::Panel(*node, {0,14}, {97,62}, {39,27,23,255});
        if (auto* image = Picture(card.id)) {
            auto* sprite = art::Place(*node, image, {0,14}, {95,57});
            if (sprite && card.id == 9) sprite->setColor({138,255,160});
            if (sprite && (card.id == 12 || card.id == 11)) sprite->setColor({140,200,255});
        } else {
            Write(*node, "抽牌", 20, {0,14}, gold);
        }
        Plate(*node, {0,65}, 107, 26, {0.15f,0.09f,0.07f,1});
        auto* gem = DrawNode::create();
        gem->drawSolidCircle({-40,65}, 12, 0, 24, amber);
        gem->drawSolidCircle({-40,65}, 10, 0, 24, {0.09f,0.33f,0.37f,1});
        node->addChild(gem);
        Write(*node, to_string(card.cost), 16, {-40,65});
        Write(*node, card.name, 17, {9,65}, gold);
        Write(*node, Summary(i), 14, {0,-37}, ivory);
        Write(*node, core::IsAttackCard(card) ? "攻 击" : "技 能", 13, {0,-60},
              core::IsAttackCard(card) ? red : jade);
        if (!ready) art::Panel(*node,{0,0},{118,165},{15,11,15,128});
    }

    std::string Hint() const {
        if (time_ > 0 || !events_.empty()) return message_.empty() ? "正在结算" : message_;
        if (Pending()) return "等待主机确认";
        if (Player().hp <= 0) return "已倒下，正在观战";
        if (Player().hasEndedTurn) return "等待队友结束回合";
        if (!message_.empty()) return message_;
        if (!Player().energy) return "能量耗尽，点击右侧结束回合";
        const int i = selected_.value_or(focus_);
        if (i < 0 || i >= Player().handCount)
            return "点击手牌出牌    ·    单体攻击需再点击敌人确认";
        const auto& card = Card(i);
        const std::string name = std::string(card.name) + "    ";
        if (card.cost > Player().energy) return name + "能量不足";
        const ActorId id = selected_ ? target_ : kEnemy;
        const auto d = World().PreviewDamage(Me(), card.id, id);
        if (d.valid) {
            return name + "伤害 " + to_string(d.total) + "    破盾 " + to_string(d.shieldAbsorbed) +
                "    掉血 " + to_string(d.hpLost) + (d.lethal ? "    可击败" : Extra(card)) +
                (selected_ ? "     |     点击立绘确认，右键取消" :
                 TargetOf(card) == TargetKind::SingleEnemy ? "     |     点击选牌" : "     |     点击打出");
        }
        const auto support = World().PreviewSupport(Me(), card.id, selected_ ? id : core::kNoActor,
                                                    selected_ ? id : Me());
        return name + SupportText(support) + (selected_ ? "    点击队友确认" : "    点击打出");
    }

    void Render() {
        hud_->removeAllChildren();
        const auto mode = session_ ? "局域网" : onFinish_ ? "单机冒险" : "单机练习";
        Write(*hud_, std::string(mode) + "  /  " + Name(Me()),
              18, {108,577}, gold);
        Write(*hud_, "第 " + to_string(State().round) + " 回合", 21, {577,577});
        Button(*hud_, kExit, onLeave_ ? "返回地图" : "返回菜单", false, true);
        Button(*hud_, kLog, "日志  L", false, true);
        for (const auto& seat : seats_) DrawSeat(seat);
        Write(*hud_, Hint(), 16, {480,218}, selected_ ? gold : ivory);
        auto* orb = DrawNode::create();
        orb->drawSolidCircle({81,113}, 45, 0, 48, bronze);
        orb->drawSolidCircle({81,113}, 43, 0, 48, ink);
        orb->drawSolidCircle({81,113}, 39, 0, 48, {0.07f,0.27f,0.28f,1});
        hud_->addChild(orb);
        Write(*hud_, "能 量", 14, {81,132}, jade);
        Write(*hud_, to_string(Player().energy), 34, {81,102});
        Write(*hud_, "抽牌堆  " + to_string(Player().drawCount), 16, {81,40}, gold);
        Write(*hud_, "弃牌堆  " + to_string(Player().discardCount), 16, {878,40}, gold);
        for (int i = 0; i < Player().handCount; ++i) DrawCard(i);
        Button(*hud_, kEnd, !CanAct() ? "等待中" : selected_ ? "取消选牌" : "结束回合",
               focus_ == Player().handCount || (CanAct() && !Player().energy), CanAct());
    }

    void Cancel() {
        if (!selected_ || closing_) return;
        focus_ = *selected_;
        selected_.reset();
        message_.clear();
        Render();
    }

    void Choose(int i) {
        if (!CanAct() || i < 0 || i >= Player().handCount) return;
        if (selected_ == i) { Cancel(); return; }
        const auto& card = Card(i);
        if (card.cost > Player().energy) {
            message_ = "能量不足，请换牌或结束回合";
            Render();
            return;
        }
        message_.clear();
        selected_.reset();
        focus_ = i;
        const auto kind = TargetOf(card);
        if (kind == TargetKind::Self) {
            Submit({core::Verb::PlayCard, Me(), static_cast<std::uint8_t>(i), core::kNoActor});
            return;
        }
        selected_ = i;
        target_ = kind == TargetKind::SingleEnemy ? kEnemy : Me();
        Render();
    }

    bool ValidTarget(ActorId id) const {
        return selected_ && Actor(id).hp > 0 &&
               ((TargetOf(Card(*selected_)) == TargetKind::SingleEnemy) == (id == kEnemy));
    }

    void Confirm() {
        if (ValidTarget(target_)) {
            Submit({core::Verb::PlayCard, Me(), static_cast<std::uint8_t>(*selected_), target_});
        }
    }

    void ToggleLog() {
        log_->setVisible(!log_->isVisible());
    }

    void Point(Vec2 p, bool click) {
        if (closing_) return;
        if (log_->isVisible()) return;
        if (click && kLog.containsPoint(p)) { ToggleLog(); return; }
        if (click && kExit.containsPoint(p)) { Leave(); return; }
        if (!CanAct()) return;
        if (selected_) {
            for (const auto& seat : seats_) {
                if (seat.Bounds().containsPoint(p) && ValidTarget(seat.id)) {
                    const bool changed = target_ != seat.id;
                    target_ = seat.id;
                    if (click) Confirm();
                    else if (changed) Render();
                    return;
                }
            }
        }
        int next = -1;
        if (kEnd.containsPoint(p)) next = Player().handCount;
        for (int i = 0; i < Player().handCount; ++i) {
            const float scale = std::min(1.f, (Stride()-7)/118);
            const float y = selected_ == i ? 113.f : (!selected_ && focus_ == i) ? 107.f : 93.f;
            const float half = (selected_ == i || (!selected_ && focus_ == i)) ? 86.f : 82*scale;
            if (std::abs(p.x - CardX(i)) < (Stride()-4)/2 && std::abs(p.y-y) < half) next = i;
        }
        if (click && next == Player().handCount) {
            if (selected_) Cancel();
            else Submit({core::Verb::EndTurn, Me()});
        } else if (click && next >= 0) {
            Choose(next);
        } else if (focus_ != next) {
            focus_ = next;
            message_.clear();
            Render();
        }
    }

    void Press(Key key) {
        if (closing_) return;
        if (key == Key::KEY_L) { ToggleLog(); return; }
        if (log_->isVisible()) {
            if (key == Key::KEY_ESCAPE || key == Key::KEY_G) ToggleLog();
            if (key == Key::KEY_UP_ARROW) log_->Scroll(1);
            if (key == Key::KEY_DOWN_ARROW) log_->Scroll(-1);
            return;
        }
        if (key == Key::KEY_G || key == Key::KEY_ESCAPE) {
            if (selected_) Cancel();
            else Leave();
            return;
        }
        if (!CanAct()) return;
        if (key == Key::KEY_ENTER || key == Key::KEY_F) {
            if (selected_) Confirm();
            else if (focus_ == Player().handCount || !Player().handCount) Submit({core::Verb::EndTurn, Me()});
            else Choose(std::max(0, focus_));
            return;
        }
        const bool prev = key == Key::KEY_A || key == Key::KEY_W;
        if (!prev && key != Key::KEY_D && key != Key::KEY_S) return;
        if (selected_) {
            for (const auto& seat : seats_)
                if (seat.id != target_ && ValidTarget(seat.id)) { target_ = seat.id; break; }
        } else {
            const int n = Player().handCount + 1;
            focus_ = focus_ < 0 ? (prev ? n-1 : 0) : (focus_ + (prev ? n-1 : 1)) % n;
        }
        message_.clear();
        Render();
    }

    void Submit(core::Command cmd) {
        if (!CanAct()) return;
        cmd.round = State().round;
        selected_.reset();
        focus_ = -1;
        message_.clear();
        if (session_) {
            Consume(session_->Submit(cmd));
        } else {
            const auto step = practice_.Step(cmd);
            if (step.code == core::StepCode::Ok) {
                Queue(step.events, step.eventCount);
            } else {
                message_ = "操作未生效，请重新选择";
            }
        }
        if (!closing_) Render();
    }

    void Consume(const net::BattleTick& tick) {
        if (tick.error != net::LanError::None) {
            Leave(LanErrorText(tick.error));
            return;
        }
        if (tick.appliedEvents) {
            Queue(tick.appliedEvents->data(), tick.appliedEvents->size());
            if (selected_ && (*selected_ >= Player().handCount || Player().hp <= 0 ||
                              Player().hasEndedTurn || !ValidTarget(target_))) {
                selected_.reset();
            }
            focus_ = -1;
            message_.clear();
        } else if (tick.code && *tick.code != core::StepCode::Ok) {
            message_ = "操作未生效，请重新选择";
        }
    }

    // One update is one command. Use its discard event to identify the played card
    // on both devices, including remote plays. Never infer a card from a changed index.
    std::string EffectMessage(const core::Event& e) const {
        const auto who = Name(e.target) + "    ";
        switch (e.type) {
        case EventType::Damage:
            return who + "受到伤害 " + to_string(e.amount) + "    破盾 " +
                   to_string(e.shieldAbsorbed) + "    掉血 " + to_string(e.hpLost);
        case EventType::EnergyChanged:
            return who + "能量 " + (e.amount > 0 ? "+" : "") + to_string(e.amount) +
                   "    剩余 " + to_string(e.index);
        case EventType::CardMoved:
            if (!e.movedToDiscard && e.target == Me() && e.card < core::kCardCount)
                return who + "抽到 " + core::kCards[e.card].name;
            return {};
        case EventType::ShieldCleared: return who + "护盾清空";
        case EventType::ShieldChanged: return who + "护盾 +" + to_string(e.amount);
        case EventType::Heal: return who + "回复 +" + to_string(e.amount);
        case EventType::ActorDowned: return who + "倒下";
        case EventType::StatusApplied: return who + Status(e.status) + " +" + to_string(e.amount);
        case EventType::PhaseChanged: return e.phase == core::Phase::EnemyTurn ? "敌方行动" : "";
        default: return {};
        }
    }

    void Queue(const core::Event* events, std::size_t count) {
        for (std::size_t i = 0; i < count; ++i) {
            const auto& e = events[i];
            if (e.type == EventType::CardMoved && e.movedToDiscard && e.card < core::kCardCount) {
                // 核心最后才弃牌。只用它标明本次出牌，后面的效果保持原序。
                log_->Append(Name(e.source) + "  打出  " + core::kCards[e.card].name);
                events_.push_back(e);
                break;
            }
        }
        for (std::size_t i = 0; i < count; ++i) {
            const auto& e = events[i];
            // 队友的每张入手牌对应一个事件，只合并相邻且同一人的抽牌。
            if (e.type == EventType::CardMoved && !e.movedToDiscard && e.target != Me()) {
                const auto first = i;
                while (i + 1 < count) {
                    const auto& next = events[i + 1];
                    if (next.type != EventType::CardMoved || next.movedToDiscard ||
                        next.target != e.target) break;
                    ++i;
                }
                log_->Append("队友抽牌 " + to_string(i - first + 1) + " 张");
                continue;
            }
            auto line = EffectMessage(e);
            if (e.type == EventType::Damage && e.source != e.target)
                line = Name(e.source) + " → " + line;
            if (!line.empty()) log_->Append(std::move(line));

            if (e.type == EventType::Damage || e.type == EventType::Heal ||
                e.type == EventType::StatusApplied || e.type == EventType::ActorDowned ||
                (e.type == EventType::ShieldChanged && e.amount > 0) ||
                (e.type == EventType::PhaseChanged && e.phase == core::Phase::EnemyTurn))
                events_.push_back(e);
        }
    }

    void ShowPlay(const core::Event& e) {
        const auto& card = core::kCards[e.card];
        message_ = Name(e.source) + "  打出  " + card.name;
        auto* tile = Node::create();
        tile->setPosition(session_ ? 570.f : 480.f, 335);
        addChild(tile);
        Plate(*tile, {0,0}, 106, 114, ink, amber);
        Write(*tile, Name(e.source), 14, {0,39}, jade);
        if (auto* path = Picture(e.card)) art::Place(*tile,path,{0,2},{82,48});
        else Write(*tile, "抽牌", 16, {0,2});
        Write(*tile, card.name, 18, {0,-36}, gold);
        tile->setScale(0.6f);
        tile->runAction(Sequence::create(
            Spawn::create(MoveBy::create(0.16f,{0,68}),ScaleTo::create(0.16f,1),nullptr),
            DelayTime::create(0.38f), ScaleTo::create(0.12f,0), RemoveSelf::create(), nullptr));
        time_ = 0.24f;
    }

    void Animate(const core::Event& e) {
        time_ = 0.32f;
        if (e.type == EventType::CardMoved) { ShowPlay(e); return; }
        if (e.type == EventType::PhaseChanged) {
            message_ = "敌方行动";
            return;
        }
        if (e.target >= core::kMaxActors) return;
        const bool hit = e.type == EventType::Damage;
        std::string floating;
        if (hit) {
            floating = e.hpLost ? "-" + to_string(e.hpLost) : "格挡";
            time_ = 0.55f;
        } else {
            if (e.type == EventType::ShieldChanged) floating = "护盾 +" + to_string(e.amount);
            if (e.type == EventType::Heal) floating = "回复 +" + to_string(e.amount);
            if (e.type == EventType::ActorDowned) floating = "倒下";
            if (e.type == EventType::StatusApplied) floating = Status(e.status) + " +" + to_string(e.amount);
        }
        message_ = EffectMessage(e);
        for (const auto& seat : seats_) {
            if (seat.id == e.source && hit && e.source != e.target && seat.sprite) {
                const Vec2 step{seat.id == kEnemy ? -32.f : 32.f, 4};
                seat.sprite->runAction(Sequence::create(MoveBy::create(0.1f,step),
                    MoveBy::create(0.18f,-step), nullptr));
            }
            if (seat.id != e.target) continue;
            if (hit && seat.sprite) {
                seat.sprite->runAction(Sequence::create(TintTo::create(0.1f,255,92,70),
                    TintTo::create(0.2f,255,255,255),nullptr));
            }
            auto* number = Write(*this, floating, 28, {seat.x+53,413}, hit ? red : jade);
            number->enableOutline(Color4B::BLACK, 2);
            number->runAction(Sequence::create(MoveBy::create(0.35f,{0,42}),
                FadeOut::create(0.2f), RemoveSelf::create(), nullptr));
        }
    }

    void Tick(float dt) {
        if (closing_) return;
        bool dirty = false;
        if (session_ && State().outcome == core::Outcome::Ongoing) {
            auto tick = session_->Poll(net::LanClock::now()+1ms);
            dirty = tick.code.has_value() || tick.appliedEvents.has_value();
            Consume(tick);
            if (closing_) return;
        }
        if (time_ > 0) {
            time_ -= dt;
            if (time_ <= 0) { message_.clear(); dirty = true; }
        }
        if (time_ <= 0 && !events_.empty()) {
            Animate(events_.front());
            events_.pop_front();
            dirty = true;
        } else if (time_ <= 0 && State().outcome != core::Outcome::Ongoing) {
            Finish();
            return;
        }
        if (dirty) Render();
    }

    void Leave(const char* notice = nullptr) {
        // 已判胜负的章节战斗必须走 Finish，不能在结算动画中撤回。
        if (onFinish_ && State().outcome != core::Outcome::Ongoing) return;
        closing_ = true;
        if (onLeave_) onLeave_();
        else Director::getInstance()->replaceScene(CreateMainMenu(notice));
    }

    void Finish() {
        closing_ = true;
        if (onFinish_) {
            onFinish_(State());
            return;
        }
        auto* scene = Scene::create();
        scene->setName(session_ ? "联机结算" : "单机结算");
        art::Backdrop(*scene, art::kResult);
        Plate(*scene, {480,300}, 398, 300);
        const bool won = State().outcome == core::Outcome::Victory;
        Write(*scene, scene->getName(), 18, {480,411}, gold);
        Write(*scene, won ? "胜 利" : "战 败", 44, {480,348}, won ? gold : red);
        Write(*scene, Name(Me()) + "    第 " + to_string(State().round) + " 回合    剩余生命 " +
              to_string(Player().hp), 18, {480,280});
        const auto hero = Player().characterId;
        auto* menu = Menu::create();
        menu->setPosition(Vec2::ZERO);
        scene->addChild(menu);
        auto make = [menu](const char* text, float x, const ccMenuCallback& cb) {
            auto* label = Label::createWithTTF(text, kFont, 20);
            auto* item = MenuItemLabel::create(label, cb);
            item->setPosition(x,208);
            menu->addChild(item);
        };
        make("返回主菜单", session_ ? 480.f : 559.f, [](Ref*) {
            Director::getInstance()->replaceScene(CreateMainMenu());
        });
        if (!session_) make("再战一场", 397, [hero](Ref*) {
            Director::getInstance()->replaceScene(CreatePractice(hero));
        });
        auto* keys = EventListenerKeyboard::create();
        keys->onKeyPressed = [hero, solo = !session_](Key key, Event*) {
            if (key == Key::KEY_G || key == Key::KEY_ESCAPE)
                Director::getInstance()->replaceScene(CreateMainMenu());
            if (key == Key::KEY_F || key == Key::KEY_ENTER)
                Director::getInstance()->replaceScene(solo ? CreatePractice(hero) : CreateMainMenu());
        };
        scene->getEventDispatcher()->addEventListenerWithSceneGraphPriority(keys, scene);
        Director::getInstance()->replaceScene(scene);
    }

    core::World practice_;
    std::unique_ptr<net::BattleSession> session_;
    BattleFinished onFinish_;
    std::function<void()> onLeave_;
    BattleLog* log_ = nullptr;
    std::vector<Seat> seats_;
    Node* hud_ = nullptr;
    int focus_ = -1;
    std::optional<int> selected_;
    ActorId target_ = core::kNoActor;
    std::deque<core::Event> events_;
    std::string message_;
    float time_ = 0;
    bool closing_ = false;
};

Scene* Open(BattleView* view) {
    if (!view->init()) {
        delete view;
        return nullptr;
    }
    view->autorelease();
    return view;
}

}  // namespace

bool DriveChapterBattle(cocos2d::Scene* scene, bool attack) {
    auto* battle = dynamic_cast<BattleView*>(scene);
    if (!battle) return false;
    battle->SmokeKey(attack);
    return true;
}

Scene* CreatePractice(std::uint8_t character) {
    if (character >= core::kCharacterCount || character > 1) return CreateMainMenu("角色不可用");
    core::BattleConfig config;
    config.enemyCount = 1;
    config.enemyIds[0] = 0;
    auto& player = config.players[0];
    player.characterId = character;
    const auto& def = core::kCharacters[character];
    player.deckCount = def.starterCount;
    std::copy_n(def.starterDeck, def.starterCount, player.deck);
    for (core::RelicId id = 0; id < core::kRelicCount; ++id)
        if (core::kRelics[id].obtain == core::RelicObtain::Initial)
            player.relics[player.relicCount++] = id;
    auto* view = Open(new BattleView(core::World::Create(config, 20261213u)));
    return view ? view : CreateMainMenu("无法创建练习战斗");
}

Scene* CreateChapterBattle(core::World world, BattleFinished onFinish, std::function<void()> onLeave) {
    if (!onFinish || !onLeave) return nullptr;
    return Open(new BattleView(std::move(world), std::move(onFinish), std::move(onLeave)));
}

Scene* CreateBattleView(std::unique_ptr<net::BattleSession> session) {
    return session ? Open(new BattleView(std::move(session))) : nullptr;
}

}  // namespace game
