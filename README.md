# STM32 + ESP32 温湿度远程监测系统（DHT11 + FreeRTOS）

## 项目简介
STM32 通过单总线读取 DHT11 温湿度，OLED 本地显示，同时经 UART 发给 ESP32；ESP32 基于 FreeRTOS 搭建 WebServer(80)，手机浏览器访问其 IP 即可实时查看数据，支持一键清空。

## 系统架构
DHT11 --1-Wire--> STM32(裸机) --UART(115200)--> ESP32(FreeRTOS) --WiFi/HTTP--> 手机浏览器
                      |
                   OLED(本地显示)
采集层 --> 预处理层 --> 网关层 --> 展示层

## 硬件接线
| 信号 | STM32 引脚 | 对端 | 备注 |
|------|-----------|------|------|
| DHT11 DATA | PA6 | DHT11 DATA | 需 4.7kΩ 上拉到 3.3V |
| I2C SCL/SDA | PB6 / PB7 | OLED SCL/SDA | 0.96寸 OLED |
| UART1 TX | PA9 | ESP32 GPIO16 (RX2) | 交叉接 |
| UART1 RX | PA10 | ESP32 GPIO17 (TX2) | 交叉接 |
| GND | GND | ESP32 GND | 必须共地 |

## 串口通信协议
波特率：115200，ESP32 侧使用 Serial2 (UART2, RX16/TX17)。
帧格式：`$T,24.0,49.0*CS\n`
- `$` 帧头 / `T` 类型 / 逗号分隔 / `24.0` 温度(℃) / `49.0` 湿度(%RH) / `*CS` 校验 / `\n` 帧尾
接收端用状态机解析，防止粘包错位。

## 开发环境
- **STM32**：Keil MDK + 标准外设库（裸机轮询，无需 RTOS）
- **ESP32**：Arduino-ESP32 + 内置 FreeRTOS（WiFi.h + WebServer.h）
- **网页**：HTML 内联于固件（F()宏分段拼接），meta refresh 2s 轮询

## ESP32 FreeRTOS 任务架构
| 任务 | 绑定核心 | 功能 | 通信/同步 |
|------|---------|------|-----------|
| TaskUART | Core 0 | 串口接收字符，送入队列 | Queue（字符级） |
| TaskLog | Core 1 | 从队列取字符，拼接日志缓冲区 | Mutex（保护logBuf） |
| loop() | Core 1 | WebServer 处理 HTTP 请求 | WiFi 10秒掉线检测重连 |
- 日志缓冲区上限截断（防内存溢出），掉线自动重连验证通过（日志：[WiFi] Reconn -> OK）。

## 手机端编译避坑记录（重点）
- **问题**：ArduinoDroid 复制含长字符串/多行 HTML 代码，插入隐形换行，报 `missing terminating " character`。
- **解决**：HTML 改用 `F()` 宏分段拼接，彻底消除长引号字符串；去掉中文日志避免 UTF-8 截断。手机端直编直烧通过。

## 快速使用
1. STM32：Keil 打开工程，确认 PA6=DHT11、PA9/PA10=USART1(115200)，编译烧录。
2. ESP32：Arduino 打开 .ino，修改 `SSID/PASS`（建议手机热点设 WPA2 密码），烧录。
3. 串口监视器（115200）查看 IP（如 192.168.50.230）。
4. 手机连同一 WiFi，浏览器打开 `http://<IP>`，每 2 秒刷新，显示 `temp/humi`。

## 遇到的问题与解决
| 问题 | 原因 | 解决 |
|------|------|------|
| DHT11 读回 0 | 单总线时序敏感，失败率高 | 超时判断+失败重试，失败不打印脏数据 |
| 湿度漂移/跳变 | 上电未稳定，采样过快 | 上电延时≥1s，采样周期≥2s（DHT11最高1Hz） |
| 网页日志粘包错位 | 仅以\n切分，丢字节则错位 | 加帧头`$`与校验`*CS`，状态机解析 |
| ESP32连不上热点 | 开放热点认证协商失败 | 设WPA2密码，代码传密码，加断线重连 |
| 手机端编译引号错误 | 编辑器复制破坏字符串 | F()宏分段，无长字符串 |

## 后续可扩展方向
- [ ] DHT11 → SHT30/AHT20（I2C，精度更高）
- [ ] 温湿度阈值报警（蜂鸣器/LED）
- [ ] MQTT 上传云平台（阿里云/EMQX）
- [ ] WebSocket 实时推送（替代 meta refresh）
- [ ] STM32 端引入 FreeRTOS 多任务
- [ ] SD 卡本地存储 / 立创EDA绘PCB

## 
![STM32 + ESP32 温湿度监测页面](screenshot.jpg)
