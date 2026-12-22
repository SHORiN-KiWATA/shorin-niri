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

默认用你自己的一套指针和键盘（agent seat）：输入只进你指定 id 的窗口，不影响用户的光标、焦点和剪贴板，窗口在不在屏幕上都行。需要时也能改用用户自己的键鼠（`--user`）。

命令都用 `shell` 工具跑。`agent-ui`、`agent-firefox` 和本文件（`SKILL.md`）在同一个文件夹里：照本文件的路径拼出来，用 `python3 <那个文件夹>/agent-ui …` 跑，下文简写成 `agent-ui`。`agent-ui` 要 PyGObject 和 AT-SPI。

只在 SHORiN-KiWATA 的 niri 分支上能用。动手前先跑一次 `niri msg agent click --help`：

- 报不认识 `agent`：这是别的 niri，告诉用户，不要硬试。
- 能跑，但里面没有 `--user`：分支的版本旧。`--user`、`--hold`、`move-by` 和 X11 应用（包括 Wine、Proton 游戏）都用不了，其余照常；任务要用到这些，就请用户更新 niri。

## 先找接口，图形界面是最后手段

点界面慢、容易点错。动手前先看能不能直接办：

| 要做的事 | 先试 |
|---|---|
| 音量、麦克风 | `wpctl`（`wpctl set-volume @DEFAULT_AUDIO_SINK@ 40%`） |
| 网络、Wi-Fi | `nmcli` |
| 蓝牙 | `bluetoothctl` |
| 播放、暂停、当前曲目 | `playerctl` |
| 亮度 | `brightnessctl` |
| 窗口、工作区、显示器 | `niri msg`（`niri msg action --help`） |
| 通知 | 发：`notify-send`；看、关：`makoctl` |
| GNOME/GTK 应用设置 | `gsettings list-recursively 应用 id` |
| 读网页内容 | 不需要登录就直接用 curl，不开浏览器 |
| 其他应用 | `应用 --help` 有没有对应命令；D-Bus：`busctl --user list` 找服务，`busctl --user introspect 服务 路径` 看方法 |

没有可用的接口，或者任务本身就要看界面（检查显示效果、玩游戏、用户点名某个窗口），再往下看。

## 选方式

先 `niri msg -j windows` 看窗口：`is_focused: true` 是用户正在用的，用户没要求就不要碰；`is_agent: true` 是你自己开的。

| 情况 | 方式 |
|---|---|
| 应用还没开，或者另开一个也行 | **独立**：`niri msg agent launch -- 命令`，什么应用都行 |
| 要操作用户开着的窗口：GTK、Qt、Firefox、Alacritty | **共享**：直接对它的 id 操作 |
| 要操作用户开着的窗口：Chromium、Electron（VS Code、QQ）、kitty、Zed、X11 应用、Wine/Proton 游戏 | **用户键鼠**：动作加 `--user`，先问用户 |
| 用户说“用我的鼠标/键盘” | **用户键鼠** |

不确定就先按共享试，不支持会直接报错，不会有副作用。

### 独立方式：launch

等第一个窗口出现，打印含 `id` 的 JSON。窗口开在 agent 工作区，不抢焦点。

- 启动慢的（游戏、第一次跑 Proton）加 `--timeout 90`，默认 30 秒。
- 环境变量继承自 niri，不是你的 shell。要设就写 `launch -- env FOO=bar 命令`。脚本和程序用绝对路径。
- 单实例应用必须用独立 profile，否则请求会交给用户的进程，等到超时报错：

| 应用 | 启动方式 |
|---|---|
| Firefox（上网首选） | `agent-firefox URL`：先复制用户当前的登录状态，再启动；已开着就开新窗口 |
| Chromium | `launch -- env ACCESSIBILITY_ENABLED=1 chromium --user-data-dir="$HOME/.local/share/niri-agent/chromium" --force-renderer-accessibility --no-first-run URL` |
| VS Code | `launch -- code --user-data-dir="$HOME/.local/share/niri-agent/vscode"` |
| Mousepad | `launch -- mousepad --disable-server` |

agent-firefox 里是用户的真实账号：不要向用户要密码，也不要替用户发帖、发消息、下单、改设置。

## 循环：定位 → 动作 → 看回执

### 定位

**优先 `agent-ui`**：读应用的无障碍树，几百 token，名字是原文。

```sh
agent-ui --id 7                 # 全部可见控件
agent-ui --id 7 --find 首选项   # 名字、文字里含“首选项”的
```
```
menu item '首选项...' @ 227,521.5 (324x31)
check box '使用系统等宽字体' @ 119.5,368.5 (197x27) [checked]
spin button @ 299,216 (128x34) [disabled; text='80'; value=80]
```

`@ X,Y` 是窗口坐标，直接 `click --id 7 X Y`，不加 `--image`。网页里滚到视野外的控件默认只计数，`--find` 会搜到并标 `offscreen below/above`：先 scroll，再重新取坐标。找标题、链接不用滚屏截图，直接 `--find "heading 2"`。

**没有无障碍树（游戏、kitty、Alacritty、多数 X11 应用），或者要看颜色、布局、图片时，截图**，再用 `read` 工具看：

```sh
niri msg agent capture --id 7 --path /tmp/niri-agent/7.png --max-size 1280
```

token 只取决于像素尺寸，1280 一般够用。截图包含阴影和展开的菜单。按图片像素坐标操作时加 `--image 那张图`；窗口大小变了，或者换了窗口，就重截。

### 动作

```sh
niri msg agent click   --id 7 --image /tmp/niri-agent/7.png 288 29            # --button right / --count 2 / --hold 毫秒
niri msg agent move    --id 7 --image /tmp/niri-agent/7.png 288 29            # 悬停
niri msg agent scroll  --id 7 --image /tmp/niri-agent/7.png 300 500 --dy 400  # 逻辑像素，正数向下，负数向上
niri msg agent key     --id 7 ctrl+shift+t                                    # xkb 键名：Return Escape Tab BackSpace Page_Down F5；--hold 毫秒
niri msg agent move-by --id 7 200 -40                                         # 相对移动，游戏里转视角用
printf '%s' '任意 Unicode 文字' | niri msg agent type --id 7 -                # 一律从标准输入传；不经过输入法
```

拖动分三步：`button --pressed true 起点`，`move 终点`，`button --pressed false 终点`。

多步用 `--require-change` 加 `&&` 串成一条命令：某步没引起任何变化就以退出码 3 停下，后面的不执行。悬停这类不一定有变化的步骤不要加，一直在动的画面（游戏、视频）加了也没用。

```sh
niri msg agent --require-change click --id 7 304 120 &&
printf '%s' '张三' | niri msg agent type --id 7 - &&
niri msg agent --require-change key --id 7 ctrl+s
```

### 回执

每个动作等画面稳定（最多 2 秒）后打印 JSON，坐标是窗口坐标。

| 回执 | 含义 → 做法 |
|---|---|
| `changed`、`popups_opened`、`windows_opened` 全空 | 没点中 → 重新定位，不要原地再点 |
| `popups_opened` 非空，`focus: "popup"` | 菜单打开了 → `agent-ui --find` 找菜单项；按键会进菜单 |
| `windows_opened` | 新窗口或对话框，`parent_id` 是父窗口 → 改用新 `id` |
| `title` | 标题变了：页面加载完成，或文件未保存 |
| `settled: false` | 还在变（加载、动画、视频）→ 稍等再看。游戏总是这样，回执只等 0.5 秒 |
| 文本框里约 8 像素宽的 `changed` | 光标闪烁 → 忽略 |

回执能说明结果，就不要截图；要知道变成什么样，先 `agent-ui`，不够再截图。

## 游戏

- **能做什么**：启动器、菜单、设置、建存档、打字聊天、走路、回合制。每一步都要截图、判断，来不及打动作和射击；用户想要这些就直说做不了。
- **怎么开**：用户没在玩，就用独立方式。Steam 游戏由用户的 Steam 进程启动，只能让用户开好，再用 `--user`。
- **不要碰**：有反作弊的联机游戏。
- **认状态**：游戏的回执看不出点中没有，做完截图确认。游戏自带的坐标、调试信息、日志文件比看画面准，有就用。
- **按住**：走路 `key --hold 1500 w`，挖掘、蓄力 `click --hold 2500 X Y`，最长 30 秒。
- **转视角**：`move-by`，正数向右、向下。转多少取决于游戏的灵敏度，先转一次，看转了多少，再按比例算。鼠标被游戏锁定时 `move` 会报错，`click` 照常点在准星上。
- **打字**：Source 引擎这类老游戏在 Proton 里只认英文，中文会显示成 `?`，不是没打进去，改用英文。有控制台的游戏，用控制台下命令比点菜单可靠；命令可能会存进用户的设置，不要改键位和画面选项。
- **换窗口**：启动器和进游戏时常会换窗口，报 `was not found` 就重新列窗口。
- **很卡**：看不见的窗口默认约每秒画一帧。`~/.config/niri/` 里 `is-agent=true` 的窗口规则要有 `offscreen-fps 30`，没有就告诉用户，不要自己改。

## 用户键鼠：`--user`

所有输入动作都能加 `--user`，坐标、`--image`、回执跟平时一样。niri 会先切到那个窗口，再移动用户的光标去点，所以**每一步都在打断用户**：只做必要的几步，做完告诉用户。

```sh
niri msg agent click --user --id 12 300 200
niri msg agent key   --user super+d             # 不给 --id 就发给当前焦点，能触发 niri 快捷键（Mod 写成 super）
niri msg agent capture --output eDP-1 --path /tmp/niri-agent/o.png --max-size 1280               # 整个屏幕，不需要 --user
niri msg agent click --user --output eDP-1 --image /tmp/niri-agent/o.png 640 12                  # 面板、启动器这类不是窗口的东西
```

- 用户优先：用户停手 1 秒后动作才开始，最多等 5 秒；中途用户一动键鼠，动作立刻停下，按住的键也会松开。
- 先截图看清楚再动手，截图不打断用户。
- 打字用 `type`，不受输入法影响。`key` 等于真的按键，用户的输入法开着时，单个字母会进输入法。
- X11 应用里打字慢，每个字约 0.1 秒，长文字分段发。打完截图核对一遍：电脑很忙时，末尾几个字可能丢。
- 不能用在 `is_agent: true` 的窗口上，锁屏时也不能用。

## 规矩

- 不关用户的窗口，不改用户的配置文件。
- 发送、付款、删除这类不可撤销的操作，要用户明确要求才做。用命令行、D-Bus 也一样。
- 登录、验证码、付款确认由用户来：告诉用户窗口 id，请他点进去接管，做完切走再告诉你。接管期间你的输入会被拒绝，截图和 `agent-ui` 照常。
- 你的剪贴板是独立的，`ctrl+c` 的内容谁都读不到。要拿内容，就截图，或让应用存成文件。
- 锁屏期间用 agent seat 照常工作，不要碰锁屏界面。

## 报错

| 报错 | 处理 |
|---|---|
| `only handles one seat`、`X11 apps share one pointer and focus` | 改用独立方式；一定要操作这个窗口，就问用户能否用 `--user` |
| `the user is using the mouse or keyboard`、`the user used the mouse or keyboard` | 先看窗口现在的样子，等一会儿再继续；连续两次就停下来问用户 |
| `the user took over window N` | 用户正在用这个窗口：停下，不要重试，等用户说好了再继续 |
| `so input there would not reach it` | 目标点被挡住，报错里写了是什么 → 换个点，或先处理挡住它的东西 |
| `is off screen` | 那个点不在屏幕上 → 重新截图取坐标 |
| `has locked the pointer in place` | 游戏锁定了鼠标 → 用 `move-by` |
| `the pointer is not in window N` | 先 `move` 或 `click` 到窗口里，再 `move-by` |
| `window N was not found` | 重新 `niri msg -j windows` |
| `no window appeared within N s` | 单实例应用加独立 profile；启动慢的加 `--timeout`；也可能是命令写错了 |
| `is a capture of window A, not window B` | 给目标窗口重新截图 |
| `unexpected argument '--user'`（或 `--hold`、`move-by`） | 用户的 niri 还没更新到有这个功能的版本，告诉用户 |
| `the agent seat is off` | 告诉用户，不要改配置 |
