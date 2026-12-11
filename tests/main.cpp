#include "TestRunner.h"

#include <iterator>

void Test_Damage_Placeholder();
void Test_Poison_Placeholder();
void Test_Deck_Placeholder();
void Test_Turn_Placeholder();
void Test_Snapshot_Placeholder();
void Test_Adventure_Placeholder();
void Test_Protocol_Placeholder();

void Test_Content_Validate();
void Test_Content_Count();
void Test_Content_Pool();
void Test_Content_Phase();

int main() {
    const tests::TestCase cases[] = {
        {"damage", Test_Damage_Placeholder},
        {"poison", Test_Poison_Placeholder},
        {"deck", Test_Deck_Placeholder},
        {"turn", Test_Turn_Placeholder},
        {"snapshot", Test_Snapshot_Placeholder},
        {"adventure", Test_Adventure_Placeholder},
        {"protocol", Test_Protocol_Placeholder},
        {"content", Test_Content_Validate},
        {"content.count", Test_Content_Count},
        {"content.pool", Test_Content_Pool},
        {"content.phase", Test_Content_Phase},
    };
    return tests::RunTests(std::begin(cases), std::end(cases));
}
