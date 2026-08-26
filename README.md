# Donjon 3D

第一人称 3D 潜行游戏（Godot 4.6 / C++ GDExtension）。核心玩法是**听声辨位**：

> 不同敌人有截然不同的脚步声（重踏 / 高频轻点 / 深沉轰鸣），靠耳朵定位他们；
> 你的人物没有脚步声——掷石子（左键/E）或吹口哨（Q）制造噪音，把敌人引上地刺。

## 运行

1. 安装 [Godot 4.6.x](https://godotengine.org/download)
2. 用 Godot 打开 `demo/` 目录，直接 **F5** 运行
3. 预编译好的 `demo/bin/donjon3d.windows.template_debug.x86_64.dll` 已随仓库提交，无需自己编译（仅限 Windows x86_64）

## 操作

| 按键 | 动作 |
|---|---|
| WASD | 移动 |
| 鼠标 | 转动视角 |
| 左键 / E | 掷石子（落点发声，引诱敌人） |
| Q | 吹口哨（在你所在处发声，范围更大、更危险） |
| Esc | 释放鼠标 |
| R | 重开本局 |

**规则**：地刺会周期性弹出——刺竖起来时碰到必死（你也会死），缩下去的安全窗口可以踩；敌人只有听见噪音才会过来调查，看到你会直接追击。

## 从源码构建（可选）

```bash
git clone --recursive <本仓库>   # 需要 --recursive 拉取 godot-cpp
pip install scons
scons platform=windows target=template_debug api_version=4.6   # 或执行 build.ps1
```

## 音效

`demo/assets/audio/` 下的全部音效由 `tools/gen_sounds.py` 程序化合成（纯 Python 标准库）：
三种敌人的脚步声刻意做成完全不同的音色，是听声辨位玩法的基础。想调音色/换真音效，改完脚本重跑：

```bash
python tools/gen_sounds.py
```

## 代码结构

| 位置 | 内容 |
|---|---|
| `src/donjon_game.*` | 主控：搭建环境/实体/胜负判定 |
| `src/enemy.*` | 敌人 AI：巡逻→调查(听觉)→追击(视觉)→死亡，A* 网格寻路 |
| `src/player.*` | 第一人称操控（无声）+ 掷石/口哨 |
| `src/level_builder.*` | 程序化地图生成（房间+MST 走廊+环路，保证连通无死胡同）+ 寻路网格 |
| `src/spike_trap.*` | 地刺：伸缩周期与杀伤窗口 |
| `src/hud.*` | 中文 UI |
