# 用户行为 / 系统事件打点 (A04, MCAP /annotation Topic)
string session_id       # 所属会话 ID
uint64 ts_ns            # GRTC 纳秒时间戳 (与传感器帧对齐)
string label           # 事件标签
float32 confidence     # 置信度 0.0~1.0 (人工打点=1.0)
string annotator_id    # 打点来源 (操作员ID / 系统模块名)
