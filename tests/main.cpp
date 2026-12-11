#include "TestRunner.h"

#include <iterator>

void Test_Damage_Placeholder();
void Test_Poison_Placeholder();
void Test_Deck_Placeholder();
void Test_Turn_Placeholder();
void Test_Snapshot_Placeholder();
void Test_Adventure_Placeholder();
void Test_Protocol_Header();
void Test_Protocol_Fragmentation();
void Test_Protocol_Coalescing();
void Test_Protocol_InvalidHeader();
void Test_Protocol_PayloadLimit();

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
        {"protocol.header", Test_Protocol_Header},
        {"protocol.fragmentation", Test_Protocol_Fragmentation},
        {"protocol.coalescing", Test_Protocol_Coalescing},
        {"protocol.invalid-header", Test_Protocol_InvalidHeader},
        {"protocol.payload-limit", Test_Protocol_PayloadLimit},
        {"content", Test_Content_Validate},
        {"content.count", Test_Content_Count},
        {"content.pool", Test_Content_Pool},
        {"content.phase", Test_Content_Phase},
    };
    return tests::RunTests(std::begin(cases), std::end(cases));
}
