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
当微信调用 `NIM_ADD` / `NIM_MODIFY` 且带有 `NIF_ICON` 时，把 `NOTIFYICONDATAW.hIcon` 替换为从 ICO 加载的 `HICON`，其余字段和调用原样转发。

- 无需手动配置“自定义进程包含列表”，mod 已通过 `@include` 限定目标进程。
- 会按系统 DPI 选择托盘小图标尺寸，并保留 ICO 的多尺寸信息。
- 路径支持环境变量、首尾空白和引号；空路径恢复微信原图标；无效路径保留上一次可用的图标。

针对微信 **4.1.7.59（`Weixin.exe`）** 编写，目标列表中同时包含旧版 `WeChat.exe`。

## 安装

1. 下载本仓库，把 `wc.ico` 放到一个固定目录，例如：
   `C:\Users\you\wechat-tray-icon\wc.ico`
2. 打开 Windhawk，在 **Explore** 中点击 **Create a new mod**。
3. 用 `wechat-tray-icon.wh.cpp` 的全部内容替换编辑器里的模板，点击 **Compile mod**。
4. 保存并启用该 mod。
5. 打开 mod 设置，把 **Icon file** 填成 `wc.ico` 的完整路径并保存。
6. 完全退出微信（包括托盘图标），然后重新启动微信。

## 注意

- 目前微信进程创建的所有托盘图标状态（包括未读和闪烁）都会被替换成同一个图标，因此未读的视觉提示会消失。
- 修改图标路径后，需要等微信下次更新托盘图标，或直接重启微信，才会稳定生效。
- 只替换系统托盘图标，不替换微信窗口图标或 `Weixin.exe` 的图标。
- 图标是白色的，在深色任务栏上效果最好；浅色任务栏上对比度较低。
- 如果微信后续版本改变托盘实现，mod 可能需要相应更新。

## 说明

图标仅用于桌面个性化。微信 / WeChat 是腾讯的商标，本项目与腾讯无关。
