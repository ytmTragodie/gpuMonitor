# GPU Monitor 0.2

仅监控 NVIDIA GPU。Windows 便携包解压后请把 exe 和 index.html 放在同一目录。程序只监听 IPv4 回环地址，不需要开放公网端口。

## Windows 快速开始

在算力电脑上双击 gpumonitor.exe，或在该目录的 PowerShell 中执行以下命令。

```powershell
.\gpumonitor.exe --probe
.\gpumonitor.exe
```

控制台会输出带随机令牌的完整链接。直接在同一台电脑上打开即可查看。每次重启令牌都会更换，请勿分享链接。按 Ctrl+C 停止。要在本机试用四卡模拟数据，执行 `.\gpumonitor.exe --demo`，使用端口 8766、内存数据库，禁止发信。

在个人电脑上通过 Windows 自带 SSH 客户端连接已启用 SSH 的算力电脑，将用户名和主机名换成实际值。

```powershell
ssh -N -L 127.0.0.1:8765:127.0.0.1:8765 user@server
```

保持隧道窗口打开，在个人电脑浏览器里粘贴算力电脑输出的完整链接（包括 # 后的令牌）。若本地端口冲突，可将命令中第一个 8765 及浏览器地址的端口改成 8767。隧道中断时看板停止更新，远端独立进程仍能记录和发信。

**常驻运行** 请从算力电脑的 Windows 桌面会话启动并最小化窗口。不要依赖 SSH 会话内的前台进程在断开后存活。锁屏可以继续运行，关机、睡眠、注销、关闭程序窗口后无法采集或通知。本版未安装系统服务，不会自动启动。Windows 脚本需要系统允许本地 PowerShell 脚本。

## 提醒

Windows 用户可直接在看板选择「空闲提醒 → 配置 163 邮箱 · 自发自收」，填入完整地址和 163 客户端授权码，保存后点击「测试邮件」。远端会用当前 Windows 用户的 DPAPI 加密保存到 163.dpapi，无需重启。只在自己建立的 SSH 隧道和可信浏览器中配置。不要与其他用户共享 Windows 登录或看板链接。此设置优先于以下脚本配置。

在算力电脑上先关闭原程序，然后运行

```powershell
.\start.cmd -ConfigureMail
```

按提示输入 SMTP 主机（例如 smtp.163.com 或 smtp.gmail.com）、发件地址、收件地址和客户端授权码。仅支持隐式 TLS 465，需系统 curl 支持 SMTPS。不要输入主登录密码。无需另注册邮箱。客户端授权码通过 Windows DPAPI 以当前用户身份加密保存在 %LOCALAPPDATA%\GPUMonitor\smtp.xml，运行时通过进程环境变量传入，不能防御同账户用户或管理员。共用登录账户时建议用专用发件邮箱。发件人与收件人地址明文保存。取消授权请到邮箱服务商撤销授权码。

以后用 `.\start.cmd` 加载配置启动。直接双击 exe 不会加载 smtp.xml。点击网页“空闲提醒 → 测试邮件”，确认手机能收到后再开启邮件。配置保存于服务器。满足条件后若 SMTP 接受邮件，等待自动结束，失败间隔 60 秒最多尝试 3 次（进程重启会重置失败次数）。邮件投递和手机推送可能延迟。测试和实际通知均需网络可访问 SMTP 服务。

浏览器通知需授权，保持当前标签页打开并保持 SSH 连接，刷新或关闭页面将取消该页面的等待。系统勿扰模式、浏览器后台休眠可能影响提醒。邮件与浏览器共用条件，各自一次；若当前已符合条件，开启后即可触发。请勿在模拟模式开启真实浏览器提醒，除非要测试。

## 时间表和数据

- 「监控设置」保存到数据目录下的 config.json，网页修改自动生效。手动修改请重启。load 为利用率上限，memory 为已用显存上限（MiB），strict 为是否强制无计算进程，interval 为采样秒数（10～60）。Windows 默认低于 20% 且低于 3072 MiB 即空闲，忽略进程；Linux 默认低于 5% 且低于 500 MiB 并且无计算进程。轻量任务可能被算作空闲。
- 默认每 15 秒采样。每分钟保存总和、次数和峰值，每 15 分钟清理七天前的旧记录，仍进行的状态区间保留起始时间。SQLite 会复用空闲页。重启、变更判断条件或间断超过采样间隔加 6 秒会重新计时。灰色斜纹为没有连续记录。折线图的 1 小时、24 小时、7 天分别以 1、5、30 分钟聚合。
- 数据目录为 Windows 的 %LOCALAPPDATA%\GPUMonitor 或 Linux 的 ~/.gpumonitor。数据库 history.db 存储状态与邮件等待规则。多个用户应各自登录。端口被占用时先检查是否已有实例。
- 当前每个服务对应一台机器，支持该机多卡。多台机器可映射到不同本地端口分标签查看，尚未提供统一聚合。

## 构建

Windows x64 使用 MinGW-w64，执行 build.cmd。Windows 系统需带 winsqlite3.dll、支持 NVIDIA NVML 的驱动及系统 curl（邮件功能）。命令行 --test 执行状态切换和断采测试。smoke.cjs 是 Windows 单卡开发测试，需 Node 及 Chrome。

Linux 安装 C++17 编译器、SQLite 开发包、NVIDIA 驱动和 curl 后，在源码目录执行

```sh
g++ -O2 -std=c++17 main.cpp -pthread -lsqlite3 -ldl -o gpumonitor
./gpumonitor --probe
./gpumonitor
```

也可使用 CMake。Linux 如需发信，请从受保护的运行环境传入 GPU_SMTP、GPU_FROM、GPU_TO、GPU_PASSWORD，避免在命令行历史写入授权码。Linux 实机尚未验证。

依赖包含 cpp-httplib 0.20.0、nlohmann/json 3.12.0 和 SQLite 3.45.3 头文件。
