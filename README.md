<div align="center">

# GPU Monitor

**显卡刚停了几秒，还是已经空闲了一下午？**

在浏览器里查看远程 NVIDIA 显卡的连续空闲时间，等到能跑实验时再回来。

[![Release](https://img.shields.io/badge/Windows_x64-v0.2.0-08796b?style=flat-square)](https://github.com/ytmTragodie/gpuMonitor/releases/tag/v0.2.0)
![C++17](https://img.shields.io/badge/C%2B%2B-17-174457?style=flat-square)
![NVIDIA NVML](https://img.shields.io/badge/NVIDIA-NVML-548000?style=flat-square)
[![License](https://img.shields.io/badge/License-MITNC--1.0-655096?style=flat-square)](LICENSE)

[下载 Windows 便携版](https://github.com/ytmTragodie/gpuMonitor/releases/download/v0.2.0/GPU-Monitor-v0.2.0-Windows-x64.zip)　·　[使用手册](docs/guide.md)　·　[反馈问题](https://github.com/ytmTragodie/gpuMonitor/issues)

</div>

![四张模拟显卡的连续空闲时间、利用率曲线及最近 24 小时使用时间表](docs/dashboard.png)

<div align="center"><sub>四卡演示模式 · 模拟七天历史 · 可离线体验</sub></div>

## 一次训练前，先看三个数字

| 想知道什么 | 在看板上看哪里 |
| --- | --- |
| 模型还放得下吗？ | **可用显存** 显示每张卡剩余的 GiB，也能看到温度、功耗和进程数。 |
| 刚才有人在用吗？ | **连续空闲时间** 配合今日与本周时间表，帮你看出两次实验之间的短暂停顿。 |
| 平均利用率很低，有没有短暂满载？ | **利用率曲线** 同时画出均值和采样峰值，可以回看最近 1 小时、24 小时或 7 天。 |

例如，等一张 24 GiB 显卡跑训练时，可以在 **空闲提醒** 里选择 1 张卡、至少 20000 MiB 可用显存、连续空闲 300 秒。浏览器和邮件各提醒一次。若条件已经满足，开启后就可能收到提醒。

## 快速上手

**1 · 在算力电脑上启动**

下载并解压 [Windows x64 便携包](https://github.com/ytmTragodie/gpuMonitor/releases/latest)，把 `gpumonitor.exe` 和 `index.html` 放在一起。双击程序，复制控制台输出的完整链接。无需 Python、Node.js 或独立数据库服务。

想先看效果？在解压目录打开 PowerShell，运行四卡演示。它使用内存数据库，不改写真实记录，也不会发邮件。

```powershell
.\gpumonitor.exe --demo
```

**2 · 在自己的电脑上连接**

真实监控默认只监听算力电脑的 `127.0.0.1:8765`。如果已经能通过 SSH 登录，用下面的命令建立隧道，把 `user@server` 换成自己的登录地址。

```sh
ssh -N -L 127.0.0.1:8765:127.0.0.1:8765 user@server
```

保持隧道运行，在本机浏览器打开第 1 步的完整链接。链接中 `#` 后的令牌用于访问看板，请勿分享。每次服务重启都需要重新获取链接。演示模式使用端口 `8766`。

**3 · 设置适合这台电脑的空闲条件**

| 默认值 | Windows 桌面 | Linux 节点 |
| --- | ---: | ---: |
| GPU 利用率低于 | 20% | 5% |
| 已用显存低于 | 3072 MiB | 500 MiB |
| 要求计算进程数为零 | 否 | 是 |
| 采样间隔 | 15 秒 | 15 秒 |

在 **监控设置** 中调整阈值，下一次采样生效。Windows 默认允许显示器和浏览器占用少量资源，也可能将轻量任务判为空闲。共享机器上请遵守团队使用约定。GPU Monitor 只读监控，不预约显卡，也不终止进程。

## 离开电脑后也能等通知

- **浏览器**　授权通知并保持标签页及 SSH 隧道打开。刷新或关闭页面会取消本页等待。
- **邮件**　由算力电脑通过 SMTP 发送。Windows 用户可以在「空闲提醒 → 配置 163 邮箱」使用同一邮箱自发自收。其他 SMTP 配置见[操作手册](docs/guide.md)。请使用客户端授权码，并先发送测试邮件。
- **运行条件**　算力电脑和监控进程必须保持运行。请在远端独立会话中启动程序，避免退出 SSH 时一并结束。目前尚未实现自动重启和隧道自动重连。

## 数据留在哪里

NVML 采集显卡指标，SQLite 在算力电脑上保存状态区间和分钟级汇总。每 15 分钟清理七天前的旧记录。时间表中的灰色斜纹表示缺少连续观测，断采后的空闲计时会重新开始。

| 系统 | 数据目录 |
| --- | --- |
| Windows | `%LOCALAPPDATA%\GPUMonitor` |
| Linux | `~/.gpumonitor` |

配置保存在 `config.json`，历史和邮件等待规则保存在 `history.db`。Windows 网页保存的 163 授权码由当前用户的 DPAPI 加密。请避免多人共用同一登录账户。

## 从源码构建

Windows x64 已在 MinGW-w64 上验证。真实单卡与模拟四卡通过 Chrome 测试。Linux 提供构建方式，尚未在四卡实机验证。

```powershell
.\build.cmd
.\gpumonitor.exe --test
.\gpumonitor.exe --probe
```

Linux 需要 C++17 编译器、SQLite 开发包和 NVIDIA 驱动。邮件功能另需支持 SMTPS 的 curl。

```sh
g++ -O2 -std=c++17 main.cpp -pthread -lsqlite3 -ldl -o gpumonitor
./gpumonitor --test
./gpumonitor
```

## 许可

项目原创部分采用 [MIT + NO CLAUDE License 1.0](LICENSE)（[上游版本](https://github.com/the-shop/mitnc/tree/main/versions/MITNC-1.0)）。该许可包含对特定主体的限制，与标准 MIT 有区别。第三方依赖沿用原许可，详见 [NOTICE.txt](NOTICE.txt)。
