#include "BattleView.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <deque>
#include <optional>
#include <tuple>
#include <string>
#include <utility>
#include <vector>

#include <cocos2d.h>

#include "BattleLog.h"
#include "CardText.h"
#include "LanStageHud.h"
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
constexpr auto kFirstEnemy = core::kEnemyActorBase;
constexpr auto kDisplay = art::kDisplayFont;

const Color3B gold{255, 212, 125}, ivory{255, 241, 212}, jade{134, 235, 216}, red{255, 154, 118};
const Color4F bronze{0.66f, 0.46f, 0.24f, 1}, amber{1, 0.78f, 0.37f, 1};
const Color4F ink{0.09f, 0.065f, 0.068f, 0.96f};
const Rect kEnd{818, 86, 130, 41}, kExit{838, 568, 109, 27};
const Rect kLog{729, 568, 99, 27};
const Rect kDraw{11,22,140,36}, kDiscard{809,22,140,36};
const Rect kPrev{110,139,130,36}, kNext{365,139,130,36}, kClose{783,516,110,30};
const Rect kStay{298,215,166,40}, kQuit{496,215,166,40};
constexpr int kPilePerPage = 7;
constexpr float kPileRowY = 436.f;
constexpr float kPileRowStep = 37.f;
enum class Panel { None, Draw, Discard, Exit };

struct PileRow {
    core::CardId id;
    std::string name;
    int cost;
    bool attack;
    int copies;
};

// Build a separate, sorted summary. No pile indices or live card pointers reach the UI.
std::vector<PileRow> PileRows(const core::ActorState& owner, bool draw) {
    const auto* pile = draw ? owner.draw : owner.discard;
    const auto count = draw ? owner.drawCount : owner.discardCount;
    std::vector<PileRow> rows;
    for (int i = 0; i < count; ++i) {
        const auto& card = core::kCards[pile[i]];
        auto row = std::find_if(rows.begin(), rows.end(),
            [&](const PileRow& r) { return r.id == card.id; });
        if (row == rows.end()) rows.push_back({card.id, card.name, card.cost, core::IsAttackCard(card), 1});
        else ++row->copies;
    }
    std::sort(rows.begin(), rows.end(), [](const PileRow& a, const PileRow& b) {
        return std::tie(a.cost, a.attack, a.name) < std::tie(b.cost, b.attack, b.name);
    });
    return rows;
}

Label* Write(Node& parent, const std::string& text, float size, Vec2 point,
             Color3B color = ivory) {
    auto* label = Label::createWithTTF(text, kDisplay, size);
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

void Button(Node& parent, const Rect& area, const std::string& name, bool focus, bool enabled, float inset = 0) {
    const Vec2 center{area.getMidX(), area.getMidY()};
    Plate(parent, center, area.size.width, area.size.height,
          enabled ? Color4F{0.24f, 0.10f, 0.08f, 1} : ink, focus ? amber : bronze, focus ? 2.f : 1.f);
    Write(parent, name, area.size.height > 40 ? 20.0f : 15.0f, center + Vec2(inset,0),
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

void Diamond(DrawNode& node, Vec2 p, float r, Color4F c) {
    Vec2 v[] = {{p.x-r,p.y},{p.x,p.y+r},{p.x+r,p.y},{p.x,p.y-r}};
    node.drawSolidPoly(v, 4, c);
}

struct Portrait { const char* path; int feet; };

// Foot baseline in each 512 x 768 source image, measured from its top.
Portrait EnemyArt(const core::EnemyDef& def, int slot) {
    if (def.id == 5) {
        constexpr Portrait variants[] = {{"art/EN-horn.png",617},{"art/EN-jaw.png",587},{"art/EN-ridge.png",621}};
        return variants[slot % 3];
    }
    if (def.id == 3 || def.id == 4) return {"art/EN-warlock.png",729};
    if (def.id == 1) return {"art/EN-iron.png",639};
    if (def.id == 6) return {"art/EN-elite.png",717};
    if (def.id == 2) return {"art/EN-boss.png",711};
    return {art::kEnemy,735};
}

// The first encounter slot identifies the stage in both chapter modes.
const char* ArenaFor(unsigned id) {
    switch (id) {
    case 2: return "art/SC-Eclipse.png";
    case 1: case 6: return "art/SC-Forge.png";
    case 3: case 4: case 5: return "art/SC-Crypt.png";
    default: return art::kArena;
    }
}

constexpr float kGround = 241.f;
constexpr float kBarY = kGround - 47.f;
constexpr float kHintY = 162.f;
constexpr float kPortraitHeight = 222.f;

struct Seat {
    ActorId id;
    float x;
    float width;
    Sprite* sprite = nullptr;
    DrawNode* shadow = nullptr;
    Color3B tone = Color3B::WHITE;
    Rect Bounds() const { return {x - width/2, 178, width, 324}; }
};

class BattleView final : public Scene {
public:
    explicit BattleView(core::World world, BattleFinished onFinish = {}, std::function<void()> onLeave = {})
        : practice_(std::move(world)), onFinish_(std::move(onFinish)), onLeave_(std::move(onLeave)) {}
    explicit BattleView(std::unique_ptr<net::BattleSession> session, bool confirmExit)
        : session_(std::move(session)), panel_(confirmExit ? Panel::Exit : Panel::None) {}

    bool init() override {
        if (!Scene::init() || !World().IsValid() || State().enemyCount > 3) return false;
        setName("战斗");
        const auto lead = Actor(kFirstEnemy).enemyId;
        // Keep the eclipse below the toolbar and the arena floor behind the feet.
        art::Panel(*this,{480,300},{960,600},{15,9,16,255});
        if (!art::Place(*this,ArenaFor(lead),{480,lead == 0 ? 329.f : 296.f},{960,540},true)) return false;
        art::Panel(*this,{480,300},{960,600},{23,10,17,45});
        auto* shade = LayerGradient::create({22,11,18,0},{14,8,13,255},{0,-1});
        shade->setContentSize({960,238});
        addChild(shade);
        if (lead == 0) {
            auto* seal = DrawNode::create();
            for (float r : {142.f,149.f,187.f}) {
                seal->drawCircle({480,kGround},r,0,96,false,1,0.23f,{0.92f,0.63f,0.27f,0.26f});
            }
            for (int i=0;i<32;++i) {
                const float a = i * 0.19634954f;
                Diamond(*seal,{480+168*std::cos(a),kGround+38*std::sin(a)},i%4 ? 2.f : 5.f,
                        {0.98f,0.68f,0.33f,0.39f});
            }
            addChild(seal);
        }
        art::Panel(*this,{480,582},{960,36},{25,15,21,248});
        art::Panel(*this,{480,564},{960,2},{183,131,65,255});
        // Players and enemies occupy separate, non-contiguous actor ranges.
        const int count = State().playerCount + State().enemyCount;
        const float pitch = 944.f / count;
        const float width = std::min(210.f, pitch - 10);
        for (int i = 0; i < count; ++i) {
            const bool ally = i < State().playerCount;
            const auto id = static_cast<ActorId>(ally ? core::kPlayerActorBase + i :
                                                kFirstEnemy + i - State().playerCount);
            seats_.push_back({id, 8 + (i + 0.5f) * pitch, width});
        }
        for (auto& seat : seats_) {
            auto* shadow = DrawNode::create();
            shadow->drawSolidCircle({seat.x,kGround}, 58, 0, 52, 1, 0.13f, {0,0,0,0.48f});
            addChild(shadow);
            seat.shadow = shadow;
            const auto& actor = Actor(seat.id);
            const char* image = nullptr;
            Portrait enemy{};
            if (IsEnemy(seat.id)) {
                enemy = EnemyArt(core::kEnemies[actor.enemyId], seat.id-kFirstEnemy);
                image = enemy.path;
            } else {
                seat.sprite = art::Hero(*this,actor.characterId,{seat.x,kGround+97},{seat.width-18,kPortraitHeight});
            }
            if (image && FileUtils::getInstance()->isFileExist(image)) {
                seat.sprite = art::Place(*this, image, {seat.x,kGround+97}, {seat.width-18, kPortraitHeight});
                if (seat.sprite && IsEnemy(seat.id)) {
                    if (image == art::kEnemy) seat.sprite->setFlippedX(true);
                    if (actor.enemyId == 4) {
                        seat.sprite->setScale(seat.sprite->getScale()*0.84f);
                        seat.tone = Color3B(169,177,190);
                        seat.sprite->setColor(seat.tone);
                    }
                    seat.sprite->setPositionY(kGround - 2 + (enemy.feet-384)*seat.sprite->getScale());
                }
            }
            if (actor.hp <= 0 && seat.sprite) { seat.sprite->setVisible(false); shadow->setVisible(false); }
            if (!seat.sprite) {
                Plate(*this, {seat.x, 340}, 151, 166);
                Write(*this, Name(seat.id), 24, {seat.x, 340}, IsEnemy(seat.id) ? red : jade);
            }
        }
        arrow_ = DrawNode::create();
        arrow_->setVisible(false);
        addChild(arrow_); // Keep the hint bar and health values legible above the trail.
        overlay_ = Node::create();
        addChild(overlay_, 20);
        hud_ = Node::create();
        addChild(hud_);
        if (auto* relics = CreateRelicBar(Me(), Player())) {
            // Relic slots stay fixed throughout a battle.
            const int relicCount = Player().relicCount;
            const bool single = relicCount <= 2;
            relics->setScale(single ? 1.f : 0.76f);
            relics->setPosition(205.f, single ? 548.f : 565.f);
            if (relicCount > 0) Plate(*this,{single ? 205.f+71.f*relicCount : 313.f,582},
                single ? 142.f*relicCount+6 : 220.f,single ? 26.f : 34.f,ink,bronze)->setLocalZOrder(1);
            addChild(relics, 1);
        }
        log_ = BattleLog::create();
        log_->setVisible(false);
        addChild(log_, 10);
        LogOpening();
        auto* keyboard = EventListenerKeyboard::create();
        keyboard->onKeyPressed = [this](Key key, Event*) { Press(key); };
        getEventDispatcher()->addEventListenerWithSceneGraphPriority(keyboard, this);
        auto* mouse = EventListenerMouse::create();
        mouse->onMouseMove = [this](EventMouse* e) { Point({e->getCursorX(), e->getCursorY()}, false); };
        mouse->onMouseDown = [this](EventMouse* e) {
            if (e->getMouseButton() == EventMouse::MouseButton::BUTTON_RIGHT) {
                if (panel_ != Panel::None) OpenPanel(Panel::None);
                else if (log_->isVisible()) ToggleLog();
                else Cancel();
            }
            if (e->getMouseButton() == EventMouse::MouseButton::BUTTON_LEFT)
                Point({e->getCursorX(), e->getCursorY()}, true);
        };
        mouse->onMouseUp = [this](EventMouse* e) {
            if (e->getMouseButton() == EventMouse::MouseButton::BUTTON_LEFT)
                Release({e->getCursorX(),e->getCursorY()});
        };
        getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
        auto* curtain = LayerColor::create({20,10,15,220});
        addChild(curtain,30);
        curtain->runAction(Sequence::create(FadeOut::create(0.30f), RemoveSelf::create(), nullptr));
        schedule([this](float dt) { Tick(dt); }, 0.03f, "battle");
        Render();
        if (panel_ == Panel::Exit) RenderPanel();
        return true;
    }

    // Runs on an isolated World before the regular scene route smoke.
    bool SmokeControls() {
        if (seats_.size() != 5 || !Player().handCount) return false;
        for (std::size_t i = 1; i < seats_.size(); ++i)
            if (seats_[i-1].Bounds().intersectsRect(seats_[i].Bounds())) return false;
        const auto checksum = World().Save().checksum;
        Press(Key::KEY_Q);
        const auto rows = PileRows(Player(), true);
        if (panel_ != Panel::Draw || rows.size() != 1 || rows[0].copies != Player().drawCount) return false;
        Press(Key::KEY_ENTER);
        Press(Key::KEY_E);
        if (panel_ != Panel::Discard || !PileRows(Player(), false).empty()) return false;
        Press(Key::KEY_ESCAPE);
        if (panel_ != Panel::None || World().Save().checksum != checksum) return false;
        Press(Key::KEY_ENTER);
        if (!selected_ || target_ != kFirstEnemy) return false;
        Press(Key::KEY_A);
        if (target_ != kFirstEnemy + 2) return false;
        Press(Key::KEY_D);
        if (target_ != kFirstEnemy) return false;
        const auto hp = Actor(kFirstEnemy + 1).hp;
        const Vec2 card = Pose(*selected_).center;
        Point(card,true);
        Point({480,560},false);
        if (!arrow_->isVisible()) return false;
        Release({480,560});
        if (selected_ || arrow_->isVisible() || World().Save().checksum != checksum) return false;
        Point(Pose(0).center,true);
        Point({seats_[3].x,400},false);
        if (!arrow_->isVisible() || target_ != kFirstEnemy+1) return false;
        Release({seats_[3].x,400});
        if (arrow_->isVisible()) return false;
        return Actor(kFirstEnemy + 1).hp < hp && Actor(kFirstEnemy).hp == Actor(kFirstEnemy).maxHp &&
               Actor(kFirstEnemy + 2).hp == Actor(kFirstEnemy + 2).maxHp;
    }

    // Scene-smoke only: read the same hint string that Render() puts above the hand.
    std::string SmokeHint(bool select) {
        focus_ = 0;
        selected_.reset();
        if (select) {
            selected_ = 0;
            target_ = FirstEnemy();
        }
        return Hint();
    }

    void SmokeKey(bool attack) {
        // 仅在自动验收中缩短连续跳过回合的播放等待，仍逐条处理事件。
        if (!attack && Player().hp > 0 && time_ > 0.05f) time_ = 0.05f;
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
    bool IsEnemy(ActorId id) const {
        return id >= kFirstEnemy && id < kFirstEnemy + State().enemyCount;
    }
    ActorId FirstEnemy() const {
        for (const auto& s : seats_) if (IsEnemy(s.id) && Actor(s.id).hp > 0) return s.id;
        return core::kNoActor;
    }

    // World::Create has already applied the opening shield before the view
    // exists, so those effects cannot arrive through Queue(). Spell them out
    // once here; otherwise a relic's +5 is easy to miss in the battle log.
    void LogOpening() {
        log_->Append("战斗开始");
        const auto& p = Player();
        if (p.characterId < core::kCharacterCount) {
            const auto& who = core::kCharacters[p.characterId];
            for (std::uint8_t i = 0; i < p.relicCount; ++i) {
                const auto id = p.relics[i];
                if (id >= core::kRelicCount) continue;
                const auto& relic = core::kRelics[id];
                if (relic.timing == core::RelicTiming::BattleStart &&
                    relic.effect.verb == core::EffectVerb::Shield)
                    log_->Append(std::string(relic.name) + "    开场护盾 +" +
                                 to_string(relic.effect.amount));
            }
            if (who.turnStartShield > 0)
                log_->Append(std::string(who.name) + "    回合开始护盾 +" +
                             to_string(who.turnStartShield));
        }
        if (p.shield > 0) log_->Append("开场护盾合计 " + to_string(p.shield));
        for (std::uint8_t i = 0; i < State().actorCount; ++i)
            logShield_[i] = Actor(static_cast<ActorId>(i)).shield;
    }
    std::string Name(ActorId id) const {
        if (IsEnemy(id)) {
            std::string name = core::kEnemies[Actor(id).enemyId].name;
            if (name == "普通敌0") name = "山贼";
            if (name == "普通敌1") name = "重甲兵";
            return State().enemyCount > 1 ? name + " " + to_string(id - kFirstEnemy + 1) : name;
        }
        if (id < State().playerCount) return core::kCharacters[Actor(id).characterId].name;
        return "战场";
    }

    void DrawSeat(const Seat& seat) {
        const auto& a = Actor(seat.id);
        const bool enemy = IsEnemy(seat.id);
        const bool aimed = CanAct() && selected_ && target_ == seat.id;
        const float x = seat.x;
        if (a.hp <= 0 && seat.sprite && !seat.sprite->isVisible()) return;
        if (aimed) {
            auto* mark = DrawNode::create();
            const Color4F line = enemy ? Color4F{1,0.43f,0.23f,1} : Color4F{0.45f,1,0.9f,1};
            for (float dx : {-1.f, 1.f}) {
                for (float dy : {-1.f, 1.f}) {
                    Vec2 corner{x + dx * 76, kGround + 99 + dy * 101};
                    mark->drawSegment(corner, corner - Vec2{23*dx,0}, 2, line);
                    mark->drawSegment(corner, corner - Vec2{0,23*dy}, 2, line);
                }
            }
            mark->drawTriangle({x-9,472},{x+9,472},{x,461},line);
            hud_->addChild(mark);
        }
        const auto tone = enemy ? Color4F(0.79f,0.19f,0.14f,1) : Color4F(0.06f,0.56f,0.48f,1);
        const float bar = seat.width-50;
        const float fill = bar*std::max<int>(0,a.hp)/a.maxHp;
        const auto origin = x-bar/2;
        auto* strip = DrawNode::create();
        hud_->addChild(strip);
        strip->drawSegment({origin,kBarY},{origin+bar,kBarY},11,ink);
        strip->drawSegment({origin,kBarY},{origin+bar,kBarY},9,bronze);
        strip->drawSegment({origin,kBarY},{origin+bar,kBarY},8,{0.18f,0.10f,0.12f,1});
        if (fill>0) {
            strip->drawSegment({origin,kBarY},{origin+fill,kBarY},7,tone);
            strip->drawSegment({origin,kBarY+4},{origin+fill,kBarY+4},1,{1,0.88f,0.62f,0.42f});
        }
        Diamond(*strip,{origin+bar+7,kBarY},6,amber);
        Diamond(*strip,{origin-5,kBarY},16,amber);
        Diamond(*strip,{origin-5,kBarY},14,{0.10f,0.19f,0.26f,1});
        Write(*hud_, to_string(a.shield), 14, {origin-5,kBarY}, jade);
        auto* hp = Write(*hud_, to_string(a.hp)+" / "+to_string(a.maxHp), 17, {x+4,kBarY});
        hp->enableOutline({26,11,16,255},1);
        const std::string title = (enemy || !session_ ? "" : (seat.id == Me() ? "我方 / " : "队友 / ")) + Name(seat.id);
        auto* caption = Write(*hud_, title, 17, {x,kBarY+24}, enemy ? red : ivory);
        caption->enableOutline({29,11,12,255},2);
        const float limit = seat.width - 12;
        if (caption->getContentSize().width > limit) caption->setScale(limit/caption->getContentSize().width);
        std::string info;
        if (enemy && a.hp > 0 && a.intent < core::kIntentCount) {
            const auto& intent = core::kIntents[a.intent];
            info = std::string("意图  ") + intent.name;
            if (intent.effectCount && intent.effects[0].pct == 0)
                info += " " + to_string(intent.effects[0].amount);
            if (a.intentTarget < State().playerCount && intent.target == TargetKind::SingleEnemy)
                info += "  >  " + Name(a.intentTarget);
        } else if (!enemy) {
            info = a.hasEndedTurn ? "已结束回合" :
                   seat.id == Me() && Pending() ? "等待主机" : "行动中  /  能量 " + to_string(a.energy);
        }
        for (const auto& status : a.status)
            if (status.layers > 0) info += "   " + Status(status.id) + to_string(status.layers);
        if (a.hp <= 0) info = "已倒下";

        auto* label = Write(*hud_, info, 15, {x,489}, aimed ? gold : enemy ? red : jade);
        float width = label->getContentSize().width;
        const float maxText = seat.width - 32;
        if (width > maxText) label->setScale(maxText / width);
        const auto badge = enemy ? ink : a.hp <= 0 ? Color4F{0.3f,0.09f,0.08f,1} :
                           a.hasEndedTurn ? ink : Color4F{0.04f,0.23f,0.22f,1};
        Plate(*hud_, {x,489}, std::min(maxText,width)+26, 29, badge, aimed ? amber : bronze)
            ->setLocalZOrder(-1);
    }

    std::string Summary(int i) const {
        const auto& card = Card(i);
        if (core::IsAttackCard(card)) {
            const auto f = World().CardFaceDamage(Me(), card.id);
            return "伤害 " + to_string(f.base) + (f.bonus ? "(+" + to_string(f.bonus) + ")" : "");
        }
        const auto& who = core::kCharacters[Player().characterId];
        return cardtext::BriefText(card, who);
    }

    struct CardPose {
        Vec2 center;
        float scale, rotation;
        int order;
        bool Contains(Vec2 p) const {
            const auto local = (p-center).rotate(Vec2::forAngle(CC_DEGREES_TO_RADIANS(rotation)));
            return std::abs(local.x) <= 59*scale && std::abs(local.y) <= 82*scale;
        }
    };

    CardPose Pose(int i) const {
        const int count = Player().handCount;
        const float offset = i - (count-1)*0.5f;
        const float u = offset / std::max(2.f,(count-1)*0.5f);
        const int hot = selected_.value_or(focus_);
        const bool active = CanAct() && hot >= 0 && hot < count;
        const int distance = active ? std::abs(hot-i) : count;
        const float step = std::min(85.f,406.f/std::max(1,count-1));
        const float gap = active && hot != i ? (i > hot ? 17.f : -17.f) : 0;
        const float lift = distance == 0 ? 8.f : distance == 1 ? 5.f : distance == 2 ? 3.f : 0.f;
        const float size = distance == 0 ? 0.82f : distance == 1 ? 0.73f :
                           distance == 2 ? 0.69f : 0.65f;
        return {{480+offset*step+gap, 71-6*u*u+lift}, size,
                distance == 0 ? 0.f : 12*u, active ? 60-distance : 20-int(std::abs(offset)*2)};
    }

    void DrawCard(int i) {
        const auto& card = Card(i);
        const bool chosen = selected_ == i && CanAct();
        const bool focused = CanAct() && focus_ == i && !selected_;
        const bool ready = CanAct() && card.cost <= Player().energy;
        auto* node = Node::create();
        const auto pose = Pose(i);
        node->setPosition(pose.center);
        hud_->addChild(node, pose.order);
        node->setRotation(pose.rotation);
        node->setScale(pose.scale);
        if (focused && lastFocus_ != i) {
            node->setPositionY(pose.center.y-4);
            node->setScale(0.74f);
            node->runAction(EaseSineOut::create(Spawn::create(MoveTo::create(0.11f,pose.center),
                ScaleTo::create(0.11f,pose.scale),nullptr)));
        }
        if (chosen || focused) {
            Plate(*node, {0,0}, 126, 175, ink, {1,0.73f,0.29f,0.52f}, 3);

            Plate(*node, {0,0}, 120, 169, ink, chosen ? amber : bronze, 2);
        }
        art::Place(*node, art::kCardFrame, {0,0}, {118,165});
        art::Panel(*node, {0,14}, {97,62}, {39,27,23,255});
        art::CardImage(*node,card,{0,14},{95,59});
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
            return "单体牌拖至目标松开    /    也可点选后确认";
        const auto& card = Card(i);
        const std::string name = std::string(card.name) + "    ";
        if (card.cost > Player().energy) return name + "能量不足";
        const ActorId id = selected_ ? target_ : FirstEnemy();
        const auto kind = TargetOf(card);
        // Single-ally cards (such as Heal) default to the local player even
        // before the card is selected. Passing kNoActor used to hide both the
        // real number and the "below half HP" explanation until after Enter.
        const auto supportTarget = kind == TargetKind::SingleAlly ? (selected_ ? target_ : Me()) : id;
        const auto support = World().PreviewSupport(Me(), card.id, supportTarget, kind == TargetKind::SingleAlly ? supportTarget : Me());
        const bool heals = cardtext::HasEffect(card, core::EffectVerb::Heal);
        const std::string allyAction = kind == TargetKind::SingleAlly && !selected_
            ? "点击选牌，再点自己或按 Enter" : "拖至友方松开或 Enter 确认";
        const auto d = World().PreviewDamage(Me(), card.id, id);
        if (d.valid) {
            const auto prefix = kind == TargetKind::SingleEnemy ?
                Name(id) + "  " : "全体敌人 / " + Name(id) + " 预览  ";
            std::string details = d.lethal ? "    可击败" : Extra(card);
            if (support.valid) details += "    " + SupportText(support);
            else if (heals && !d.lethal) details += "    生命未低于一半，治疗不生效";
            return name + prefix + "伤害 " + to_string(d.total) + "    破盾 " + to_string(d.shieldAbsorbed) +
                "    掉血 " + to_string(d.hpLost) + details +
                (selected_ ? "     |     拖至敌人松开 / A/D 切换 / Enter 确认" :
                 kind == TargetKind::SingleEnemy ? "     |     点击选牌" : "     |     点击打出");
        }
        if (support.valid) {
            return name + SupportText(support) +
                   "    " + (selected_ ? "拖至友方松开或 Enter 确认" :
                             kind == TargetKind::SingleAlly ? "点击选牌，再点自己或按 Enter" : "点击打出");
        }
        if (heals) {
            return name + "目标生命未低于一半，治疗不生效（仍会消耗能量）" +
                   "    " + allyAction;
        }
        return name + (selected_ ? "    拖至友方松开或 Enter 确认" :
                       kind == TargetKind::SingleAlly ? "    点击选牌，再点自己或按 Enter" : "    点击打出");
    }

    void Render() {
        hud_->removeAllChildren();
        const auto mode = session_ && session_->Chapter()
            ? "冒险 " + to_string(session_->Chapter()->node+1) + "/7"
            : session_ ? "局域网" : onFinish_ ? "单机冒险" : "单机练习";
        Write(*hud_, std::string(mode) + "  /  " + Name(Me()),
              17, {94,582}, gold);
        auto* emblem = DrawNode::create();
        Diamond(*emblem,{555,582},16,amber);
        Diamond(*emblem,{555,582},14,{0.32f,0.10f,0.09f,1});
        emblem->drawSegment({580,571},{629,571},1,bronze);
        hud_->addChild(emblem);
        Write(*hud_, to_string(State().round), 16, {555,582}, gold);
        Write(*hud_, "回  合", 16, {604,582});
        Button(*hud_, kExit, session_ ? "退出房间" : onLeave_ ? "返回地图" : "返回菜单", false, true, 11);
        Button(*hud_, kLog, "日志  L", false, true, 11);
        auto* icons = DrawNode::create();
        hud_->addChild(icons);
        const Vec2 book(748,581.5f), door(856,581.5f);
        for (float side : {-1.f,1.f}) {
            Vec2 page[] = {book,book+Vec2(side*9,2),book+Vec2(side*9,-5),book+Vec2(0,-7)};
            for (auto& point : page) point.y += 5;
            page[2].y -= 5;
            page[3].y -= 5;
            icons->drawPolygon(page,4,{0.48f,0.22f,0.09f,1},1,amber);
        }
        icons->drawRect(door-Vec2(8,8),door+Vec2(2,8),amber);
        icons->drawSegment(door-Vec2(4,0),door+Vec2(9,0),1,amber);
        icons->drawTriangle(door+Vec2(11,0),door+Vec2(5,5),door+Vec2(5,-5),amber);
        for (const auto& seat : seats_) DrawSeat(seat);
        if (time_ <= 0 && events_.empty()) {
            auto* hint = Write(*hud_, Hint(), 15, {480,kHintY}, selected_ ? gold : ivory);
            hint->enableOutline({25,12,16,255}, 2);
            if (selected_) {
                Plate(*hud_, {480,kHintY}, hint->getContentSize().width+24, 23, ink, bronze)
                    ->setLocalZOrder(-1);
            }
        }
        auto* orb = DrawNode::create();
        orb->drawSolidCircle({81,113}, 45, 0, 48, bronze);
        orb->drawSolidCircle({81,113}, 43, 0, 48, ink);
        orb->drawSolidCircle({81,113}, 39, 0, 48, {0.07f,0.27f,0.28f,1});
        for (int i=0;i<12;++i) {
            auto v=Vec2::forAngle(i*0.5235988f);
            Diamond(*orb,Vec2(81,113)+v*43,i%3?2.f:5.f,amber);
        }
        hud_->addChild(orb);
        Write(*hud_, "能 量", 14, {81,132}, jade);
        Write(*hud_, to_string(Player().energy), 37, {81,102});
        Button(*hud_, kDraw, "抽牌堆  " + to_string(Player().drawCount) + "   Q", false, true);
        Button(*hud_, kDiscard, "弃牌堆  " + to_string(Player().discardCount) + "   E", false, true);
        for (int i = 0; i < Player().handCount; ++i) DrawCard(i);
        lastFocus_ = focus_;
        Button(*hud_, kEnd, !CanAct() ? "等待中" : selected_ ? "取消选牌" : "结束回合",
               focus_ == Player().handCount || (CanAct() && !Player().energy), CanAct());
    }

    void OpenPanel(Panel panel) {
        StopDrag();
        panel_ = panel;
        page_ = 0;
        pileFocus_ = 0;
        RenderPanel();
    }

    void TurnPage(int delta) {
        if (panel_ != Panel::Draw && panel_ != Panel::Discard) return;
        const auto rows = PileRows(Player(), panel_ == Panel::Draw);
        const int pages = std::max(1, (static_cast<int>(rows.size()) + kPilePerPage - 1) / kPilePerPage);
        page_ = std::clamp(page_ + delta, 0, pages - 1);
        pileFocus_ = page_ * kPilePerPage;
        RenderPanel();
    }

    void MovePileFocus(int delta) {
        if (panel_ != Panel::Draw && panel_ != Panel::Discard) return;
        const auto rows = PileRows(Player(), panel_ == Panel::Draw);
        const int first = page_ * kPilePerPage;
        const int last = std::min(static_cast<int>(rows.size()), first + kPilePerPage) - 1;
        if (first > last) return;
        if (pileFocus_ < first || pileFocus_ > last) pileFocus_ = first;
        else pileFocus_ = std::clamp(pileFocus_ + delta, first, last);
        RenderPanel();
    }

    void RenderPanel() {
        overlay_->removeAllChildren();
        if (panel_ == Panel::None) return;
        auto& layer = *overlay_;
        layer.addChild(LayerColor::create({8, 6, 12, 185}, 960, 600));
        if (panel_ == Panel::Exit) {
            Plate(layer, {480,300}, 508, 236, ink, amber);
            Write(layer, "退出房间？", 27, {480,365}, gold);
            Write(layer, "退出会中止本轮并断开队友", 19, {480,304});
            Button(layer, kStay, "继续战斗  Esc", true, true);
            Button(layer, kQuit, "确认退出  Enter", false, true);
            return;
        }
        const bool draw = panel_ == Panel::Draw;
        const auto rows = PileRows(Player(), draw);
        const int pages = std::max(1, (static_cast<int>(rows.size()) + kPilePerPage - 1) / kPilePerPage);
        page_ = std::clamp(page_, 0, pages - 1);
        Plate(layer, {480,300}, 864, 500, ink, amber);
        Write(layer, draw ? "我的抽牌堆" : "我的弃牌堆", 24, {303,517}, gold);
        Button(layer, kClose, "关闭  Esc", false, true);
        Write(layer, "W / S 或点击选牌    A / D 翻页    同名牌合并", 14, {307,477}, jade);
        const int first = page_ * kPilePerPage;
        const int visible = std::min(kPilePerPage, std::max(0, static_cast<int>(rows.size()) - first));
        if (visible <= 0) {
            pileFocus_ = -1;
            Write(layer, "暂无卡牌", 21, {308,300});
        }
        if (pileFocus_ < first || pileFocus_ >= first + visible) pileFocus_ = visible > 0 ? first : -1;
        for (int i = 0; i < visible; ++i) {
            const int index = first + i;
            const auto& row = rows[index];
            const float y = kPileRowY - kPileRowStep * i;
            const bool focused = index == pileFocus_;
            const GLubyte backgroundAlpha = static_cast<GLubyte>(index % 2 == 0 ? 230 : 150);
            art::Panel(layer, {308,y}, {482,34},
                       focused ? Color4B{110,65,39,245} : Color4B{65,48,39,backgroundAlpha});
            Write(layer, to_string(row.cost) + " 费", 16, {130,y}, focused ? gold : ivory);
            Write(layer, row.attack ? "攻击" : "技能", 16, {211,y}, row.attack ? red : jade);
            Write(layer, row.name + " x " + to_string(row.copies), 18, {366,y}, focused ? gold : ivory);
        }
        Button(layer, kPrev, "上一页  A", false, page_ > 0);
        Button(layer, kNext, "下一页  D", false, page_ + 1 < pages);
        Write(layer, to_string(page_ + 1) + " / " + to_string(pages), 16, {308,139});

        Plate(layer, {722,302}, 322, 408, Color4F{0.12f,0.08f,0.09f,0.98f}, bronze);
        if (pileFocus_ >= 0 && pileFocus_ < static_cast<int>(rows.size())) {
            const auto& row = rows[pileFocus_];
            const auto& card = core::kCards[row.id];
            art::CardImage(layer, card, {612,452}, {62,62});
            Write(layer, card.name, 22, {755,461}, gold);
            Write(layer, to_string(card.cost) + " 费 / " + (row.attack ? "攻击" : "技能"), 15,
                  {755,430}, row.attack ? red : jade);
            auto* body = Label::createWithTTF(cardtext::CardDetail(card), kDisplay, 14);
            if (body) {
                body->setAnchorPoint({0,1});
                body->setPosition({582,401});
                body->setWidth(280);
                body->setAlignment(TextHAlignment::LEFT);
                body->setTextColor(Color4B(ivory));
                layer.addChild(body);
            }
            std::string note;
            if (cardtext::HasEffect(card, core::EffectVerb::Heal)) {
                const auto& who = core::kCharacters[Player().characterId];
                int amount = 0;
                for (std::uint8_t k = 0; k < card.effectCount; ++k)
                    if (card.effects[k].verb == core::EffectVerb::Heal)
                        amount += card.effects[k].amount + who.healBonus;
                if (Player().hp * 2 >= Player().maxHp)
                    note = row.attack ? "当前生命未低于一半\n治疗部分不生效（仍可造成伤害）"
                                      : "当前生命未低于一半\n治疗不生效（打出仍消耗能量）";
                else
                    note = "当前可回复 " +
                           to_string(std::min(amount, static_cast<int>(Player().maxHp - Player().hp))) +
                           " 点生命";
            } else if (Player().energy < card.cost) {
                note = "当前能量不足，暂时无法打出";
            }
            if (!note.empty()) {
                auto* warning = Label::createWithTTF(note, kDisplay, 15);
                if (warning) {
                    warning->setPosition({722,185});
                    warning->setTextColor(Color4B(gold));
                    warning->setAlignment(TextHAlignment::CENTER);
                    layer.addChild(warning);
                }
            }
        }
        Write(layer, "牌堆只读 / 不显示抽牌顶序", 13, {722,124}, jade);
    }

    void RequestExit() {
        if (session_) OpenPanel(Panel::Exit);
        else Leave();
    }

    void Cancel() {
        StopDrag();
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
        target_ = kind == TargetKind::SingleEnemy ? FirstEnemy() : Me();
        Render();
    }

    bool ValidTarget(ActorId id) const {
        return selected_ && (IsEnemy(id) || id < State().playerCount) && Actor(id).hp > 0 &&
               ((TargetOf(Card(*selected_)) == TargetKind::SingleEnemy) == IsEnemy(id));
    }

    void Confirm() {
        if (ValidTarget(target_)) {
            Submit({core::Verb::PlayCard, Me(), static_cast<std::uint8_t>(*selected_), target_});
        }
    }

    void ToggleLog() {
        StopDrag();
        log_->setVisible(!log_->isVisible());
    }

    void Point(Vec2 p, bool click) {
        if (closing_) return;
        if (panel_ != Panel::None) {
            if (!click) return;
            if (panel_ == Panel::Exit) {
                if (kQuit.containsPoint(p)) Leave("已退出房间");
                else if (kStay.containsPoint(p)) OpenPanel(Panel::None);
            } else if (kClose.containsPoint(p)) OpenPanel(Panel::None);
            else if (kPrev.containsPoint(p)) TurnPage(-1);
            else if (kNext.containsPoint(p)) TurnPage(1);
            else {
                const auto rows = PileRows(Player(), panel_ == Panel::Draw);
                const int first = page_ * kPilePerPage;
                for (int i = 0; i < kPilePerPage && first + i < static_cast<int>(rows.size()); ++i) {
                    const Rect rowHit{67, kPileRowY - kPileRowStep * i - 17, 482, 34};
                    if (rowHit.containsPoint(p)) {
                        pileFocus_ = first + i;
                        RenderPanel();
                        break;
                    }
                }
            }
            return;
        }
        if (log_->isVisible()) return;
        if (click) StopDrag();
        if (click && kDraw.containsPoint(p)) { OpenPanel(Panel::Draw); return; }
        if (click && kDiscard.containsPoint(p)) { OpenPanel(Panel::Discard); return; }
        if (click && kLog.containsPoint(p)) { ToggleLog(); return; }
        if (click && kExit.containsPoint(p)) { RequestExit(); return; }
        if (!CanAct()) return;
        if (dragOrigin_ && selected_ && (arrow_->isVisible() || p.distance(*dragOrigin_) >= 6.f))
            DrawAim(p);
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
        if (dragOrigin_) return;
        int next = -1;
        if (kEnd.containsPoint(p)) next = Player().handCount;
        int front = -1;
        for (int i=0; i<Player().handCount; ++i) {
            const auto pose = Pose(i);
            if (pose.order >= front && pose.Contains(p)) { next=i; front=pose.order; }
        }
        if (click && next == Player().handCount) {
            if (selected_) Cancel();
            else Submit({core::Verb::EndTurn, Me()});
        } else if (click && next >= 0) {
            if (selected_ != next) Choose(next);
            if (selected_ == next) dragOrigin_ = p;
        } else if (focus_ != next) {
            focus_ = next;
            message_.clear();
            Render();
        }
    }

    void Press(Key key) {
        if (closing_) return;
        if (panel_ == Panel::Exit) {
            if (key == Key::KEY_ENTER || key == Key::KEY_F) Leave("已退出房间");
            else if (key == Key::KEY_ESCAPE || key == Key::KEY_G) OpenPanel(Panel::None);
            return;
        }
        if (!log_->isVisible() && (key == Key::KEY_Q || key == Key::KEY_E)) {
            const auto next = key == Key::KEY_Q ? Panel::Draw : Panel::Discard;
            OpenPanel(panel_ == next ? Panel::None : next);
            return;
        }
        if (panel_ != Panel::None) {
            if (key == Key::KEY_ESCAPE || key == Key::KEY_G) OpenPanel(Panel::None);
            else if (key == Key::KEY_A || key == Key::KEY_LEFT_ARROW) TurnPage(-1);
            else if (key == Key::KEY_D || key == Key::KEY_RIGHT_ARROW) TurnPage(1);
            else if (key == Key::KEY_W || key == Key::KEY_UP_ARROW) MovePileFocus(-1);
            else if (key == Key::KEY_S || key == Key::KEY_DOWN_ARROW) MovePileFocus(1);
            return;
        }
        if (key == Key::KEY_L) { ToggleLog(); return; }
        if (log_->isVisible()) {
            if (key == Key::KEY_ESCAPE || key == Key::KEY_G) ToggleLog();
            if (key == Key::KEY_UP_ARROW) log_->Scroll(1);
            if (key == Key::KEY_DOWN_ARROW) log_->Scroll(-1);
            return;
        }
        if (key == Key::KEY_G || key == Key::KEY_ESCAPE) {
            if (selected_) Cancel();
            else RequestExit();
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
            const auto n = seats_.size();
            std::size_t pos = 0;
            while (pos < n && seats_[pos].id != target_) ++pos;
            for (std::size_t i = 1; i <= n; ++i) {
                const auto id = seats_[(pos + (prev ? n - i : i)) % n].id;
                if (ValidTarget(id)) { target_ = id; break; }
            }
        } else {
            const int n = Player().handCount + 1;
            focus_ = focus_ < 0 ? (prev ? n-1 : 0) : (focus_ + (prev ? n-1 : 1)) % n;
        }
        message_.clear();
        Render();
    }

    void Submit(core::Command cmd) {
        if (!CanAct()) return;
        StopDrag();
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
            if (panel_ != Panel::None) RenderPanel();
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
        case EventType::Heal: return who + "恢复 +" + to_string(e.amount);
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
            if (e.target < State().actorCount) {
                if (e.type == EventType::ShieldCleared) {
                    logShield_[e.target] = 0;
                } else if (e.type == EventType::ShieldChanged) {
                    const int next = static_cast<int>(logShield_[e.target]) + e.amount;
                    logShield_[e.target] = static_cast<std::int16_t>(
                        std::min(std::max(0, next), static_cast<int>(core::kMaxShield)));
                } else if (e.type == EventType::Damage) {
                    logShield_[e.target] = static_cast<std::int16_t>(
                        std::max(0, static_cast<int>(logShield_[e.target]) - e.shieldAbsorbed));
                }
            }
            auto line = EffectMessage(e);
            if (e.type == EventType::Damage && e.source != e.target)
                line = Name(e.source) + " > " + line;
            if (e.type == EventType::Damage && e.target < State().actorCount)
                line += "    余盾 " + to_string(logShield_[e.target]);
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
        art::CardImage(*tile,card,{0,2},{82,48});
        Write(*tile, card.name, 18, {0,-36}, gold);
        tile->setScale(0.6f);
        tile->runAction(Sequence::create(
            Spawn::create(MoveBy::create(0.16f,{0,68}),ScaleTo::create(0.16f,1),nullptr),
            ScaleTo::create(0.10f,0), RemoveSelf::create(), nullptr));
        time_ = 0.30f;
    }

    // Use the actual texture rectangle, including atlas offsets and mirrored enemies.
    void Fall(const Seat& seat) {
        auto* body = seat.sprite;
        if (!body || !body->isVisible()) return;
        const bool enemy = IsEnemy(seat.id);
        const float sign = enemy ? 1.f : -1.f;
        const auto frame = body->getTextureRect();
        const auto scale = body->getScale();
        const auto at = body->getPosition();
        const float w = frame.size.width/7, h = frame.size.height/10;
        body->stopAllActions();
        body->setVisible(false);
        seat.shadow->runAction(Sequence::create(ScaleTo::create(0.38f,0.01f),Hide::create(),nullptr));
        const auto glow = enemy ? Color3B(255,117,56) : Color3B(137,238,255);
        for (int row=0; row<10; ++row) for (int col=0; col<7; ++col) {
            const float x = col-3.f, y = 4.5f-row;
            auto* piece = Sprite::createWithTexture(body->getTexture(),
                {frame.origin.x+(body->isFlippedX()?6-col:col)*w,frame.origin.y+row*h,w,h});
            piece->setFlippedX(body->isFlippedX());
            piece->setScale(scale);
            piece->setColor(seat.tone);
            const Vec2 start = at+Vec2(x*w,y*h)*scale;
            piece->setPosition(start);
            addChild(piece);
            const int seed = (row*17+col*7+seat.id*3)%13;
            const float duration = 0.43f+0.011f*seed;
            const Vec2 drift(x*12+sign*(12+seed*2),enemy ? -45.f-seed*3 : 38.f+seed*5);
            piece->runAction(Sequence::create(DelayTime::create(0.018f*(enemy ? row : 9-row)),
                TintTo::create(0.07f,glow.r,glow.g,glow.b),
                Spawn::create(EaseSineOut::create(MoveBy::create(duration,drift)),
                    RotateBy::create(duration,(seed-6)*17.f),
                    ScaleTo::create(duration,0.01f),FadeOut::create(duration),nullptr),
                RemoveSelf::create(),nullptr));
        }
        for (int n=0; n<24; ++n) {
            auto* spark = DrawNode::create();
            Diamond(*spark,Vec2::ZERO,2.f+n%4,Color4F(Color4B(glow)));
            spark->setPosition(at+Vec2((n*29)%91-45.f,(n*41)%140-70.f));
            addChild(spark,3);
            const auto dir = Vec2::forAngle(n*2.4f);
            spark->runAction(Sequence::create(Spawn::create(
                EaseSineOut::create(MoveBy::create(0.68f,dir*(48.f+n*2)+Vec2(0,32))),
                RotateBy::create(0.68f,175),ScaleTo::create(0.68f,0),nullptr),
                RemoveSelf::create(),nullptr));
        }
        time_ = 0.84f;
    }

    void Animate(const core::Event& e) {
        time_ = 0.32f;
        if (e.type == EventType::CardMoved) { ShowPlay(e); return; }
        if (e.type == EventType::PhaseChanged) {
            auto* flash = DrawNode::create();
            for (float direction : {-1.f,1.f}) {
                flash->drawSegment({direction*24,0},{direction*88,0},1.5f,amber);
                Diamond(*flash,{direction*93,0},5,amber);
            }
            Diamond(*flash,{0,0},20,amber);
            Diamond(*flash,{0,0},16,{0.69f,0.12f,0.08f,1});
            flash->setPosition(480,475);
            flash->setScaleX(0.2f);
            addChild(flash,6);
            flash->runAction(Sequence::create(ScaleTo::create(0.14f,1),FadeOut::create(0.17f),
                                              RemoveSelf::create(),nullptr));
            message_ = "敌方行动";
            return;
        }
        if (e.target >= core::kMaxActors) return;
        if (e.type == EventType::ActorDowned) {
            for (const auto& seat : seats_) if (seat.id == e.target) Fall(seat);
            return;
        }
        const bool hit = e.type == EventType::Damage;
        std::string floating;
        if (hit) {
            floating = e.hpLost ? "-" + to_string(e.hpLost) : "0";
            time_ = 0.55f;
        } else {
            floating = "+" + to_string(e.amount);
        }
        message_.clear();
        for (const auto& seat : seats_) {
            if (seat.id == e.source && hit && e.source != e.target && seat.sprite) {
                const Vec2 step{IsEnemy(seat.id) ? -32.f : 32.f, 4};
                seat.sprite->runAction(Sequence::create(MoveBy::create(0.1f,step),
                    MoveBy::create(0.18f,-step), nullptr));
            }
            if (seat.id != e.target) continue;
            if (hit && seat.sprite) {
                seat.sprite->runAction(Sequence::create(TintTo::create(0.1f,255,92,70),
                    TintTo::create(0.2f,seat.tone.r,seat.tone.g,seat.tone.b),nullptr));
            }
            if (floating.empty()) continue;
            const bool wound = hit && e.hpLost;
            for (int n=0; n<11; ++n) {
                const auto dir = Vec2::forAngle(n*0.5712f);
                auto* spark = DrawNode::create();
                spark->drawSegment(dir*6,dir*(n%2 ? 16.f:25.f),1.8f,wound?amber:Color4F(0.5f,1,1,1));
                spark->setPosition(seat.x,340);
                addChild(spark,4);
                spark->runAction(Sequence::create(Spawn::create(MoveBy::create(0.22f,dir*48),
                    FadeOut::create(0.25f),nullptr),RemoveSelf::create(),nullptr));
            }
            auto* number = Write(*this, floating, 43, {seat.x+31,352}, wound ? red : jade);
            number->setLocalZOrder(5);
            number->setScale(0.65f);
            number->runAction(EaseBackOut::create(ScaleTo::create(0.19f,1)));
            number->enableOutline(Color4B::BLACK, 2);
            number->runAction(Sequence::create(MoveBy::create(0.35f,{0,42}),
                FadeOut::create(0.2f), RemoveSelf::create(), nullptr));
        }
    }

    void StopDrag() {
        dragOrigin_.reset();
        arrow_->clear();
        arrow_->setVisible(false);
    }

    void Release(Vec2 p) {
        if (!dragOrigin_) return;
        const bool moved = arrow_->isVisible() || p.distance(*dragOrigin_) >= 6.f;
        StopDrag();
        if (!moved || !selected_) return; // A short click still selects the card.
        if (CanAct() && panel_ == Panel::None && !log_->isVisible()) {
            for (const auto& seat : seats_) {
                if (seat.Bounds().containsPoint(p) && ValidTarget(seat.id)) {
                    target_ = seat.id;
                    Confirm();
                    return;
                }
            }
        }
        Cancel();
    }

    // Draw each half from its central crease to the curved outer edge.
    void CrimsonTip(Vec2 tip, Vec2 direction, float length, bool head) {
        const Vec2 axis = direction.getNormalized();
        const Vec2 side(-axis.y,axis.x);
        const Vec2 base = tip-axis*length;
        const Vec2 notch = base+axis*(length*(head ? 0.18f : 0.10f));
        const Vec2 ridge = base+axis*(length*0.49f);
        const Color4F edge{0.115f,0.035f,0.065f,1};
        const float stroke = head ? 1.6f : 1.1f;
        for (float sign : {-1.f,1.f}) {
            const Vec2 corner = base+side*(sign*length*(head ? 0.46f : 0.56f));
            const Vec2 control = (tip+corner)*0.5f +
                (axis+side*sign)*(length*(head ? 0.025f : 0.34f));
            const Color4F face = sign > 0 ? Color4F{0.59f,0.079f,0.16f,1}
                                          : Color4F{0.73f,0.12f,0.21f,1};
            arrow_->drawTriangle(ridge,corner,notch,{0.40f,0.052f,0.12f,1});
            arrow_->drawSegment(corner,notch,stroke,edge);
            Vec2 prev = tip;
            for (int i=1; i<=10; ++i) {
                const float t = i/10.f, u = 1-t;
                const auto p = tip*(u*u)+control*(2*t*u)+corner*(t*t);
                arrow_->drawTriangle(ridge,prev,p,face);
                arrow_->drawSegment(prev,p,stroke,edge);
                prev = p;
            }
            arrow_->drawTriangle(ridge,corner,(corner+tip)*0.5f,
                                 {0.96f,0.22f,0.31f,0.10f});
        }
        arrow_->drawTriangle(ridge+side*(length*0.032f),ridge-side*(length*0.032f),
                             tip-axis*stroke,{0.87f,0.19f,0.25f,0.62f});
    }

    void DrawAim(Vec2 tip) {
        arrow_->clear();
        arrow_->setVisible(true);
        const auto pose = Pose(*selected_);
        const Vec2 start = pose.center + Vec2(0,80*pose.scale);
        const float distance = tip.distance(start);
        if (distance < 5.f) return;
        const float rise = std::min(118.f,std::abs(tip.x-start.x)*0.34f);
        const Vec2 bend = (start+tip)*0.5f+Vec2(0,rise);
        const Vec2 first = start*0.78f+bend*0.22f+Vec2(0,rise);
        const Vec2 last = tip*0.25f+bend*0.75f+Vec2(0,rise*0.34f);
        const float head = std::min(67.f,distance*0.46f);
        // Space the feathers from the arrowhead backwards, independent of frame time.
        Vec2 prev = tip;
        float next = head*0.92f;
        for (int i=1; i<=128; ++i) {
            const float u = i/128.f, t = 1-u;
            const Vec2 p = start*(u*u*u)+first*(3*u*u*t)+last*(3*u*t*t)+tip*(t*t*t);
            const float step = prev.distance(p);
            const float size = 16.f+9.f*t;
            if (step >= next && p.distance(start)>size) {
                CrimsonTip(prev+(p-prev)*(next/step),prev-p,size,false);
                next += size+3.f;
            }
            next -= step;
            prev = p;
        }
        CrimsonTip(tip,tip-last,head,true);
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
        if (dragOrigin_ && (!selected_ || !CanAct())) StopDrag();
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
        if (session_ && session_->Chapter()) {
            auto* stage = CreateLanStageScene(std::move(session_));
            Director::getInstance()->replaceScene(stage ? stage : CreateMainMenu("无法打开联机阶段"));
            return;
        }
        auto* scene = Scene::create();
        scene->setName(session_ ? "联机结算" : "单机结算");
        const bool won = State().outcome == core::Outcome::Victory;
        art::Hall(*scene,won);
        art::Title(*scene,won ? "胜  利" : "战  败",won);
        art::Hero(*scene,Player().characterId,{155,kBarY},{236,316});
        Write(*scene, Name(Me()) + "    第 " + to_string(State().round) + " 回合    剩余生命 " +
              to_string(Player().hp), 18, {480,280});
        const auto hero = Player().characterId;
        auto* menu = Menu::create();
        menu->setPosition(Vec2::ZERO);
        scene->addChild(menu);
        auto make = [menu](const char* text, float x, const ccMenuCallback& cb) {
            auto* label = Label::createWithTTF(text, kDisplay, 20);
            auto* item = MenuItemLabel::create(label, cb);
            item->setPosition(x,208);
            menu->addChild(item);
        };
        make("主菜单", session_ ? 480.f : 559.f, [](Ref*) {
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
    DrawNode* arrow_ = nullptr;
    std::optional<Vec2> dragOrigin_;
    Node* overlay_ = nullptr;
    Panel panel_ = Panel::None;
    int page_ = 0;
    int pileFocus_ = -1;
    int lastFocus_ = -1;
    int focus_ = -1;
    std::optional<int> selected_;
    ActorId target_ = core::kNoActor;
    std::deque<core::Event> events_;
    std::string message_;
    std::array<std::int16_t, core::kMaxActors> logShield_{};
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

bool VerifyPreviewHints() {
    auto makeWorld = [](std::uint8_t hero, core::CardId card, std::int16_t hp) {
        core::BattleConfig config;
        config.playerCount = 1;
        config.enemyCount = 1;
        config.enemyIds[0] = 0;
        auto& player = config.players[0];
        player.characterId = hero;
        player.hp = hp;
        player.deckCount = 10;
        std::fill_n(player.deck, player.deckCount, card);
        return core::World::Create(config, 77);
    };
    auto hint = [](core::World world, bool select) {
        auto* view = new BattleView(std::move(world));
        if (!Open(view)) return std::string();
        return view->SmokeHint(select);
    };
    auto has = [](const std::string& text, const char* needle) {
        return text.find(needle) != std::string::npos;
    };
    const struct {
        std::uint8_t hero;
        core::CardId card;
        const char* support;
    } cases[] = {
        {0, 32, "护盾 +6"},  // 破阵斩
        {1, 33, "护盾 +4"},  // 寒星
        {3, 35, "护盾 +6"},  // 反攻
        {3, 27, "护盾 +3"},  // 盾击
    };
    for (const auto& c : cases) {
        const std::string text = hint(makeWorld(c.hero, c.card, 0), false);
        if (!has(text, "伤害 ") || !has(text, c.support)) return false;
    }
    const std::string selected = hint(makeWorld(0, 32, 0), true);
    if (!has(selected, "伤害 ") || !has(selected, "护盾 +6") || !has(selected, "切换")) return false;
    const std::string plain = hint(makeWorld(0, 0, 0), false);
    if (!has(plain, "伤害 ") || has(plain, "护盾 +") || has(plain, "回复 ")) return false;

    const std::string heal = hint(makeWorld(2, 34, 34), false);
    if (!has(heal, "伤害 ") || !has(heal, "回复 5")) return false;
    const std::string half = hint(makeWorld(2, 34, 35), false);
    if (!has(half, "伤害 ") || has(half, "回复") || !has(half, "治疗不生效")) return false;
    // 治愈是 SingleAlly。选中前也要提示“半血以下”门槛和真正的回复数，
    // 否则一张不能生效的牌只显示名字，玩家会误以为打了没反应。
    const std::string fullHeal = hint(makeWorld(2, 16, 70), false);
    if (!has(fullHeal, "治疗不生效") || has(fullHeal, "回复")) return false;
    const std::string lowHeal = hint(makeWorld(2, 16, 34), false);
    if (!has(lowHeal, "回复 8")) return false;

    core::World low = makeWorld(2, 34, 34);
    core::Snapshot snapshot = low.Save();
    snapshot.state.actors[core::kEnemyActorBase].hp = 6;
    snapshot.checksum = core::SnapshotChecksum(snapshot.state);
    core::World lethalWorld;
    if (!lethalWorld.Load(snapshot)) return false;
    const std::string lethal = hint(std::move(lethalWorld), false);
    if (!has(lethal, "可击败") || has(lethal, "回复") || has(lethal, "治疗不生效")) return false;

    core::World unpowered = makeWorld(0, 32, 0);
    snapshot = unpowered.Save();
    snapshot.state.actors[core::kPlayerActorBase].energy = 0;
    snapshot.checksum = core::SnapshotChecksum(snapshot.state);
    core::World emptyEnergy;
    if (!emptyEnergy.Load(snapshot)) return false;
    const std::string noEnergy = hint(std::move(emptyEnergy), false);
    if (!has(noEnergy, "能量耗尽") || has(noEnergy, "护盾 +")) return false;
    return true;
}

}  // namespace

bool DriveChapterBattle(cocos2d::Scene* scene, bool attack) {
    auto* battle = dynamic_cast<BattleView*>(scene);
    if (!battle) return false;
    battle->SmokeKey(attack);
    return true;
}

bool VerifyBattleControls() {
    for (unsigned id : {0u,1u,2u,3u,4u,5u,6u})
        if (!Sprite::create(ArenaFor(id))) return false;
    core::BattleConfig config;
    config.playerCount = 2;
    config.enemyCount = 3;
    // Use a low-cost single-target attack throughout, independent of shuffle order.
    core::CardId attack = 0;
    while (attack < core::kCardCount && (!core::IsAttackCard(core::kCards[attack]) ||
           TargetOf(core::kCards[attack]) != TargetKind::SingleEnemy || core::kCards[attack].cost > 1))
        ++attack;
    if (attack == core::kCardCount) return false;
    for (int i = 0; i < config.playerCount; ++i) {
        config.players[i].deckCount = 10;
        std::fill_n(config.players[i].deck, 10, attack);
    }
    auto* view = new BattleView(core::World::Create(config, 1));
    if (!Open(view)) return false;
    const bool ok = view->SmokeControls() && VerifyPreviewHints();
    CCLOG("battle-ui smoke: %s", ok ? "OK" : "failed");
    return ok;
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

Scene* CreateBattleView(std::unique_ptr<net::BattleSession> session, bool confirmExit) {
    return session ? Open(new BattleView(std::move(session),confirmExit)) : nullptr;
}

}  // namespace game
