#include "core/Core.h"

#include <iterator>

namespace core {

// Each table has one storage entry so its array has a legal nonzero size.
// Only indices below the corresponding count represent real content.
constexpr CardDef kCards[] = {{}};
constexpr RelicDef kRelics[] = {{}};
constexpr CharacterDef kCharacters[] = {{0, 0}};
constexpr IntentDef kIntents[] = {{}};
constexpr EnemyDef kEnemies[] = {{0, 0}};

constexpr std::uint16_t kCardCount = 0;
constexpr std::uint16_t kRelicCount = 0;
constexpr std::uint8_t kCharacterCount = 0;
constexpr std::uint16_t kIntentCount = 0;
constexpr std::uint16_t kEnemyCount = 0;

static_assert(kCardCount <= kMaxCardDefs && kCardCount <= std::size(kCards));
static_assert(kRelicCount <= kMaxRelicDefs && kRelicCount <= std::size(kRelics));
static_assert(kCharacterCount <= kMaxCharacterDefs && kCharacterCount <= std::size(kCharacters));
static_assert(kIntentCount <= kMaxIntentDefs && kIntentCount <= std::size(kIntents));
static_assert(kEnemyCount <= kMaxEnemyDefs && kEnemyCount <= std::size(kEnemies));

const char* ValidateContent() {
    // TODO: Validate actual content once the tables are populated.
    return "Content tables are placeholders.";
}

}  // namespace core
