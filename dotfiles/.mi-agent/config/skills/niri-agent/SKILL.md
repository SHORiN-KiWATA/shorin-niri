---
name: niri-agent
description: "Operate GUI apps and games on the user's niri desktop (SHORiN-KiWATA's niri fork with the agent seat) through `niri msg agent`: capture windows, click, drag, type, press and hold keys, turn game cameras, launch apps, including Wine/Proton games and other X11 apps. Works in the background with its own pointer and keyboard by default; can use the user's own mouse and keyboard when they ask for it. Tries CLI and D-Bus routes first. Use when asked to operate, click, fill in, read or check something in a desktop app, game, browser or other GUI window on this machine. 操作桌面应用和游戏、点按钮、填表、在浏览器里打开网页、看某个窗口的画面，或者用户说“用我的鼠标键盘操作”时使用。"
metadata:
  display_name: Operate the niri desktop
  summary: Click, type and read GUI apps on shorin-niri in the background
  display_name_zh: 操作 niri 桌面
  summary_zh: 在后台点、输入、读 shorin-niri 桌面上的图形界面应用
---

# 在 niri 桌面上操作应用和游戏

先运行 `niri msg agent guide`，用法以它为准。如果报 `unrecognized subcommand`，说明 niri 版本太旧，或者不是这个分支：请用户安装或更新 [SHORiN-KiWATA 的 niri 分支](https://github.com/SHORiN-KiWATA/niri)，不要凭记忆硬试。

规矩：

- 命令行或 D-Bus 能办到的，不点界面。
- 默认在后台操作。`--user` 会占用用户的鼠标和键盘，先问用户再用，用户自己要求的除外。
- 用户打断你，或者接管了你的窗口，就停下来问，不要反复重试。
- 不操作用户正在用的窗口，不关用户的窗口，不改用户的配置文件。用户点名要求的除外。
- 发送、付款、删除这类不能撤销的操作，用户明确要求才做。
- 登录、验证码、付款确认由用户来做，告诉用户是哪个窗口。
- 不碰有反作弊的联机游戏。动作、射击这类要快速反应的，直接说做不了。
