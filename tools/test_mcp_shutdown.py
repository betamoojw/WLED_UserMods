#!/usr/bin/env python3
"""Exercise production MCP shutdown with a manually scheduled FreeRTOS worker."""
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

from test_usermod_security import between


def main():
    root = Path(__file__).resolve().parents[1]
    module = root / "usermods/Xiaozhi_MCP"
    tests = root / "test/usermod_security"
    compiler = [part.strip('"') for part in shlex.split(os.environ.get("CXX", "c++"), posix=os.name != "nt")]
    protocol = (module / "WebSocketMCP.cpp").read_text(encoding="utf-8")
    declarations = (root / "wled00/fcn_declare.h").read_text(encoding="utf-8")
    with tempfile.TemporaryDirectory(prefix="wled-mcp-") as directory:
        temp = Path(directory)
        getter = "template<typename DestType>\nbool getJsonValue"
        (temp / "production_get_json_value.h").write_text(
            getter + between(declarations, getter, "template<typename DestType, typename DefaultType>"), encoding="utf-8")
        # Keep the worker entry point, reference counting, queues and main loop intact.
        transport = "struct WebSocketMCP::Transport {"
        clear = "  static void clearQueue("
        start = "  bool start() {"
        loop = "void WebSocketMCP::loop() {"
        (temp / "production_transport.h").write_text(
            transport + between(protocol, transport, "  esp_transport_handle_t socket") +
            clear + between(protocol, clear, "  bool parseEndpoint(") +
            '\n#include "mcp_fake_io.inc"\n' +
            start + between(protocol, start, "bool WebSocketMCP::sendMessage(") +
            loop + protocol.split(loop, 1)[1], encoding="utf-8")
        exe = temp / ("shutdown.exe" if os.name == "nt" else "shutdown")
        subprocess.run(compiler + ["-std=c++17", "-O1", "-I", str(tests / "stubs"), "-I", str(tests),
                                   "-I", str(module), "-I", str(temp), str(tests / "mcp_shutdown.cpp"),
                                   "-o", str(exe)], check=True, cwd=root)
        subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    main()
