# 设备状态 / 心跳快照 (IF-29 上云取子集 + S11 本地监控)
string device_id        # 设备编号
uint8 battery_pct       # 电量 %
float32 storage_free_gb # 存储剩余 GB (TF卡主, eMMC溢出)
uint8 signal_quality    # 传感器信号质量 0~100
int64 clock_drift_ns    # 时钟同步偏移 ns (相对 GRTC 主时钟)
uint8 cpu_pct           # CPU 使用率 % (S11)
uint8 mem_pct           # 内存使用率 % (S11)
int8 temp_c             # 温度 °C
uint64 ts               # 上报时间戳 (GRTC ns)
