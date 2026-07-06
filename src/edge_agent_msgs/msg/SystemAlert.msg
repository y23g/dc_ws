# 系统告警 (IF-35 设备断连 / IF-37 电量低 / S04 异常检测)
uint8 LEVEL_INFO=0
uint8 LEVEL_WARN=1
uint8 LEVEL_ERROR=2
uint8 LEVEL_CRITICAL=3

uint8 REASON_HEARTBEAT_TIMEOUT=0
uint8 REASON_USB_DISCONNECT=1
uint8 REASON_BATTERY_SWAP=2
uint8 REASON_BATTERY_LOW=3
uint8 REASON_SENSOR_FAIL=4
uint8 REASON_STORAGE_FULL=5
uint8 REASON_CLOCK_DRIFT=6
uint8 REASON_SD_EJECT=7
uint8 REASON_DEVICE_DISCONNECT=8
uint8 REASON_SELFTEST_FAIL=9

string device_id        # 触发告警的设备编号
uint8 level            # 告警级别 (取 LEVEL_* 常量)
uint8 reason           # 告警原因 (取 REASON_* 常量)
string message         # 人读描述
uint64 ts              # 告警时间戳 (GRTC ns)
