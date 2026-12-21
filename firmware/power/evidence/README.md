# 电源台开发与测试数据

> **仅限研究和学习。** 作者只分享实现思路，不提供保证、技术支持或故障处理。使用风险及后果由使用者自行承担。[完整声明](../NOTICE.md)

[开发时间线](development.csv) · [31 组台架记录](runs.csv) · [1,445 个采样点](samples.csv) · [故障修正前后对照](regression.csv) · [双板空载记录](idle.csv)

这批数据来自不同硬件、固件和试验条件。**2026 年 11 月的短时台架数据不能作为 12 月公开版的实板验收结果。** 公开源码 [bc730a5](https://github.com/1htz/AnyLink/commit/bc730a5cd1e66022fc4c55f0930c9d9a76583800) 完成了交叉编译和主机模拟，未完成带载、温升、瞬态关断延迟和完整充电验证。请勿用于实际电池充电或产品交付。

## 按阶段查数据

| 时间 | 测试对象 | 记录与限制 |
| --- | --- | --- |
| 11 月初 | V1 样板 | [协议扫描](data/board/v1_scan.json) · [固定档、PPS 步进及续约](data/board/v1_pd.json) · [测量](data/board/v1_measurement.json) · [设置](data/board/v1_settings.json)。引脚与 V2 不同。 |
| 11 月 10 日 | V2 移植、早期充电逻辑 | [首次启动](data/board/v2_boot.json) · [板级检查](data/board/v2_port.json) · [空载保护](data/board/v2_idle.json) · [临时 5 V LDO 的 9 组数据](runs/01_5v/initial/)。后续修正了分流电阻模型。 |
| 11 月 12 日 | 校准、统一电源与闭环 | [ADC 复核](data/adc/) · [合并初版 6 组](runs/02_merge/) · [闭环 16 组](runs/03_loop/) · [预检读数](data/preflight/)。[初版摘要](data/summaries/merge.json)明确记录未通过稳定充电验收。 |
| 12 月 12 日至 19 日 | 写入、设置、故障复现 | [写入校验](data/board/dec12_usb.json) · [校准槽位](calibration-slots.csv) · [模拟回归](regression.csv)。按各次记录中的编号区分设备，不能仅据 USB 编号推断是同一块实物。 |
| 12 月 20 日 | 3S 工程版 | [两板状态](data/dec20/both.json) · [0001 导航](data/dec20/idle.json) · [0002 导航](data/dec20/idle2.json) · [0002 复核](data/dec20/sdi2/idle.json)。只记录空载现象。 |
| 跨版本 | 历史验证与编译 | [板级检查明细](checks.csv) · [主机测试](host.csv) · [固件大小与哈希](firmware.csv) · [写入与保留检查](write-checks.csv) · [功能资源占用](resources.csv)。编译配置中的电流上限不代表实测能力。 |

## 短时台架数据

在 [runs.csv](runs.csv) 按 `run` 找到一次试验，用同一编号筛选 [samples.csv](samples.csv)。`path` 指向对应的原始 JSON，`json_sha256` 是该文件的校验值，`firmware_sha256` 标识当时固件。JSON 保留启动状态、采样轨迹、结束摘要及关断后回读。

| 字段 | 读法 |
| --- | --- |
| `limit_ma`、`request_mv` | 电流设定上限、请求电压。早期未记录上限的行留空。11 月 10 日 20:48:33 这一组的 1,500 mA 来自[当时的验证摘要](data/summaries/5v.json)。 |
| `ms`、`pd_mv`、`bat_mv`、`current_ma` | 相对时间、输入电压、输出端电压和板上电流读数。时间单位为毫秒，电压和电流单位分别为 mV、mA。 |
| `peak_ma`、`end_ma`、`final_current_ma` | 固件记录的峰值、试验结束读数和关断后回读。采样表是间隔记录，最大采样值可能低于固件峰值。 |
| `last_5s_on_mean_ma` | 在最后 5 秒内筛选 `output_on=true` 的样本，取算术平均。样本数见 `last_5s_on_n` 或 `n`。不足 5 秒或没有导通样本时留空。 |
| `end_error`、`dropped` | 保留当时固件的错误码与丢点计数。31 组中有 10 组结束时错误码非零。15:24:31 和 15:28:04 的两次记录分别报告丢失 5 点和 4 点，未补点。 |

![八档限流测试的电流曲线](charts/current-loop.svg)

[逐档数据与带屏复测](ladder.csv) 中，两次 4 A 上限试验的峰值和末段均值不同。两组都来自独立限时台架，不能据此推断连续工作能力。

| 11 月 12 日场次 | 设定上限 | 峰值 | 末 5 秒导通均值 | 结束帧 | 关断后回读 |
| --- | ---: | ---: | ---: | ---: | ---: |
| [15:53:05 逐档](runs/03_loop/current_loop/live_result_20261112_155305.json) | 4,000 mA | 3,884 mA | 3,516.8 mA | 3,556 mA | 0 mA |
| [16:02:55 带屏复测](runs/03_loop/screen_bench/live_result_20261112_160255.json) | 4,000 mA | 3,940 mA | 3,523.4 mA | 1,274 mA | 5 mA |

![两次 4 A 上限台架记录的末段与关断帧](charts/four-amp.svg)

## 校准与模型复核

[参考点对照表](reference.csv) 同时保留调整前 3 个电流点和调整后 6 个电流、电压点。差值按固件读数减 EL15 工作参考计算。校准记录只属于当时样板，不能直接套用到其他板子。

![电流与电压参考点差值](charts/adc-reference.svg)

| 项目 | 数据范围 | 指标说明 |
| --- | --- | --- |
| [定点与浮点复算](data/adc/raw_replay.json) | 232 个 ADC 窗口 | 最大差异约 0.5173 mV，只反映两种算法之差。 |
| [VBUS 通道匹配](data/adc/vbus_replay.json) | 16 个训练窗口、128 个留出窗口 | 固件模型在留出集上的均方根误差约 4.19 mV，最大绝对差约 11.54 mV。 |
| [早期通道比较](data/adc/shared_raw_comparison.json) | 16 个电压点 | [比例候选](data/adc/channel_ratio_candidate.json) · [独立模型候选](data/adc/independent_vbus_candidate.json) |
| [分点与保存](data/summaries/adc.json) | 四点电压、三点电流 | [按键事件](data/adc/board/events.json) · [重启保留](data/adc/independent/retention.json) |

历史模型报告引用的《电压测试原始数据_含四点复测.csv》未在现有归档中找到。这里保留了复算摘要和原表的 SHA-256，无法从这些摘要还原每个原始窗口。

## 故障复现和双板空载检查

[12 月 19 日对照表](regression.csv) 按相同测试场景并排列出修正前后的主机模拟输出。以下各项未验证真实功率回路的响应时间。

| 模拟输入 | 修正前 | 当次修正后 |
| --- | --- | --- |
| PA1 采样归零 500 ms | 输出仍开 | 输出关闭，错误码 2 |
| 暂停轮询 100 ms | 通道 2 恢复后漏判超时 | 四种通道相位均关断 |
| 5.00 V PPS 调高一档 | 申请电流从 500 变成 1,000 mA | 维持 500 mA 请求，未测实际负载电流 |
| 已有合约但刷新超时 | 报告未检测到 PD | 仍显示 PD 和 3 个 PDO |
| 截止与过流同时发生 | 800 ms 后重新导通 | 保持关断 |

[零电压模拟](zero-bat.csv) 与 [12 月 20 日的 32 次空载快照](idle.csv) 分开保存。两板各记录 16 次，输出控制位始终为关。0001 启动偏置原始码为 0，放大读数为 18，自检未通过。0002 的对应读数为 196 和 1,640，电压匹配未通过。

![0002 空载电流波动及超出零点范围的样本](charts/idle-current.svg)

[0002 的 100 次空载采样](zero-current.csv) 中，快速电流读数为 −157 至 +72 mA，显示电流为 37 至 50 mA。快速读数有 8 次超出当时的 ±60 mA 启动零点范围。这组读数不能证明存在实际反向电流。

本目录仅发布数据、表格和用数据绘制的图。31 份台架 JSON 保留原字节，其他文件按电源功能提取，移除了本机路径、设备唯一标识及与测试无关的字段。
