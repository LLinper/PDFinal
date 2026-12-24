#pragma once

#include <array>
#include <optional>
#include "core/Core.h"

namespace net {

enum class Stage : std::uint8_t { Battle, Deal, Reward, Ready, Final };
enum class Pick : std::uint8_t { Pending, Chosen, Skipped };
enum class ChapterAction : std::uint8_t { Choose, Skip, Ready };
struct ChapterInput {
    std::uint8_t node = 0;
    ChapterAction action = ChapterAction::Choose;
    std::uint8_t index = 0;
};

struct Member {
    core::PlayerSetup setup;
    core::RewardChoice offer;
    Pick pick = Pick::Pending;
    bool ready = false;
};

struct ChapterState {
    std::uint8_t node = 0;  // C0..C6
    Stage stage = Stage::Battle;
    std::array<Member, 2> members{};
    core::Outcome outcome = core::Outcome::Ongoing;
    std::uint32_t rngState = 0;
    std::uint32_t rounds = 0;
};

inline constexpr std::uint32_t kLanChapterSeed = 20261213u;
core::BattleConfig MakeLanBattle();
// Shared by the host, snapshot validation and next-node preview.
std::optional<core::EncounterDef> ChapterEncounter(std::uint8_t node);

// Host only. Never deserialize this object or trust a player ID from the payload.
class LanChapter {
public:
    static std::optional<LanChapter> Start(const core::BattleConfig& initial, std::uint32_t seed);
    const ChapterState& State() const { return state_; }
    std::optional<core::BattleConfig> Battle() const;
    bool Complete(const core::BattleState& final);
    // Supply both offers atomically from the host's core reward provider.
    bool Deal(const std::array<core::RewardChoice, 2>& offers, std::uint32_t nextRng);
    bool Apply(core::ActorId sender, ChapterInput input);
    bool ApplyGuest(ChapterInput input, std::uint32_t serial);

private:
    LanChapter() = default;
    void Prepare();
    void Advance();
    ChapterState state_;
    std::uint32_t nextGuestSerial_ = 1;
};

// Host only. Commit both offers and the resulting RNG state together.
bool DealChapterRewards(LanChapter& room);

}  // namespace net
