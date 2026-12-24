#include "TestRunner.h"
#include "TestHelpers.h"

#include <charconv>
#include <cstdio>
#include <cstring>
#include <string>

#include "LanSession.h"

namespace {

using namespace core;
using namespace net;

World CreateWorld() {
    return World::Create(tests::MakeConfig(2, 2), 12345);
}

void PrintState(const World& world) {
    const auto snapshot = world.Save();
    std::printf("round=%u checksum=%08x\n", static_cast<unsigned>(world.State().round),
                static_cast<unsigned>(snapshot.checksum));
}

bool LanSucceeded(LanError error, const char* action) {
    if (error == LanError::None) {
        return true;
    }
    std::fprintf(stderr, "%s failed (LanError %d)\n", action, static_cast<int>(error));
    return false;
}

int RunHost(std::uint16_t port) {
    LanPeer peer;
    if (!LanSucceeded(peer.Listen(port, true), "listen")) {
        return 1;
    }
    std::printf("listening=%u\n", static_cast<unsigned>(peer.LocalPort()));
    std::fflush(stdout);
    auto world = CreateWorld();
    if (!LanSucceeded(StartHost(peer, world), "host handshake")) {
        return 1;
    }
    PrintState(world);

    HostRequests requests(1);
    for (int i = 0; i < 4; ++i) {
        const auto deadline = LanClock::now() + kHandshakeTimeout;
        Message message;
        if (!LanSucceeded(peer.Receive(message, deadline), "receive request")) {
            return 1;
        }
        const auto* request = std::get_if<Request>(&message);
        const auto response = request ? requests.Handle(world, *request) : std::nullopt;
        if (!response || !LanSucceeded(peer.Send(*response, deadline), "send response")) {
            return 1;
        }
    }
    if (!world.State().actors[1].hasEndedTurn || world.State().actors[0].hasEndedTurn) {
        return 1;
    }
    PrintState(world);
    return 0;
}

std::optional<Response> Exchange(LanPeer& peer, const Request& request) {
    const auto deadline = LanClock::now() + kHandshakeTimeout;
    Message message;
    if (!LanSucceeded(peer.Send(request, deadline), "send request") ||
        !LanSucceeded(peer.Receive(message, deadline), "receive response")) {
        return std::nullopt;
    }
    if (const auto* response = std::get_if<Response>(&message)) {
        return *response;
    }
    return std::nullopt;
}

int RunGuest(const char* address, std::uint16_t port) {
    LanPeer peer;
    ActorId actor = kNoActor;
    std::uint32_t version = 0;
    World world;
    if (!LanSucceeded(JoinHost(peer, address, port, actor, version, world), "guest handshake")
        || actor != 1 || version != 0) {
        return 1;
    }
    PrintState(world);

    GuestRequests requests(actor, version);
    auto first = requests.MakeRequest(world, Command{Verb::EndTurn});
    if (!first || first->command.round != world.State().round) {
        return 1;
    }
    first->command.actor = 0;  // Verify that the host uses the actor assigned at handshake.
    const auto accepted = Exchange(peer, *first);
    if (!accepted || accepted->stateVersion != 1 ||
        requests.Apply(world, *accepted) != ResponseAction::Applied) {
        return 1;
    }
    const auto duplicate = Exchange(peer, *first);
    if (!duplicate || duplicate->stateVersion != 1 ||
        requests.Apply(world, *duplicate) != ResponseAction::Ignored) {
        return 1;
    }
    const auto originalFrame = EncodeMessage(0, *accepted);
    const auto duplicateFrame = EncodeMessage(0, *duplicate);
    if (!originalFrame || !duplicateFrame || originalFrame->payload != duplicateFrame->payload) {
        return 1;
    }
    const auto second = requests.MakeRequest(world, Command{Verb::EndTurn});
    const auto rejected = second ? Exchange(peer, *second) : std::nullopt;
    if (!rejected || rejected->code != StepCode::NotYourTurn || rejected->stateVersion != 1) {
        return 1;
    }
    const auto stale = Exchange(peer, *first);
    if (!stale || stale->code != StepCode::StaleRequest || stale->stateVersion != 1 ||
        requests.Apply(world, *stale) != ResponseAction::Ignored ||
        !world.State().actors[1].hasEndedTurn || world.State().actors[0].hasEndedTurn) {
        return 1;
    }
    PrintState(world);
    return 0;
}

bool ParsePort(const char* value, std::uint16_t& port) {
    const auto* end = value + std::strlen(value);
    const auto result = std::from_chars(value, end, port);
    return result.ec == std::errc{} && result.ptr == end;
}

}  // namespace

void Test_Protocol_SessionRequests() {
    auto host = CreateWorld();
    CHECK(host.IsValid());
    HostRequests requests(1);
    Command endTurn{Verb::EndTurn};
    endTurn.round = host.State().round;

    CHECK(!requests.Handle(host, Request{2, endTurn}));
    CHECK(!requests.Handle(host, Request{1, Command{Verb::EndTurn}}));
    CHECK(host.Step(Command{Verb::EndTurn, 0}).code == StepCode::Ok);
    const auto accepted = requests.Handle(host, Request{1, endTurn});
    CHECK(accepted && accepted->update && accepted->stateVersion == 1);
    const auto checksum = host.Save().checksum;
    CHECK(host.State().round != endTurn.round);
    const auto staleRound = requests.Handle(host, Request{2, endTurn});
    CHECK(staleRound && staleRound->code == StepCode::StaleRequest && !staleRound->update);
    CHECK(host.Save().checksum == checksum);
}

int RunLanChapter(bool hosting, const char* address, std::uint16_t port, int dropStage);
int RunLanBattle(bool hosting, const char* address, std::uint16_t port, bool disconnect);

int RunLanSmoke(int argc, char** argv) {
    std::uint16_t port = 0;
    if (std::strcmp(argv[1], "--lan-host") == 0 && argc == 3 && ParsePort(argv[2], port)) {
        return RunHost(port);
    }
    if (std::strcmp(argv[1], "--lan-guest") == 0 && argc == 4 && ParsePort(argv[3], port) && port) {
        return RunGuest(argv[2], port);
    }
    for (const auto* mode : {"--lan-chapter","--lan-reward-drop","--lan-ready-drop","--lan-chapter-loss"}) {
        const int dropStage = std::strcmp(mode,"--lan-chapter-loss") == 0 ? -2 :
            std::strcmp(mode,"--lan-chapter") == 0 ? -1 :
            static_cast<int>(std::strcmp(mode,"--lan-ready-drop") == 0 ? Stage::Ready : Stage::Reward);
        if (argc == 3 && std::string(mode)+"-host" == argv[1] && ParsePort(argv[2],port))
            return RunLanChapter(true,nullptr,port,dropStage);
        if (argc == 4 && std::string(mode)+"-guest" == argv[1] && ParsePort(argv[3],port) && port)
            return RunLanChapter(false,argv[2],port,dropStage);
    }
    const bool drop = std::strncmp(argv[1], "--lan-drop-", 11) == 0;
    if (argc == 3 && ParsePort(argv[2], port) &&
        (std::strcmp(argv[1], "--lan-battle-host") == 0 || std::strcmp(argv[1], "--lan-drop-host") == 0)) {
        return RunLanBattle(true, nullptr, port, drop);
    }
    if (argc == 4 && ParsePort(argv[3], port) && port &&
        (std::strcmp(argv[1], "--lan-battle-guest") == 0 || std::strcmp(argv[1], "--lan-drop-guest") == 0)) {
        return RunLanBattle(false, argv[2], port, drop);
    }
    std::fprintf(stderr, "Usage: tests.exe --lan-host <port|0> or --lan-guest <IPv4> <port>\n");
    return 2;
}
