# 五灯电量 / 充电指示

一个面向嵌入式实习面试的 C99 小项目：用 4 个主状态 + 1 个临时电量显示覆盖层，实现题目里的 5 路 PWM 电量/充电指示。

不依赖 RTOS、HAL 或单片机，直接在 PC 上编译运行；真实硬件上只需要替换 BSP 层。


## 运行效果

![实际运行终端截图](doc/run_screenshot.png)

![五灯电量 / 充电指示动效](doc/demo.gif)

> 上图为真实 stdout 渲染的终端截图，下图为 40 s 时间线动效。GIF 是 host 模拟输出；
> STM32F103 是目标平台标识，本仓库不包含 MCU/HAL 固件。完整 84 行输出见
> [doc/run_output.txt](doc/run_output.txt)，静态帧见 [doc/demo.png](doc/demo.png)。

**实现假设：** 题目只规定“单击 200 ms 查看电量”，没有定义开机/关机方式；本项目用
**长按 1.5 s** 切换电源，短按 200 ms 只查看电量。电量、充电状态、按键均为模拟输入，
真实硬件只需替换 `main.c` 中的采样和 BSP 实现。

---

## 1. 题目需求拆解

| 题目描述 | 本项目的实现 |
|---|---|
| 充电时 LED1–5 逐步点亮，最高电压映射 | `(level + 19) / 20`：20% 亮 1 颗，40% 亮 2 颗……100% 亮 5 颗 |
| 满电常亮 | `level >= 100` 时 5 路全部输出 500，不闪烁 |
| 开机放电，LED 从最高电压亮度 PWM 映射 | 5 路统一输出 `level * 500 / 100`，50% → 250 |
| 5 颗灯 / 5 通道 / PWM 0–500 | `pwm_ch[5]`，每路范围 0–500 |
| 低于 20% 电量（PWM125）闪烁 | `< 20%` 时 5 路统一 125，500 ms 亮 / 500 ms 灭 |
| 边充边放时充电模板优先 | `App_Update()` 最先判断 `charging`，充电时直接返回 |
| 待机时所有灯缓慢呼吸 | 10 s 无按键进入 `STANDBY`，3.2 s 三角波呼吸 |
| 关机所有灯灭，单击 200 ms 查看电量 | 关机灭灯；短按 200 ms 显示 3 s 电量，然后回到关机 |
| 非阻塞 | 所有效果都用 `now_ms` 计算，没有 `delay()` |

> 题目里的“最高电压”在真实板子上由 ADC 采样电池分压得到。本项目为了聚焦状态机，直接用 `battery_level`（0–100）模拟；真实硬件在调用 `App_Update()` 前把电压换算成百分比即可。

---

## 2. 状态机

```mermaid
stateDiagram-v2
    [*] --> SHUTDOWN

    SHUTDOWN --> DISCHARGING: 长按 1.5s 开机
    SHUTDOWN --> CHARGING: 插入充电器

    CHARGING --> DISCHARGING: 拔出充电器 + 已开机
    CHARGING --> SHUTDOWN: 拔出充电器 + 关机

    DISCHARGING --> STANDBY: 10s 无按键
    STANDBY --> DISCHARGING: 按键
    DISCHARGING --> SHUTDOWN: 长按 1.5s 关机

    note right of SHUTDOWN
        短按 200ms：GAUGE 覆盖显示 3s
        充满或充电中：CHARGING 优先
    end note

    note right of DISCHARGING
        电量 < 20%：125 闪烁
        低电量时不进入 STANDBY
    end note
```

只有 4 个主状态：

```c
typedef enum {
    APP_STATE_SHUTDOWN = 0,
    APP_STATE_CHARGING,
    APP_STATE_DISCHARGING,
    APP_STATE_STANDBY
} AppState;
```

两个刻意的简化：

1. GAUGE 不是第 5 个状态。短按查看电量只是 3 s 的覆盖显示，时间到自动消失，不改变主状态。
2. 低电量不是独立状态。它只是 `DISCHARGING` 里的一个显示分支：电量 `< 20%` 就闪烁，避免状态机膨胀。

---

## 3. 目录结构

```text
SmartBattery_LED_Project/
├── README.md
├── Makefile
├── .gitignore
├── doc/
│   ├── demo.gif            # 40 s 动效演示
│   ├── demo.png            # 动效静态帧
│   ├── run_output.txt      # 完整 84 行 stdout
│   └── run_screenshot.png  # 终端运行截图
├── inc/
│   ├── bsp_led.h       # 5 路 PWM 接口
│   ├── bsp_key.h       # 按键消抖、短按/长按事件
│   └── app_fsm.h       # 应用层状态机接口
└── src/
    ├── main.c          # 模拟输入 + 主循环 + 串口式打印
    ├── bsp_led.c       # PWM 数组模拟
    ├── bsp_key.c       # 20ms 消抖，200ms/1500ms 判定
    └── app_fsm.c       # 核心状态机与显示效果
```

分层的目的：

- `bsp_*` 只关心“灯怎么输出、键怎么读”，不含业务逻辑；
- `app_fsm` 只关心“现在该显示什么”，不关心 GPIO/TIM；
- `main.c` 只做模拟输入和打印，换到真实硬件时只改这一层。

---

## 4. 核心逻辑

### 4.1 充电：逐颗点亮

```c
uint32_t lit = ((uint32_t)level + 19u) / 20u; /* 1..5 */
if (lit == 0u) lit = 1u;                      /* 0% 兜底亮 LED1 */
if (lit > 5u)  lit = 5u;

for (i = 0; i < 5; ++i) {
    LED_SetOne(i, (i < lit) ? 500u : 0u);
}
```

| 电量 | 输出 |
|---|---|
| 0% | LED1 = 500（兜底） |
| 1–20% | LED1 = 500 |
| 21–40% | LED1–2 = 500 |
| 41–60% | LED1–3 = 500 |
| 61–80% | LED1–4 = 500 |
| 81–100% | LED1–5 = 500（满电常亮） |

> 每 20% 一段，向上取整，所以 35% 亮 2 颗、65% 亮 4 颗、85% 亮 5 颗。若产品有独立 FULL 引脚，可以在 `render_charge()` 里优先判断，避免 81–99% 和满电看起来一样。

### 4.2 放电：5 路统一 PWM

```c
uint32_t duty = level * 500u / 100u;
LED_SetAll((uint16_t)duty);
```

50% → 250，100% → 500，和题目给的示例一致。这里没有做“电量条”，因为题目说的是“5 颗灯 5 通道 PWM 映射”，统一亮度更直接。

### 4.3 低电量闪烁

```c
uint16_t duty = (now_ms % 1000u < 500u) ? 125u : 0u;
LED_SetAll(duty);
```

- 阈值：`level < 20`；
- 亮度：固定 125；
- 周期：1 s（亮 0.5 s、灭 0.5 s）；
- 用 `now_ms % 1000` 实现，不占用阻塞延时。

### 4.4 待机呼吸

```c
phase = now_ms % 3200u;
half  = 1600u;
duty  = (phase < half)
      ? phase * 500u / half
      : (3200u - phase) * 500u / half;
```

10 s 没有按键进入待机，3.2 s 一个完整的“渐亮—渐暗”周期。用三角波而不是 `sin()`，避免浮点和数学库。

### 4.5 按键：20 ms 消抖 + 两个时间点

`bsp_key.c` 里的 `Key_Update()` 每 10 ms 调用一次：

```c
if (稳定电平变化 && 持续 >= 20ms) {
    接受新电平；
    如果是按下：记录 press_start_ms，清短按/长按标志；
    如果是释放：若按住 >= 200ms 且未触发长按，返回 KEY_EVENT_SHORT；
}

if (仍按住 && 按住 >= 1500ms && 未触发长按) return KEY_EVENT_LONG;
```

应用层：

- `KEY_EVENT_SHORT`：显示电量 3 s（充电时忽略，充电优先）；
- `KEY_EVENT_LONG`：切换开机/关机；
- `key_down` 为真时持续刷新 `last_activity`，按住按键不会误进待机。

### 4.6 状态选择顺序

`App_Update()` 里的优先级从高到低：

```c
if (charging) { ... }                 /* 1. 充电绝对优先 */
else if (!power_on) { ... }           /* 2. 关机，只处理短按查看 */
else if (gauge_active) { ... }        /* 3. 3s 电量覆盖层 */
else if (idle >= 10s && level >= 20)  /* 4. 待机呼吸 */
else { ... }                          /* 5. 放电 / 低电量闪烁 */
```

---

## 5. 编译运行

### Linux / macOS / Git Bash

```bash
make
make run
```

### Windows（MinGW）

```bash
mingw32-make
.\smart_battery.exe
```

### 不用 Makefile

```bash
gcc -std=c99 -Wall -Wextra -Wpedantic -Iinc src/main.c src/bsp_led.c src/bsp_key.c src/app_fsm.c -o smart_battery
```

程序会运行 40 s 的模拟时间线，每 500 ms 打印一行：

```text
time       state        level charger pwm1 pwm2 pwm3 pwm4 pwm5
----------------------------------------------------------------
     0 ms  SHUTDOWN      50%  CHG:NO  PWM:   0   0   0   0   0
  1000 ms  GAUGE         50%  CHG:NO  PWM: 250 250 250 250 250
 10000 ms  DISCHARGING   15%  CHG:NO  PWM: 125 125 125 125 125
 10500 ms  DISCHARGING   15%  CHG:NO  PWM:   0   0   0   0   0
 16000 ms  STANDBY       60%  CHG:NO  PWM:   0   0   0   0   0
 18000 ms  CHARGING      35%  CHG:YES PWM: 500 500   0   0   0
 30000 ms  CHARGING     100%  CHG:YES PWM: 500 500 500 500 500
 34000 ms  GAUGE        100%  CHG:NO  PWM: 500 500 500 500 500
 39000 ms  SHUTDOWN     100%  CHG:NO  PWM:   0   0   0   0   0
```

---

## 6. 演示时间线

| 时间 | 输入 | 预期现象 |
|---|---|---|
| 0.0 s | 关机，50% | 全灭 |
| 0.5–0.8 s | 短按 | 约 0.7 s 起显示 3 s 电量，PWM 250 |
| 4.3–5.9 s | 长按 | 约 5.8 s 开机，进入放电 |
| 6–10 s | 60% | 5 路 300 |
| 10–13 s | 15% | 5 路 125 闪烁 |
| 16 s | 10 s 无按键 | 进入待机，呼吸渐亮 |
| 18 s | 插入充电器，35% | 充电优先，LED1–2 亮 |
| 22 / 26 / 30 s | 60% / 80% / 100% | 亮 3 / 4 / 5 颗，满电常亮 |
| 34 s | 拔出充电器 | 显示 3 s 电量 |
| 37–38.6 s | 长按 | 关机，全灭 |


---

## 7. 移植到真实硬件

| 本项目 | STM32 / 真实板 |
|---|---|
| `LED_SetAll()` / `LED_SetOne()` | `__HAL_TIM_SET_COMPARE()` 写 5 个 PWM 通道 |
| `Key_Update()` 的 `raw_pressed` | 读 GPIO（注意 active-low） |
| `battery_level` | ADC 采样电池分压 → 电压 → 百分比 |
| `now_ms` | `HAL_GetTick()` 或 1 ms 定时器 |
| `charging` | 读 CHRG 引脚（通常 active-low） |
| `main()` 里的 `scenario()` | 删除，换成真实采样和主循环 |

例如真实主循环可以是：

```c
while (1) {
    uint32_t now = HAL_GetTick();
    bool chg = (HAL_GPIO_ReadPin(CHRG_PORT, CHRG_PIN) == GPIO_PIN_RESET);
    bool key = (HAL_GPIO_ReadPin(KEY_PORT, KEY_PIN) == GPIO_PIN_RESET);
    uint8_t level = battery_read_percent();

    KeyEvent ev = Key_Update(&key_dev, key, now);
    App_Update(chg, level, Key_IsDown(&key_dev), ev, now);
    HAL_Delay(10);
}
```

`HAL_Delay(10)` 只是主循环节拍，所有灯效仍然是非阻塞的。



## 8. 实现假设与边界

- **电源键：** 题目没有定义开关机方式，本项目约定长按 1.5 s 开机/关机；短按 200 ms 查看电量，显示 3 s 后回到原状态。
- **平台：** 本仓库是可在 PC 上直接运行的 host 模拟，不包含 STM32 HAL、启动文件或固件工程；`doc/demo.gif` 中的 STM32F103 是目标平台标识，不是已烧录的硬件视频。
- **输入：** `battery_level`、`charging`、`key` 由 `main.c` 的 40 s 场景注入；真实硬件在 `main.c` 中替换为 ADC、CHRG GPIO 和按键 GPIO 采样。
- **低电量：** 低于 20% 时 5 路统一 125，500 ms 亮 / 500 ms 灭；低电量期间不进入待机，充电时充电模板优先。
