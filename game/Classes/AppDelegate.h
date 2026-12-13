#pragma once

#include <platform/CCApplication.h>

class AppDelegate final : public cocos2d::Application {
public:
    explicit AppDelegate(bool verifyScenes) : verifyScenes_(verifyScenes) {}

    bool applicationDidFinishLaunching() override;
    void applicationDidEnterBackground() override;
    void applicationWillEnterForeground() override;
    bool Completed() const { return !verifyScenes_ || scenesVerified_; }

private:
    bool verifyScenes_;
    bool scenesVerified_ = false;
};
