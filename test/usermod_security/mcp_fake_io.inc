// Synthetic endpoint only. Shutdown must happen before the first network call.
bool parseEndpoint(const char*) { return true; }
bool connect() { abort(); }
bool sendFrame(unsigned, const char*, size_t) { abort(); }
bool receiveFrame(String&, uint8_t&, bool&, uint8_t&) { abort(); }
void close() { ++closes; }
