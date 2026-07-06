# 会话控制状态机当前态 (A01, 八态 FSM)
uint8 STATE_IDLE=0
uint8 STATE_INIT=1
uint8 STATE_CALIBRATING=2
uint8 STATE_READY=3
uint8 STATE_RECORDING=4
uint8 STATE_PAUSED=5
uint8 STATE_STOPPING=6
uint8 STATE_ERROR=7

string session_id       # 本地 UUID4 会话 ID (IF-09)
uint8 state            # 当前状态 (取上方 STATE_* 常量)
string operator_id     # 登录操作员 ID (IF-03 绑定)
string scene           # 场景标签, 如 "assembly_line_A"
uint64 start_ts_ns     # 会话起始 GRTC 时间戳
