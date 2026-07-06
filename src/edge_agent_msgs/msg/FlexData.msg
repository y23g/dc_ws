# 弯曲传感 10 通道 (IF-17, 手套→SPACE Box)
# 频率 200Hz
uint64 grtc_ts_ns       # GRTC 纳秒时间戳
uint16[10] channels     # 10 路弯曲传感原始值
uint32 seq              # 包序号, 用于丢包检测
