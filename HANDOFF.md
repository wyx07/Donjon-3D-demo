# Handoff 文档（Donjon 3D v0.1）

> 给接手该项目的人：本文件记录项目现状、架构、构建方法和**必须知道的环境怪癖**。
> 最后更新：2026-08，首发可玩版已推送 GitHub（wyx07/Donjon-3D-demo）。

---

## 1. 项目现状

**状态：完整可玩的第一人称 3D 听声辨位潜行游戏 v0.1，核心循环全部实现并验证。**

已验证：
- 无头运行零错误；5 局随机地图连通性检查（`[Level] map OK`）全部通过
- Godot 编辑器打开项目不卡（GDExtension 类带 `is_editor_hint()` 守卫）
- 鼠标视角（Input 轮询）、双声道/3D 声像、全屏模式均正常

未做/待办（同学试玩后按反馈补）：
- 数值平衡未实测（速度/听力半径/视觉范围）
- 音效全是程序合成占位，可随时替换成真音效
- release 版 DLL 未提交（发布用需 `scons target=template_release`）

## 2. 玩法（一句话）

**不同敌人脚步声完全不同 → 靠耳朵定位；你是"无声"的，用掷石子(左键/E)/吹口哨(Q)制造噪音，把敌人勾引到地刺上杀掉。**

| 敌人 | 颜色 | 脚步声 | 速度(巡逻/追击) | 听觉 | 视觉 |
|---|---|---|---|---|---|
| Grunt `g` | 红 | 低沉重踏 | 1.5 / 3.3 | 1.0× | 6.5m |
| Stalker `s` | 紫 | 高频轻点 | 2.1 / 4.0 | 1.35× | 8.5m |
| Brute `b` | 绿 | 深沉轰鸣+回响 | 1.05 / 2.5 | 0.72× | 5.0m |

- 玩家 4.5 m/s；接触敌人 0.95m 内即被抓；**地刺对玩家也致命**
- 地刺周期 3.2s：弹出(0.38s)→危险持有(0.90s)→收回(0.50s)→**安全窗口(~1.4s)**。刺伸过半才杀人；危险开始瞬间会扫描站在刺区里的人
- 每局地图随机（房间 + MST 走廊 + 环路），种子打印在日志里

## 3. 架构

**技术栈**：Godot 4.6 官方引擎 + C++ GDExtension（godot-cpp 为 submodule，pin 在 `9c8aeff`）。无 GDScript 游戏逻辑。

| 文件 | 职责 |
|---|---|
| `src/donjon_game.*` | 主控：环境/实体生成/胜负判定/火把氛围（DonjonGame，场景根节点） |
| `src/game_services.*` | 单例服务：运行时注册输入动作、**声音事件总线**（emit_sound→所有敌人）、存活计数 |
| `src/player.*` | 第一人称控制器（无脚步声）+ 掷石/口哨，视角用 Input 轮询 |
| `src/enemy.*` | 敌人 FSM：PATROL→INVESTIGATE(听觉)→CHASE(视觉)→DEAD(地刺) |
| `src/level_builder.*` | 程序化地图生成（房间+MST+环路，构造性保证连通无死胡同）+ AStarGrid2D 寻路 |
| `src/spike_trap.*` | 地刺：伸缩周期 = 杀伤窗口（视觉与机制严格同步） |
| `src/pebble.*` | 石子：首次落地发声 + 广播声音事件 |
| `src/hud.*` | 中文 UI（准星/状态/提示/结算，全代码构建） |
| `src/common.h` | 常量 + 环境适配工具（见 §5） |
| `tools/gen_sounds.py` | 全部 10 个音效的程序化合成器（纯 stdlib，可重跑） |

**关键机制链路**：
- 声音：`GameServices::emit_sound(pos, radius, kind)` → 每个存活敌人 `on_sound_heard()`，实际听觉半径 = `radius × hearing_mult`
- 寻路：AStarGrid2D **四方向+曼哈顿**（`DIAGONAL_MODE_NEVER`）；地刺格在 astar 里标记 solid（AI 不会主动走），但物理可达——引诱跨越靠"最后一段直线冲向目标"。**路径为空时敌人直接直线冲**（不发呆）
- 追击：近距离(5m)且可见时无视寻路直线冲——敌人会疯了一样跨过地刺
- 连锁：敌人死亡惨叫是声音事件（半径 12m），会吸引附近敌人
- 地图生成：6~7 房间 → Prim 最小生成树连房（保证全连通）→ 随机 2 条环路 → 玩家落在最孤立房间，敌人优先撒远房，5 个地刺只放走廊格

## 4. 构建 / 运行

```bash
# 运行：Godot 4.6 打开 demo/ 目录 → F5
#（demo/bin/ 里已提交预编译 debug DLL，无需编译；仅 Windows x86_64）

# 从源码构建：
git clone --recursive <repo>
pip install scons
scons platform=windows target=template_debug api_version=4.6   # 或 build.ps1

# 重新生成音效：
python tools/gen_sounds.py
```

## 5. ⚠️ 环境怪癖（动代码前必读）

这个 godot-cpp/引擎组合**非官方标准**，以下每条都踩过坑：

1. **属性式 API**：`extension_api-4-6.json` 把多数 setter 只暴露为属性 → 必须用 `obj->set("属性名", 值)`。例：`albedo_color`、`light_color`、`light_energy`、`offset_left`、`emission_enabled`、`omni_range`、`spot_range`、`material_override`、`draw_pass_1`、`explosiveness`、`initial_velocity_min`、`horizontal_alignment`
2. **`String::utf8()` 不存在** → 中文一律走 `U("...")` 宏（common.h 里用 `String::chr` 手写 UTF-8 解码；源码以 `/utf-8` 编译）
3. **`Math` 工具不全**：无 `randf_range/randi_range/lerpf` → 用 `dj::Rng`（std::mt19937 包装）+ 手写 lerp；`Math::fmod` 有混合精度歧义 → 用 `std::fmod`
4. **`RandomNumberGenerator` 不能做值成员**（RefCounted 必须 memnew）→ 一律 `dj::Rng`（[common.h](src/common.h)）
5. **输入事件不可靠**：这个引擎对 GDExtension 类不派发 `_unhandled_input` → 全部输入用 **Input 单例轮询**（鼠标视角 = `get_last_mouse_velocity()`；ESC/R 用 `is_action_just_pressed`）
6. **头文件名蛇形规则**：`3d` 前没有下划线 → `collision_shape3d.hpp`、`standard_material3d.hpp`、`mesh_instance3d.hpp`、`physics_direct_space_state3d.hpp`；`AStarGrid2D` 分词成 `a_star_grid2d.hpp`
7. **扩展配置**：`.gdextension` 必须放 `demo/bin/` 下，键用 `windows.debug.x86_64` / `windows.release.x86_64`；`.godot/extension_list.cfg` 里要写 `res://bin/donjon3d.gdextension`
8. **GDExtension 类没有"编辑器里不运行"的默认行为** → 每个节点的 `_ready/_process/_physics_process` 开头必须加 `if (Engine::get_singleton()->is_editor_hint()) return;`（否则编辑器打开项目会把游戏跑起来、抢鼠标）
9. **`Ref<Resource>→Ref<AudioStream>` 无隐式转换** → 用 common.h 的 `dj::load_audio()`
10. 真引擎二进制在 `C:\Users\35915\Downloads\Godot\Godot_v4.6.3-stable_win64.exe`（同目录 198KB 的 console exe 只是启动 stub）

## 6. 调参速查

| 想改什么 | 在哪 |
|---|---|
| 敌人颜色/速度/听觉/视觉/步频 | `src/enemy.cpp` `config_for()` |
| 玩家速度/灵敏度/投石冷却 | `src/player.h` 常量 |
| 地刺周期与窗口分段 | `src/spike_trap.cpp` `_process()` 的 `period`/分段系数 |
| 地图大小/房间数/尖刺数 | `src/level_builder.h` `GEN_W/GEN_H`；`generate_map()` |
| 音效音色 | `tools/gen_sounds.py`（改完重跑） |
| 声音传播半径 | `player.cpp`(PEBBLE_RADIUS/WHISTLE_RADIUS)、`enemy.cpp`(死亡 12m) |

## 7. 已知问题

- `--headless --quit-after` 强杀退出时报 `ObjectDB instances leaked`（音频流正在播放时被强杀）——良性，正常关窗不出现
- 地图生成器房间最少 4 个的兜底布局（`generate_map()` 内）理论触发率极低，若出现会打印 seed，可复现排查
