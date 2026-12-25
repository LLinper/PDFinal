#include "CharacterSelectScene.h"

#include <charconv>
#include <string>
#include <vector>

#include "ChapterFlow.h"
#include "DemoArt.h"
#include "Scenes.h"
#include "core/Core.h"

namespace game {
namespace {
using namespace cocos2d;
using Key = EventKeyboard::KeyCode;

const Rect kSeed{368, 137, 224, 46};
const Rect kBack{48, 58, 185, 48};
const Rect kStart{727, 58, 185, 48};
const Color4B kGold{179, 131, 66, 255};

Vec2 Center(const Rect& r) {
    return {r.getMidX(), r.getMidY()};
}

Rect Card(int index) {
    return {48.f + 220.f * index, 230, 204, 280};
}

std::string Ability(const core::CharacterDef& c) {
    if (c.bonusPhys) return "物理伤害 +" + std::to_string(c.bonusPhys);
    if (c.bonusMagic) return "魔法伤害 +" + std::to_string(c.bonusMagic);
    if (c.healBonus) return "治疗量 +" + std::to_string(c.healBonus);
    return "回合开始获得 " + std::to_string(c.turnStartShield) + " 点护盾";
}

bool ParseSeed(const std::string& text, std::uint32_t& seed) {
    if (text.size() > 10) return false;
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, seed);
    return result.ec == std::errc{} && result.ptr == end;
}

class CharacterSelect final : public Scene {
public:
    CREATE_FUNC(CharacterSelect);

    bool init() override {
        if (!Scene::init() || core::kCharacterCount != 4) return false;
        setName("选择角色");
        art::Backdrop(*this, art::kMenu);
        art::Panel(*this, {480, 300}, {960, 600}, {16, 9, 16, 95});
        art::Panel(*this, {480, 563}, {960, 74}, art::kPanel);
        art::Panel(*this, {480, 526}, {960, 2}, kGold);
        Text("选择角色", {480, 564}, 32, art::kFocus);
        for (int i = 0; i < core::kCharacterCount; ++i) AddCard(i);

        art::Panel(*this, {480, 106}, {960, 212}, {23, 16, 20, 243});
        art::Panel(*this, {480, 212}, {960, 2}, kGold);
        Text("冒险种子", {303, 160}, 21);
        Text("Tab 编辑", {651, 160}, 16);
        art::Panel(*this, Center(kSeed), kSeed.size, kGold);
        art::Panel(*this, Center(kSeed), {220, 42}, {18, 12, 15, 255});
        value_ = Text("", Center(kSeed), 23);
        art::Panel(*this, Center(kBack), kBack.size, {71, 49, 43, 255});
        art::Panel(*this, Center(kStart), kStart.size, {135, 78, 35, 255});
        Text("返回主菜单  G", Center(kBack), 20);
        Text("开始冒险  F", Center(kStart), 21);
        notice_ = Text("", {480, 82}, 17, art::kFocus);
        hint_ = Text("", {480, 27}, 16);
        if (!labelsReady_) return false;
        Refresh();

        auto* keyboard = EventListenerKeyboard::create();
        keyboard->onKeyPressed = [this](Key key, Event*) { Press(key); };
        auto* mouse = EventListenerMouse::create();
        mouse->onMouseDown = [this](EventMouse* e) {
            if (e->getMouseButton() == EventMouse::MouseButton::BUTTON_LEFT)
                Click({e->getCursorX(), e->getCursorY()});
        };
        auto* events = getEventDispatcher();
        events->addEventListenerWithSceneGraphPriority(keyboard, this);
        events->addEventListenerWithSceneGraphPriority(mouse, this);
        return true;
    }

private:
    Label* Text(const std::string& text, Vec2 pos, float size,
                Color3B color = art::kText) {
        auto* label = Label::createWithTTF(text, art::kDisplayFont, size);
        if (!label) {
            labelsReady_ = false;
            return nullptr;
        }
        label->setPosition(pos);
        label->setColor(color);
        addChild(label);
        return label;
    }

    void AddCard(int i) {
        const auto& c = core::kCharacters[i];
        const auto box = Card(i);
        const float x = box.getMidX();
        auto* frame = Node::create();
        addChild(frame);
        frames_.push_back(frame);
        art::Panel(*frame, Center(box), box.size, kGold);
        art::Panel(*this, Center(box), {198, 274}, {31, 21, 23, 247});
        art::Hero(*this,c.id,{x,441},{116,118});
        Text(c.name, {x, 362}, 25, art::kFocus);
        art::Panel(*this, {x, 344}, {146, 1}, kGold);
        Text("生命  " + std::to_string(c.maxHp), {x, 326}, 17);
        Text("物攻 " + std::to_string(c.atkPhys) + "    魔攻 " +
             std::to_string(c.atkMagic), {x, 302}, 16);
        Text(Ability(c), {x, 278}, 15, art::kFocus);
        selected_.push_back(Text("已选择", {x, 249}, 15));
    }

    void Refresh(const std::string& message = "") {
        for (int i = 0; i < core::kCharacterCount; ++i) {
            frames_[i]->setVisible(i == index_);
            selected_[i]->setVisible(i == index_);
        }
        value_->setString(editing_ ? draft_ + "|" : std::to_string(seed_));
        value_->setColor(editing_ ? art::kFocus : art::kText);
        notice_->setString(message);
        hint_->setString(editing_ ? "主键盘 0 - 9    Backspace 删除    Enter 保存    Esc 取消编辑"
                                  : "W / A 上一个      S / D 下一个      F / Enter 确认      G / Esc 返回");
    }

    void BeginEdit() {
        if (editing_) return;
        editing_ = true;
        draft_ = std::to_string(seed_);
        replace_ = true;
        Refresh("直接输入可替换原种子");
    }

    // Keep the message tied to the current text, even when shortcut keys arrive.
    bool ValidateDraft(std::uint32_t& parsed) {
        if (draft_.empty()) {
            Refresh("种子不能为空");
        } else if (draft_.size() > 10) {
            Refresh("种子最多 10 位");
        } else if (!ParseSeed(draft_, parsed)) {
            Refresh("种子须在 0 到 4294967295 之间");
        } else {
            return true;
        }
        return false;
    }

    bool Save() {
        std::uint32_t parsed{};
        if (!ValidateDraft(parsed)) return false;
        seed_ = parsed;
        editing_ = false;
        Refresh();
        return true;
    }

    void Leave(bool start) {
        if (leaving_) return;
        if (start && editing_ && !Save()) return;
        leaving_ = true;
        auto* next = start ? CreateChapter(core::kCharacters[index_].id, seed_)
                           : CreateMainMenu();
        if (next) {
            Director::getInstance()->replaceScene(next);
        } else {
            leaving_ = false;
            Refresh(start ? "章节暂时无法启动，请稍后重试" : "主菜单暂时无法打开");
        }
    }

    void Click(Vec2 p) {
        if (leaving_) return;
        if (kBack.containsPoint(p)) return Leave(false);
        if (kStart.containsPoint(p)) return Leave(true);
        if (kSeed.containsPoint(p)) return BeginEdit();
        if (editing_ && !Save()) return;
        for (int i = 0; i < core::kCharacterCount; ++i) {
            if (Card(i).containsPoint(p)) {
                index_ = i;
                Refresh();
                return;
            }
        }
    }

    void Press(Key key) {
        if (leaving_) return;
        if (editing_) {
            if (key == Key::KEY_ESCAPE) {
                editing_ = false;
                return Refresh();
            }
            if (key == Key::KEY_ENTER || key == Key::KEY_TAB) {
                Save();
                return;
            }
            if (key == Key::KEY_BACKSPACE) {
                replace_ = false;
                if (!draft_.empty()) draft_.pop_back();
            } else if (key >= Key::KEY_0 && key <= Key::KEY_9) {
                if (replace_) draft_.clear();
                replace_ = false;
                // Keep an eleventh digit so overflow cannot silently start a run.
                if (draft_.size() < 11)
                    draft_ += static_cast<char>('0' + static_cast<int>(key) -
                                               static_cast<int>(Key::KEY_0));
            } else {
                return;
            }
            std::uint32_t parsed{};
            if (ValidateDraft(parsed)) Refresh();
            return;
        }
        if (key == Key::KEY_TAB) return BeginEdit();
        if (key == Key::KEY_G || key == Key::KEY_ESCAPE) return Leave(false);
        if (key == Key::KEY_F || key == Key::KEY_ENTER) return Leave(true);
        const bool prev = key == Key::KEY_W || key == Key::KEY_A;
        if (!prev && key != Key::KEY_S && key != Key::KEY_D) return;
        const int count = core::kCharacterCount;
        index_ = (index_ + (prev ? count - 1 : 1)) % count;
        Refresh();
    }

    int index_ = 0;
    bool labelsReady_ = true;
    bool editing_ = false;
    bool replace_ = false;
    bool leaving_ = false;
    std::uint32_t seed_ = 1;
    std::string draft_;
    std::vector<Node*> frames_;
    std::vector<Label*> selected_;
    Label* value_ = nullptr;
    Label* notice_ = nullptr;
    Label* hint_ = nullptr;
};
}  // namespace

cocos2d::Scene* CreateCharacterSelect() {
    return CharacterSelect::create();
}

}  // namespace game
