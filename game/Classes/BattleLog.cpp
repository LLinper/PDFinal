#include "BattleLog.h"

#include <algorithm>
#include <utility>

namespace game {
namespace {
using namespace cocos2d;
constexpr auto kFont = "fonts/zw-ZCOOLXiaoWei-Regular.ttf";
constexpr std::size_t kRows = 10;
constexpr std::size_t kHistory = 80;
}

bool BattleLog::init() {
    if (!Node::init()) return false;
    const auto size = Director::getInstance()->getVisibleSize();
    const auto origin = Director::getInstance()->getVisibleOrigin();
    const auto center = origin + Vec2{size.width / 2, size.height / 2};
    auto* shade = LayerColor::create({10, 12, 18, 220}, size.width, size.height);
    shade->setPosition(origin);
    addChild(shade);
    auto* panel = LayerColor::create({31, 37, 48, 255}, 620, 426);
    panel->setPosition(center - Vec2{310, 213});
    addChild(panel);
    auto* title = Label::createWithTTF("战斗日志", kFont, 25);
    title->setPosition(center + Vec2{0, 177});
    addChild(title);
    body_ = Label::createWithTTF("还没有战斗记录", kFont, 18);
    body_->setAnchorPoint({0, 1});
    body_->setPosition(center + Vec2{-278, 130});
    addChild(body_);
    auto* guide = Label::createWithTTF("上下键浏览    /    L 或 Esc 关闭", kFont, 16);
    guide->setPosition(center - Vec2{0, 184});
    addChild(guide);
    return true;
}

void BattleLog::Append(std::string line) {
    lines_.push_back(std::move(line));
    if (lines_.size() > kHistory) lines_.pop_front();
    if (offset_ != 0) ++offset_;
    Scroll(0);
}

void BattleLog::Scroll(int lines) {
    const auto maxOffset = lines_.size() > kRows ? lines_.size() - kRows : 0;
    offset_ = static_cast<std::size_t>(std::clamp(static_cast<int>(offset_) + lines, 0,
                                                   static_cast<int>(maxOffset)));
    Refresh();
}

void BattleLog::Refresh() {
    const auto end = lines_.size() - offset_;
    const auto start = end > kRows ? end - kRows : 0;
    std::string text;
    for (auto i = start; i < end; ++i) {
        if (!text.empty()) text += '\n';
        text += lines_[i];
    }
    body_->setString(text.empty() ? "还没有战斗记录" : text);
}

}  // namespace game
