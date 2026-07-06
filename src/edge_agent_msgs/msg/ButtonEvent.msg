# SPACE Box 物理按键事件 (A05, 5键操作)
uint8 EVENT_SHORT_PRESS=0
uint8 EVENT_LONG_PRESS=1
uint8 EVENT_COMBO=2

uint8 button_id         # 按键编号 (上/下/确认/开始/停止)
uint8 event_type       # 事件类型 (取 EVENT_* 常量)
uint64 ts              # 事件时间戳 (GRTC ns)
