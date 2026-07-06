# 时钟同步状态 (S01, PTP + GRTC; 由 time_sync 节点 1Hz 发布)
uint8 master_id         # 主节点编号 (GLASSES 为 GRTC 主时钟)
uint64 grtc_ts_ns       # 当前 GRTC 时间戳
int64 offset_ns         # 相对主时钟偏移 ns
int32 drift_ppm         # 时钟漂移 ppm
bool in_sync            # 是否同步达标 (|offset_ns| < 1_000_000, 即 <1ms)
