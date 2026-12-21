# 电源台源码导读

> **仅限研究和学习。** 作者仅提供实现思路，不提供保证、技术支持或故障处理。使用风险和后果由使用者自行承担，作者在适用法律允许的最大范围内不承担责任。[完整声明](../NOTICE.md)

从 [main.c](main.c) 阅读启动流程，[app.c](app.c) 负责按键、菜单、运行状态和校准向导。

| 模块 | 用途 |
| --- | --- |
| [usbpd_phy.c](usbpd_phy.c) → [usbpd_sink.c](usbpd_sink.c) → [usbpd_policy.c](usbpd_policy.c) | CC 收发、PD 状态机、固定电压和 PPS 档位选择 |
| [power_service.c](power_service.c) 和 [board_power.c](board_power.c) | 请求、续约、输出开关和关闭逻辑 |
| [measurement_port.c](measurement_port.c) → [measurement.c](measurement.c) → [measurement_math.c](measurement_math.c) | ADC 采样、滤波、电压电流换算 |
| [calibration_store.c](calibration_store.c) 和 [settings_store.c](settings_store.c) | 校准、显示设置和双槽存储 |
| [charge.c](charge.c)、[charge_bench.c](charge_bench.c) 和 [board_runtime.c](board_runtime.c) | 充电状态机、台架诊断、SysTick 超时处理 |
| [ui_content.c](ui_content.c)、[ui_scene.c](ui_scene.c) 和 [ui_skin_volcano.c](ui_skin_volcano.c) | 文案、逐行绘制和火山主题 |
| [command_router.c](command_router.c) 和 [update_service.c](update_service.c) | HID 命令与进入引导的请求 |

[board_config.h](board_config.h) 记录板级假设。[feature_config.h](feature_config.h) 限定两种电源台配置。为兼容上位机，代码保留了原 HID 菜单编号、状态字段和不支持命令的返回值。读诊断数据时，请区分 PD 合约电流与 ADC 实测电流。
