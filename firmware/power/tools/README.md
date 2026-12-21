# 电源台界面资源

> **仅限研究和学习。** 作者仅提供实现思路，不提供保证、技术支持或故障处理。使用风险和后果由使用者自行承担，作者在适用法律允许的最大范围内不承担责任。[完整声明](../NOTICE.md)

[glyphs.py](glyphs.py) 从当前配置的界面文字提取字符，读取 GNU Unifont 和 [icons.json](icons.json) 里的电源、扫描、设置图标，生成构建目录里的 `ui_glyphs.h`。[build.py](../build.py) 会自动调用。
