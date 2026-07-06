# 三路麦克风 PCM 音频 (IF-14, GLASSES→SPACE Box)
# 1024 采样/chunk ≈ 21ms, 采样率 48000
uint64 grtc_ts_ns         # GRTC 纳秒时间戳 (chunk 起始)
float32[] samples         # channel-major 布局: ch0 全部样本, 紧接 ch1 ...
uint32 samples_per_channel # 每通道样本数 (samples.size == channels * samples_per_channel)
uint32 sample_rate        # 采样率 Hz (默认 48000)
uint8 channels            # 通道数 (默认 3)
