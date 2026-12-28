// Drive the WLED and worker loops independently without opening sockets.
#include "wled.h"
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)
#define private public
#include "Xiaozhi_MCP.h"
#undef private
#include "Xiaozhi_MCP.cpp"

static unsigned starts, closes, exits, deletes, disconnects;
static void (*worker)(void*);
static void* argument;
static constexpr int pdTRUE = 1, pdPASS = 1;
struct Clock { uint32_t second() { return 1; } } toki;
using QueueHandle_t = int*;
static QueueHandle_t xQueueCreate(size_t, size_t) { return new int; }
static void vQueueDelete(QueueHandle_t queue) { delete queue; ++deletes; }
static int xQueueReceive(QueueHandle_t, void*, int) { return 0; }
static unsigned uxQueueSpacesAvailable(QueueHandle_t) { return 4; }
static void vTaskDelete(void*) { ++exits; }
// Delay scheduling until the main loop has requested shutdown.
static int xTaskCreate(void (*run)(void*), const char*, int, void* state, int, void*) {
  worker = run;
  argument = state;
  ++starts;
  return pdPASS;
}
#include "production_transport.h"
bool WebSocketMCP::sendMessage(const String&) { abort(); }

// Verify deferred and immediate cleanup, including rapid reconfiguration.
int main() {
  Xiaozhi_MCP module;
  module.isEnabled = true;
  module.mcpEndpoint = "ws://example.invalid/";
  module.setup();
  CHECK(module.isSetupDone && starts == 1);
  auto* state = mcpClient._transport;
  mcpClient.connected = true;
  mcpClient.connectionCallback = [](bool online) { CHECK(!online); ++disconnects; };
  module.isEnabled = false;
  module.loop();
  module.loop();
  CHECK(!module.isSetupDone && !mcpClient._transport && mcpClient._retiring == state);
  CHECK(state->stop && !state->finished && !deletes && disconnects == 1);
  worker(argument);
  CHECK(closes == 1 && exits == 1 && !deletes);
  module.loop();
  module.loop();
  CHECK(!mcpClient._retiring && deletes == 2 && starts == 1 && disconnects == 1);

  module.isEnabled = true;
  module.setup();
  module.isEnabled = false;
  module.loop();
  module.isEnabled = true;
  module.setup();
  CHECK(module.isSetupDone && starts == 2 && !mcpClient._transport->started);
  module.isEnabled = false;
  module.loop();
  CHECK(deletes == 4 && mcpClient._retiring && !mcpClient._transport);
  worker(argument);
  module.loop();
  CHECK(!mcpClient._retiring && deletes == 6 && starts == 2 && exits == 2);
  puts("PASS MCP disable, worker exit, queue release and pending replacement cancellation");
}
