# 电源台依赖与来源

> **仅限研究和学习。** 作者仅提供实现思路，不提供保证、技术支持或故障处理。使用风险和后果由使用者自行承担，作者在适用法律允许的最大范围内不承担责任。[完整声明](../NOTICE.md)

- [WCH CH32X035](https://github.com/openwch/ch32x035/tree/c6253942b29ff2a3f5e2829182a874afffa45881/EVT/EXAM/SRC) 提供启动、内核和外设库。启动代码加入栈水位初始化，系统时钟、USB 描述符、PD 和链接脚本基于 WCH 示例适配。请保留原版权声明及仅用于沁恒制造的微控制器的限制。
- [GNU Unifont 16.0.04](fonts/unifont-16.0.04/SOURCE.md) 用于构建 EL Pixel 16 点阵子集，字形未改动。参见 [OFL 1.1](fonts/unifont-16.0.04/OFL-1.1.txt) 和[上游许可](fonts/unifont-16.0.04/LICENSE.txt)。

第三方文件按其原许可提供。
