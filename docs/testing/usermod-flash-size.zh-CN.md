# 三模块 ESP32 固件体积对照

基线为 `UserModsDev` 的 [efe6ae72](https://github.com/betamoojw/WLED_UserMods/commit/efe6ae72a3f51b81601ea84355e0449e33bdbfe4)。在相同路径先编译基线，再加入本次 KNX 优化和测试重编。两轮都使用[三模块配置](../../platformio_override_knx_ip_xiaozhi_mcp.ini)中的普通和调试目标，每轮先执行 `npm ci` 和 `npm run build`。硬件目标为 ESP32 Dev Module，平台 Espressif32 2026.5.50，Xtensa GCC 15.2.0。没有修改分区、编译参数、功能开关或用户私有配置。

## 测量结果

PlatformIO 按 1,572,864 字节的应用分区计量。实际文件包含镜像头、校验和及对齐等额外开销，下载和升级时应另看文件大小。

| 目标 | Flash 用量 | Flash 余量 | 实际 BIN 大小 | BIN 与分区之差 | 静态 RAM |
|---|---:|---:|---:|---:|---:|
| 普通版基线 | 1,519,371 (96.6%) | 53,493 | 1,519,904 | 52,960 | 87,112 |
| 优化普通版 | 1,508,427 (95.9%) | 64,437 | 1,508,960 | 63,904 | 87,112 |
| 调试版基线 | 1,561,975 (99.3%) | 10,889 | 1,562,512 | 10,352 | 87,288 |
| 优化调试版 | 1,550,867 (98.6%) | 21,997 | 1,551,408 | 21,456 | 87,280 |

普通版节省 10,944 字节，调试版节省 11,108 字节。调试版按 BIN 计算尚余 21,456 字节，后续增加大块资源或新依赖时仍需复查。RAM 是链接报告的静态用量，无法据此推算运行中的可用堆和最大连续内存。

## 99.3% 的成因

普通版本身已使用 96.6% 的应用分区。启用完整调试后增加 42,604 字节，占去普通版剩余空间的约 80%。ELF 分段对比显示，`.flash.rodata` 增加 23,728 字节，`.flash.text` 增加 18,872 字节，`.iram0.text` 增加 4 字节。标题中的 99.3% 指应用分区占用，整片 Flash 为 4 MB。

按可打印、以零结尾、带模块前缀的新增 ASCII 字符串估算，KNX 有 163 条共 8,875 字节，许可证有 24 条共 1,118 字节，MCP 有 31 条共 1,375 字节。该统计只覆盖部分字符串，不能直接等同于整个模块大小。27 个可识别的网页资源共 121,423 字节，四份固件逐项哈希一致。ELF 中的 DWARF 调试符号供电脑端调试使用，未占用上述应用分区。移除符号无助于解决这一项空间问题。

## 改动与兼容性

- [组地址配置](../../usermods/KNX_IP/usermod_knx_ip.cpp)将 34 个输入和 21 个输出字段整理成两张只读表。保留配置名、顺序、原有有效性检查、界面哈希、48 个即时缓存和 7 个初始化时更新的缓存。逐字段比对前后值及实时缓存，避免重新配置时建立两份地址快照。保留原有 LED 能力判断和状态发布路径。
- [单字节写入](../../usermods/KNX_IP/knx_color_control.cpp)共用[回调注册代码](../../usermods/KNX_IP/knx_control_helpers.h)。亮度缩放和多字节写入直接捕获回调，减少嵌套的 `std::function`。保留 DPT、收发方向、长度检查、双色温和复合颜色处理。相对亮度的详细调试输出保留，并在读取空指针前拒绝异常载荷。
- `License_Mgnt` 和 `Xiaozhi_MCP` 源码未改动。链接检查及 ELF 的三个 setup 符号均存在。原调试固件中 225 条具有三模块前缀的消息在新固件中均可找到。四个生产文件中提取的 161 处直接调试和警告格式与原版一致。这些属于静态核对，未在设备上采集串口日志。

调试版 `.flash.text` 减少 11,988 字节，`.flash.rodata` 增加 880 字节，与两张组地址表合计大小一致。普通版代码减少 11,152 字节，只读数据净增加 208 字节。下表是调试版 ELF 中三个主要函数的符号长度，链接器内联的影响会分布到其他符号，不能重复累加。

| KNX 方法 | 优化前 | 优化后 | 减少 |
|---|---:|---:|---:|
| readFromConfig | 6,152 | 1,317 | 4,835 |
| addToConfig | 2,529 | 632 | 1,897 |
| setup | 6,095 | 4,524 | 1,571 |
| 合计 | 14,776 | 6,473 | 8,303 |

## 本地验证

- 旧版和优化版使用同一套[组地址用例](../../test/knx_control/ga_test.cpp)，各 407 项通过。[测试入口](../../tools/knx-ga-test.js)直接引用生产读写代码。基线复测时保留原哈希函数的提取起点，加入实际配置写入函数。两套配置名载入相同 55 个地址和分段偏移时，界面哈希与旧固件一致，均为 665698635。测试还覆盖部分更新、清空、缓存映射及注册重建。
- [KNX 控制及联动](../../tools/test_knx_control.py)通过 843 项控制、173 项 WLED/MCP 联动、20 项数字总线输出及断网恢复检查。穷举 16,777,216 种 RGB 输入，浮点往返最大通道误差为 0，KNX 字节 HSV 量化后为 3。
- [安全检查](../../tools/test_usermod_security.py)在普通、调试、仅模块调试模式分别通过 161、163、161 项，均使用合成数据。[MCP 停用与资源释放测试](../../tools/test_mcp_shutdown.py)通过。
- `npm test`通过 18 项，0 失败、0 跳过，包含组地址测试，未重复计数。额外的 GCC 编译检查通过。
- 构建日志中的第三方 esp_dmx 字符串长度警告在基线也存在。此次未改动该依赖。

## 直接在工作区复编

当前工作区的本机配置保留原状，另外运行 `npm ci`、`npm run build` 与三目标编译。标准 `esp32dev` 成功，Flash 1,330,671 字节。三模块普通版和调试版也都成功，Flash、静态 RAM 与文件大小分别和上表对应的优化结果一致。标准环境与定制环境的功能组合不同，两者的差值不能直接归因于某一模块。

## 复核方法

在独立的干净检出目录中用 PowerShell 运行以下命令。使用 Python 3.12、仓库指定的 Node.js、已安装项目依赖的 PlatformIO 和支持 C++17 的主机编译器。主机编译器不在默认路径时设置 `CXX`。确认组地址测试实际运行且没有跳过。

```powershell
if (Test-Path -LiteralPath platformio_override.ini) { throw 'Use a clean checkout to preserve local overrides.' }
Copy-Item -LiteralPath platformio_override_knx_ip_xiaozhi_mcp.ini -Destination platformio_override.ini
npm ci
npm run build
python tools/test_knx_control.py
python tools/test_usermod_security.py
python tools/test_mcp_shutdown.py
npm test
pio run -e custom_esp32dev_knx_ip_xiaozhi_mcp -e custom_esp32dev_knx_ip_xiaozhi_mcp_debug
```

对照两版时记录 PlatformIO 的 Flash 和 RAM 结果，并读取各目标 `.pio/build/<environment>/firmware.bin` 的文件长度。用 `readelf -SW` 检查同一目录下的 `firmware.elf` 分段，用 `readelf -sW --demangle` 比对函数符号及三个模块的 `setup()`。不同主机或工具链的绝对字节数可能略有差异。也可在 [WLED CI](../../.github/workflows/wled-ci.yml) 选择 `UserModsDev` 和 `both`，运行回归测试、两个目标的编译和模块链接检查。

## 实机验收建议

1. 备份设备配置，分别用普通和调试固件验证旧配置载入、保存、重启。检查组地址、分段偏移、独立分段控制和 ETS 反馈。勿在对外分享的日志中附带凭据。
2. 检查 RGBW 白光保留、亮度与颜色相对调节、两个 STOP 编码，以及 Wi-Fi 断开后恢复和状态补发。
3. 检查有效许可证下的正常控制，用专用测试配置检查到期提示。验证小智 MCP 连接、查询、多分段改色、停用和重新启用。
4. 调试版确认串口有三个模块的诊断输出且无端点令牌和许可证密钥。检查持续运行的可用堆、看门狗及 OTA 升级。此次未烧录、实机联调或执行 OTA。
