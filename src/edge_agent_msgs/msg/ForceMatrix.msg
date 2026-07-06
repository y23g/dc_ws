# 力觉阵列 16x16=256 通道 (IF-16, 手套→SPACE Box)
# 频率 100Hz (以接口清单v4为准; 频率冲突见 S02.1 协议文档 §1)
uint64 grtc_ts_ns       # GRTC 纳秒时间戳 (全系统唯一时间基准)
uint16[256] matrix      # 16x16 力觉阵列, 行优先(row-major)展平
uint32 seq              # 包序号, 用于丢包检测
