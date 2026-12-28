// Exercise the ESP32 retry path and real multicast startup without opening sockets.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>

#define ARDUINO_ARCH_ESP32
#define KNX_UDP_LOG(...)
#define KNX_LOG(...)
#define KNX_UM_DEBUGF(...)

using IPAddress = uint32_t;
static uint32_t clockMs = UINT32_MAX - 500;
static uint32_t millis() { return clockMs; }
static void yield() {}
enum { WL_CONNECTED = 1 };
struct KnxNetworkInterface {
  static inline bool connected = true;
  static inline bool ethernet = false;
  static inline IPAddress ip = 1;
  static IPAddress localIP() { return ip; }
  static bool isConnected() { return connected; }
  static bool isEthernet() { return ethernet; }
  static int status() { return connected ? WL_CONNECTED : 0; }
} WLEDNetwork, WiFi;

struct in_addr { uint32_t s_addr; };
struct sockaddr {};
struct sockaddr_in { int sin_family, sin_port; in_addr sin_addr; };
struct ip_mreq { in_addr imr_multiaddr, imr_interface; };
enum { AF_INET = 1, SOCK_DGRAM, IPPROTO_UDP, SOL_SOCKET, SO_REUSEADDR, IPPROTO_IP,
       IP_ADD_MEMBERSHIP, IP_MULTICAST_TTL, IP_MULTICAST_LOOP, IP_MULTICAST_IF,
       IP_DROP_MEMBERSHIP, F_SETFL, O_NONBLOCK, INADDR_ANY, KNX_IP_UDP_PORT };
static unsigned opened, closed, joins, drops;
static int failingOption;
static int socket(int, int, int) { return int(++opened); }
static int bind(int, sockaddr*, size_t) { return 0; }
static int fcntl(int, int, int) { return failingOption == O_NONBLOCK ? -1 : 0; }
static void close(int fd) { assert(fd == int(opened) && opened > closed); ++closed; }
static unsigned inet_addr(const char*) { return 0x0C1700E0; }
static void inet_aton(const char* text, in_addr* addr) { addr->s_addr = inet_addr(text); }
static unsigned htonl(unsigned value) { return value; }
static unsigned htons(unsigned value) { return value; }

// Record the interface chosen by production code and inject individual lwIP errors.
static int setsockopt(int, int, int option, const void* value, size_t) {
  if (option == IP_ADD_MEMBERSHIP) {
    ++joins;
    assert(static_cast<const ip_mreq*>(value)->imr_interface.s_addr == WLEDNetwork.ip);
  }
  if (option == IP_DROP_MEMBERSHIP) ++drops;
  if (option == IP_MULTICAST_IF) assert(static_cast<const in_addr*>(value)->s_addr == WLEDNetwork.ip);
  return option == failingOption ? -1 : 0;
}

struct KnxIpCore {
  bool _running = false;
  int _sock = -1;
  unsigned _rxErrors = 0;
  in_addr _lastIfAddr{};
  sockaddr_in _mcastAddr{};
  bool running() const { return _running; }
  uint32_t multicastInterface() const { return _lastIfAddr.s_addr; }
  bool begin();
  void end();
  bool rejoinMulticast();
} KNX;

struct KnxIpUsermod {
  bool enabled = true, _gaPlanValid = true, _knxStartAttempted = false, _waitingForWifi = false;
  uint32_t _lastKnxStartAttempt = 0, _wifiConnectedAt = 0;
  unsigned refreshes = 0;
  void requestStateRefresh() { ++refreshes; }
  void retryKnxStart();
} mod;

#include "network_production.inc"

// Advance only the simulated clock, including across millis() wrap.
static void tick(uint32_t elapsed) {
  clockMs += elapsed;
  mod.retryKnxStart();
}

// Exercise initial join failure, recovery, address changes and teardown.
int main() {
  failingOption = IP_ADD_MEMBERSHIP;
  tick(0);
  tick(99);
  assert(!opened);
  tick(1);
  assert(!KNX.running() && opened == 1 && closed == 1 && !mod.refreshes);
  tick(999);
  assert(opened == 1);
  failingOption = IP_MULTICAST_IF;
  tick(1);
  assert(!KNX.running() && closed == 2 && !KNX.multicastInterface());
  failingOption = 0;
  tick(1000);
  tick(1000);
  assert(KNX.running() && joins == 3 && mod.refreshes == 1);

  WLEDNetwork.connected = false; // DHCP address remains cached while link is down.
  tick(1);
  tick(1000);
  assert(!KNX.running() && opened == closed);
  WLEDNetwork.connected = true;
  tick(1);
  tick(100);
  assert(KNX.running() && joins == 4 && mod.refreshes == 2);
  WLEDNetwork.ip = 2;
  tick(1);
  tick(1);
  assert(KNX.multicastInterface() == 2 && joins == 5 && drops == 1 && mod.refreshes == 3);
  WLEDNetwork.ip = 3;
  failingOption = IP_ADD_MEMBERSHIP;
  tick(1);
  tick(1); // First loop with the failed socket closed starts the Wi-Fi grace period.
  tick(998);
  assert(!KNX.running() && joins == 6 && closed == opened && mod.refreshes == 3);
  failingOption = 0;
  tick(1);
  assert(KNX.running() && joins == 7 && mod.refreshes == 4);
  WLEDNetwork.ip = 0;
  tick(1);
  WLEDNetwork.ip = UINT32_MAX;
  tick(1000);
  assert(!KNX.running() && opened == closed && joins == 7);
  WLEDNetwork.ethernet = true;
  WLEDNetwork.ip = 4;
  tick(1);
  assert(KNX.running() && joins == 8 && mod.refreshes == 5);
  assert(KNX.rejoinMulticast() && joins == 9 && drops == 3);
  KNX.end();
  failingOption = O_NONBLOCK;
  tick(1);
  assert(!KNX.running() && mod.refreshes == 5);
  assert(opened == closed);
  std::puts("KNX network recovery: PASS");
}
