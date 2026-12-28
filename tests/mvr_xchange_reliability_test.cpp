#include "xchange/mvr_xchange_mdns_cache.h"
#include "xchange/mvr_xchange_network_interfaces.h"
#include "xchange/mvr_xchange_publication_policy.h"
#include "xchange/mvr_xchange_tcp_client.h"
#include <cassert>

#include "xchange/mvr_xchange_transport.h"
#include <thread>
#ifdef _WIN32
#include <winsock2.h>
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#endif

namespace {
// Respond with hand-authored single-part frames independently of the publisher.
void TestIndependentPeer() {
  using namespace mvr::xchange;
  OwnedSocket listener(static_cast<Socket>(socket(AF_INET, SOCK_STREAM, 0)));
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  assert(bind(listener.Get(), reinterpret_cast<sockaddr *>(&address), sizeof(address)) == 0);
  assert(listen(listener.Get(), 2) == 0);
#ifdef _WIN32
  int length = sizeof(address);
#else
  socklen_t length = sizeof(address);
#endif
  assert(getsockname(listener.Get(), reinterpret_cast<sockaddr *>(&address), &length) == 0);
  MvrXchangeRemoteStation peer;
  peer.ipAddress = "127.0.0.1";
  peer.stationUuid = "11111111-2222-3333-4444-555555555555";
  peer.incomingJoined = true;
  peer.port = ntohs(address.sin_port);
  MvrXchangeCommit file;
  file.fileUuid = "22222222-2222-3333-4444-555555555555";
  file.stationUuid = "33333333-2222-3333-4444-555555555555";
  file.declaredFileSize = 3;
  file.declaredFileSizeSpecified = true;
  peer.commits.push_back(file);
  std::thread responder([&] {
    for (int step = 0; step < 5; ++step) {
      assert(WaitForListener(listener.Get(), Milliseconds{5000}));
      OwnedSocket fd(static_cast<Socket>(accept(listener.Get(), nullptr, nullptr)));
      assert(ConfigureSocket(fd.Get()));
      std::string error;
      auto request = ReceiveFramedMessage(fd.Get(), false, IncomingPayloadBudget(), {}, error);
      assert(request);
      const auto bytes = request->payload.Bytes();
      const std::string text(bytes.begin(), bytes.end());
      assert(text.find(step < 2 ? "MVR_COMMIT" : "MVR_REQUEST") != text.npos);
      if (step >= 2) assert(text.find(peer.stationUuid) != text.npos);
      if (step == 4) continue;
      const std::string body = step == 0 ? R"({"Type":"MVR_COMMIT_RET","OK":true,"Message":""})" :
          step == 1 ? R"({"Type":"MVR_COMMIT_RET","OK":false,"Message":"refused"})" :
          step == 2 ? R"({"Type":"MVR_REQUEST_RET","OK":false,"Message":"missing"})" : "xx";
      std::string packet(28, '\0');
      packet[1] = 11;
      packet[2] = static_cast<char>(225);
      packet[3] = static_cast<char>(186);
      packet[7] = packet[15] = 1;
      packet[19] = step == 3 ? 1 : 0;
      packet[27] = static_cast<char>(body.size());
      packet += body;
      const int size = static_cast<int>(packet.size());
      assert(send(fd.Get(), packet.data(), size, 0) == size);
    }
  });
  MvrXchangeTcpClient client;
  client.SetSourceAddress("127.0.0.1");
  std::string events;
  const auto log = [&](const std::string &message) { events += message; };
  assert(client.SendCommit(peer, file, log));
  assert(!client.SendCommit(peer, file, log));
  for (int i = 0; i < 3; ++i)
    assert(!client.RequestCommit(peer, file.fileUuid, peer.stationUuid, log));
  responder.join();
  for (const auto *expected : {"refused", "missing", "FileSize mismatch", "orderly EOF", "local=127.0.0.1:"})
    assert(events.find(expected) != events.npos);
}
} // namespace

void TestXchangeReliability() {
  TestIndependentPeer();
  using namespace mvr::xchange;
  const MvrXchangeNetworkInterface down{"old", "A", "192.0.2.1", false, false};
  const MvrXchangeNetworkInterface loop{"lo", "Local", "127.0.0.1", true, true};
  const MvrXchangeNetworkInterface one{"a", "LAN", "192.0.2.2", false, true};
  const MvrXchangeNetworkInterface two{"b", "LAN", "192.0.2.3", false, true};
  assert(ChooseInterface({down, loop, two, one}, "").id == one.id);
  assert(ChooseInterface({one, two}, two.ipv4Address).id == two.id);
  assert(!ChooseInterface({one, down}, down.id).isUp);
  assert(ChooseInterface({down, loop}, "").isLoopback);

  MdnsRecordCache cache;
  const std::string group = "Default._mvrxchange._tcp.local.";
  const std::string name = "Desk." + group;
  const std::string uuid = "11111111-2222-3333-4444-555555555555";
  const std::string other = "22222222-2222-3333-4444-555555555555";
  cache.Apply({DnsRecordType::Ptr, group, name, {}, {}, 0, 60, 1, 1000});
  assert(cache.Missing(group, 1000).size() == 2);
  cache.Apply({DnsRecordType::Txt, name, {}, {}, {{"stationuuid", uuid}}, 0, 60, 1, 1000});
  cache.Apply({DnsRecordType::Srv, name, "old.local.", {}, {}, 41000, 60, 1, 1000});
  auto questions = cache.Missing(group, 1000);
  assert(questions.size() == 1 && questions.front().second == 1);
  cache.Apply({DnsRecordType::A, "old.local.", {}, loop.ipv4Address, {}, 0, 60, 1, 1000});
  assert(cache.Missing(group, 1000).empty());

  MvrXchangeStationRegistry peers;
  peers.SetLocalIdentity(other, name, loop.ipv4Address, 41001);
  MvrXchangeRemoteStation join;
  join.stationUuid = uuid;
  join.ipAddress = loop.ipv4Address;
  join.provider = "grandMA3";
  assert(peers.UpsertIncomingJoin(join));
  PublicationSession pending(peers);
  const auto &recipient = pending.CommitDestinations().at(0);
  assert(ResolveOutgoingEndpoint(recipient).compatibilityPort);
  peers.ReconcileDiscovered(cache.Resolve(group, 1000));
  auto current = peers.CurrentMember(recipient);
  assert(current && current->discovered && current->port == 41000);
  assert(!peers.ShouldInitiateOutgoingJoin(*current));
  cache.Apply({DnsRecordType::Srv, name, "new.local.", {}, {}, 42000, 60, 1, 1100});
  cache.Apply({DnsRecordType::A, "new.local.", {}, one.ipv4Address, {}, 0, 60, 1, 1100});
  cache.Apply({DnsRecordType::Srv, name, "old.local.", {}, {}, 41000, 0, 1, 1200});
  peers.ReconcileDiscovered(cache.Resolve(group, 2300));
  current = peers.CurrentMember(recipient);
  assert(current && current->port == 42000 && current->ipAddress == one.ipv4Address);
  assert(!ResolveOutgoingEndpoint(*current).compatibilityPort);
  assert(peers.MarkLeft(uuid));
  assert(!peers.CurrentMember(recipient));
  assert(peers.UpsertIncomingJoin(join));
  assert(!pending.ShouldSendCommit(peers, uuid));
  assert(peers.List().at(0).observedIp == loop.ipv4Address);
  assert(peers.List().at(0).ipAddress == one.ipv4Address);
  assert(cache.Resolve(group, 70000).empty());
}
