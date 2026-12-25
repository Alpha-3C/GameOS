# GameOS

在单核 ARM 开发板上，从异常向量表开始实现一个可抢占的内核。它能运行 GBA 打砖块游戏，同时用独立线程向虚拟声卡输送音乐。按住 **R** 可以让球回到漏接前，松开后重新接球，音乐继续向前播放。

**C · ARMv7-A 汇编 · QEMU · mGBA · Python**

[观看 2 分 13 秒连续演示](demo.mp4) · [测试记录](tests/results.md) · [性能实验](evidence/performance.md) · [内核源码](src/)

| Javreak-Out 第一关 | 加压时的性能面板 | 系统暂停菜单 |
|---|---|---|
| ![第一关](evidence/live-play.png) | ![线程占用与音频水位](evidence/live-stats.png) | ![暂停菜单](evidence/live-menu.png) |

## 一颗 CPU 如何同时跑游戏和音乐

QEMU 模拟 vexpress-a9，加载静态链接的 `LIVE.elf`。内核、驱动和应用共享 128 MiB 物理内存。Linux 负责构建与运行虚拟机。游戏指令和原生画面由链接到内核中的 mGBA 核心处理。

```text
SP804 定时器 → GIC → IRQ 保存现场 → 调度器选线程 → 恢复所选线程的栈
                         │
                         ├─ 游戏线程   PL050 键盘 → mGBA → 2× 缩放与 HUD → PL111 换页
                         ├─ 生产线程   GPAK 中的 PCM → 填充空闲块 → 就绪通道
                         ├─ 播放线程   取得块编号 → PL041 FIFO → 归还空闲块
                         └─ 压力线程   按需开启忙循环，观察抢占与唤醒延迟
```

| 模块 | 设计与源码入口 |
|---|---|
| 启动与异常 | [start.S](src/start.S) 设置各模式栈和向量表，清零 BSS。[irq.c](src/irq.c) 以约 1 ms 的周期触发调度。 |
| 内存管理 | [memory.c](src/memory.c) 用位图管理 4 KiB 物理页，内核堆实行首次适配、分割和合并。[runtime.c](src/runtime.c) 将模拟器的 newlib 堆与内核堆分开。 |
| 抢占与同步 | [thread.c](src/thread.c) 复用 IRQ 返回路径切换线程，支持轮转、固定优先和水位反馈。[sync.c](src/sync.c) 用 CAS、短临界区和 FIFO 等待队列实现信号量、互斥锁与有界通道。 |
| 音频 | [music.c](src/music.c) 在两个通道间传递 8 个块的编号，每块 512 个采样。播放线程取到剩 2 块时唤醒生产者，补至 6 块后生产者休眠。 |
| 资源与画面 | [fs.c](src/fs.c) 校验只读资源包。[gba.c](src/gba.c) 读取按键并逐帧模拟。[lcd.c](src/lcd.c) 完成后台绘制再换页，[pace.c](src/pace.c) 按截止时间休眠。 |
| 性能分析 | [profile.c](src/profile.c) 在 2 KiB 环形缓冲里记录最近 512 个中断、切换、唤醒和帧事件，可导出 [Trace JSON](evidence/trace.json)。 |
| 回放与回溯 | [replay.c](src/replay.c) 按模拟帧记录输入变化，每 60 帧校验原生画面。[snapshot.c](src/snapshot.c) 管理手动存档和 12 MiB 历史池，保留 22 份快照。 |

## 实验结果

以下是该版本在 QEMU TCG 中的历史测量。测试通过 QMP 发送按键，采集串口、屏幕和虚拟声卡 WAV。演示使用同一虚拟机的连续画面和音轨。

| 实验 | 实测结果 | 结论与代价 |
|---|---|---|
| 批量补充音频 | 两轮合计唤醒 1607 → 707 次，减少 56% | 通知余量从约 53 ms 降至 21 ms。两轮各出现一次软件队列取空，输出音轨均连续。 |
| 双缓冲 | 人为在半屏绘制后停顿，混合截图 151/300 → 0/300 | 额外占用 600 KiB 显存。该实验未验证物理垂直同步。 |
| 定时睡眠 | 空载循环 P99 帧间隔保持 17 tick，空闲线程从 0 增至 1879 tick | 等待下一帧时可以释放 CPU。 |
| 调度策略对照 | 同一段 976 帧输入，三种策略均匹配 16 个检查点，P99 工作耗时为 42 / 43 / 43 tick | 在这个负载下未测得反馈调度提速。 |

[41 项回归](evidence/Phase10-suite.txt)与[独立复验](evidence/zip-suite.txt)均通过。[180 秒长测](evidence/Phase10-soak.txt)包含两次各 20 秒加压，音乐循环 11 次，32 个音频采样窗口全部匹配。帧率范围 26–60 FPS。

## 运行与测试

验证环境为 Ubuntu 24.04、ARM GCC 13.2.1、QEMU 8.2.2。需 QEMU 8.2.0 及以上，含 ARM、GTK 和音频支持。首次准备依赖需联网，在仓库根目录执行。

### Docker 构建与无窗口测试

```bash
docker build -t gameos-dev .
docker run --rm -v "$PWD:/work" gameos-dev make prepare
docker run --rm -v "$PWD:/work" gameos-dev make -j4 all
docker run --rm -v "$PWD:/work" gameos-dev make test
docker run --rm -v "$PWD:/work" gameos-dev make test CASE=LIVE
```

软件源超时可在构建时加 `--build-arg APT_MIRROR=http://mirrors.ustc.edu.cn/ubuntu/`。用[测试表](tests/results.md)中的编号替换 LIVE 可单独运行。开发环境内运行 `python3 scripts/probes.py --case LIVE --soak` 做长测，运行 `sh scripts/perf_check.sh` 复测性能。

### Linux 桌面交互

在本机安装 [Dockerfile](Dockerfile) 中列出的依赖，启用 X11 和 PulseAudio 兼容服务。

```bash
make prepare && make -j4 all
PULSE_SERVER="${PULSE_SERVER:-unix:$XDG_RUNTIME_DIR/pulse/native}" make run CASE=LIVE
```

Windows 使用 Docker Desktop 与 WSLg 时可在 PowerShell 依次运行：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\gameos.ps1 setup
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\gameos.ps1 prepare
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\gameos.ps1 run LIVE
```

点击窗口，按 Enter、Z 进入第一关，左右键移动挡板。按 M 暂停音乐，确认游戏继续。再次按 M，然后按 Esc 暂停游戏，确认音乐继续。

| 操作 | 按键 |
|---|---|
| 性能面板、切换调度、压力负载、导出事件 | F1、F2、F3、F4 |
| 存档、读档、回溯 | F5、F9、按住 R |
| 开始录制、停止、回放 | F6、F7、F8 |
| 测追踪开销、重开游戏、重启内核 | F10、F11、F12 |
| 退出 | Esc 打开菜单，选 Exit System，再按 Enter 确认 |

## 实现范围与来源

本项目从零实现内核、板级驱动、应用适配、调度实验和测试工具，开发、调试与文档整理使用了 AI 辅助。系统运行于单核特权模式，未启用 MMU 或进程隔离。存档仅保存在 RAM。当前验证范围限于指定 ROM，生命耗尽后曾出现白屏，可按 F11 重开。

- [mGBA 0.10.5](https://github.com/mgba-emu/mgba/tree/0.10.5)（MPL 2.0）提供 GBA 模拟与状态序列化。[构建脚本](scripts/mgba.sh)在临时目录裁剪前端，选取静态 GBA 核心并禁用不适用的函数探测。
- [Javreak-Out](https://javisherry.itch.io/javreak-out) 的游戏逻辑和美术归原作者。ROM、mGBA 源码和 ALSA 测试样本由 [assets.sh](scripts/assets.sh) 下载并核验 SHA-256，不随仓库分发。
- 独立音乐由 OpenAI Sound 为项目生成，保存为 48 kHz 单声道 S16LE PCM。硬件行为参考 [QEMU vexpress 开发板](https://github.com/qemu/qemu/blob/v8.2.2/hw/arm/vexpress.c)。
