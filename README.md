# WeChat Tray Icon

一个用于 [Windhawk](https://windhawk.net/) 的微信托盘图标替换 mod。  
把 Windows 微信的系统托盘图标换成自定义 ICO 图标，点击、右键菜单、悬停提示仍由微信自己处理。

![预览](preview.png)

## 文件

| 文件 | 说明 |
| --- | --- |
| `wechat-tray-icon.wh.cpp` | Windhawk mod 源码 |
| `wc.ico` | 透明背景白色图标，含 9 个尺寸：256 / 128 / 64 / 48 / 40 / 32 / 24 / 20 / 16 |
| `wc.png` | 256×256 原始图片 |
| `preview.png` | 深色背景预览图 |

## 原理

mod 只注入 `Weixin.exe` 和 `WeChat.exe`，在进程内 hook `Shell_NotifyIconW`。  
当微信调用 `NIM_ADD` / `NIM_MODIFY` 且带有 `NIF_ICON` 时，把非空的 `NOTIFYICONDATAW.hIcon` 替换为从 ICO 加载的 `HICON`，其余字段和调用原样转发；`hIcon` 为空的帧原样放行（见下面“未读闪烁”）。

- 无需手动配置“自定义进程包含列表”，mod 已通过 `@include` 限定目标进程。
- 会按系统 DPI 选择托盘小图标尺寸（例如 125% 缩放下为 20 px），并保留 ICO 的多尺寸信息；查询尺寸时会临时切到 per-monitor DPI 上下文，避免在微信启动早期注入（进程尚未设置 DPI 感知）时按 96 DPI 取到 16 px 帧、再被任务栏放大导致发虚。
- 路径支持环境变量、首尾空白和引号；空路径恢复微信原图标；无效路径保留上一次可用的图标。

### 未读闪烁

实测微信 4.2.1.52 的托盘“闪烁”不是换图，而是主进程每约 500 ms 调用一次
`Shell_NotifyIconW(NIM_MODIFY)`，在同一个 `HICON` 与 `hIcon = NULL` 之间交替
（实测间隔 484–516 ms；`uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP`，
`uID = 0`，`cbSize = 976`，回调消息 `0x8385`，`szTip` 每次重复“微信”）。
`hIcon = NULL` 的那半帧会让图标暂时不显示，于是形成“闪”；该节奏由 Qt 事件循环的定时器驱动。

mod 默认放行 `hIcon = NULL` 的帧，因此自定义图标会以同样节奏闪烁（亮 500 ms / 灭 500 ms），
未读提示得以保留。若希望自定义图标常亮不闪，可在 mod 设置中打开 **Replace empty icon frames**。

针对微信 **4.x（`Weixin.exe`，已在 4.2.1.52 上验证）** 编写，目标列表中同时包含旧版 `WeChat.exe`。

## 安装

1. 下载本仓库，把 `wc.ico` 放到一个固定目录，例如：
   `C:\Users\you\wechat-tray-icon\wc.ico`
2. 打开 Windhawk，在 **Explore** 中点击 **Create a new mod**。
3. 用 `wechat-tray-icon.wh.cpp` 的全部内容替换编辑器里的模板，点击 **Compile mod**。
4. 保存并启用该 mod。
5. 打开 mod 设置，把 **Icon file** 填成 `wc.ico` 的完整路径并保存。
6. 完全退出微信（包括托盘图标），然后重新启动微信。

## 注意

- 未读闪烁依赖微信的“空图标帧”：主进程每约 500 ms 用 `NIM_MODIFY` 在正常图标与 `hIcon = NULL` 之间切换；mod 默认放行 `hIcon = NULL` 的帧，所以自定义图标会按同样节奏闪烁，未读提示得以保留。
- 若在 mod 设置里打开 **Replace empty icon frames**，所有帧都会显示自定义图标，未读闪烁会消失。
- 修改图标路径后，需要等微信下次更新托盘图标，或直接重启微信，才会稳定生效。
- 只替换系统托盘图标，不替换微信窗口图标或 `Weixin.exe` 的图标。
- 图标是白色的，在深色任务栏上效果最好；浅色任务栏上对比度较低。
- 如果微信后续版本改变托盘实现，mod 可能需要相应更新。

## 说明

图标仅用于桌面个性化。微信 / WeChat 是腾讯的商标，本项目与腾讯无关。
