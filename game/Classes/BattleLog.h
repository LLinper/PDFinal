#pragma once

#include <deque>
#include <string>

#include <cocos2d.h>

namespace game {

class BattleLog final : public cocos2d::Node {
public:
    CREATE_FUNC(BattleLog);
    bool init() override;
    void Append(std::string line);
    void Scroll(int lines);

private:
    void Refresh();
    std::deque<std::string> lines_;
    std::size_t offset_ = 0;
    cocos2d::Label* body_ = nullptr;
};

}  // namespace game
