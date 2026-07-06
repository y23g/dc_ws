#!/usr/bin/env python3
# Copyright 2026 Zing1 Kit Project. SPDX-License-Identifier: LicenseRef-Proprietary
"""S02.1 数据契约一致性自检 / msg ↔ avsc field & type parity.

对每个上云 Topic, 校验 ROS2 .msg 的字段集合与字段类型, 与 Confluent Schema
Registry 用的 .avsc 一一对应。ROS2 常量字段 (含 '=') 不参与比对。

退出码 0 = 全部一致; 非 0 = 存在不一致 (打印明细)。
"""
from __future__ import annotations

import json
import re
import sys
from pathlib import Path

PKG = Path(__file__).resolve().parent.parent

# 仅校验上云 Topic; 纯盒子内控制消息 (ButtonEvent/SystemAlert/ClockSync) 为 ROS2-only。
PAIRS = [
    "ForceMatrix",
    "FlexData",
    "AudioData",
    "Annotation",
    "SessionState",
    "DeviceStatus",
]

# ROS2 基础类型 → 期望 Avro 类型 (数组在外层单独处理)。
ROS_TO_AVRO = {
    "bool": "boolean",
    "int8": "int", "uint8": "int",
    "int16": "int", "uint16": "int",
    "int32": "int", "uint32": "long",   # uint32 超出 int32 范围, 用 long
    "int64": "long", "uint64": "long",
    "float32": "float", "float64": "double",
    "string": "string",
}


def parse_msg(path: Path) -> dict[str, str]:
    """返回 {字段名: avro期望类型}; 跳过注释/空行/常量(含'=')。"""
    fields: dict[str, str] = {}
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.split("#", 1)[0].strip()
        if not line or "=" in line:
            continue
        m = re.match(r"^([A-Za-z0-9_/]+)(\[[0-9]*\])?\s+([A-Za-z0-9_]+)$", line)
        if not m:
            print(f"  ! 无法解析行: {raw!r}")
            continue
        base, arr, name = m.group(1), m.group(2), m.group(3)
        avro = ROS_TO_AVRO.get(base)
        if avro is None:
            print(f"  ! 未知 ROS 类型 {base} (字段 {name})")
            avro = "UNKNOWN"
        fields[name] = f"array<{avro}>" if arr is not None else avro
    return fields


def parse_avsc(path: Path) -> dict[str, str]:
    """返回 {字段名: 归一化类型}。"""
    spec = json.loads(path.read_text(encoding="utf-8"))
    out: dict[str, str] = {}
    for f in spec["fields"]:
        t = f["type"]
        if isinstance(t, dict) and t.get("type") == "array":
            out[f["name"]] = f"array<{t['items']}>"
        else:
            out[f["name"]] = t
    return out


def main() -> int:
    errors = 0
    for name in PAIRS:
        msg_path = PKG / "msg" / f"{name}.msg"
        avsc_path = PKG / "schema" / f"{name}.avsc"
        if not msg_path.exists() or not avsc_path.exists():
            print(f"[FAIL] {name}: 缺少 {msg_path.name} 或 {avsc_path.name}")
            errors += 1
            continue
        mf, af = parse_msg(msg_path), parse_avsc(avsc_path)
        if mf.keys() != af.keys():
            print(f"[FAIL] {name}: 字段集合不一致")
            print(f"       仅 msg : {sorted(mf.keys() - af.keys())}")
            print(f"       仅 avsc: {sorted(af.keys() - mf.keys())}")
            errors += 1
            continue
        mism = {k: (mf[k], af[k]) for k in mf if mf[k] != af[k]}
        if mism:
            print(f"[FAIL] {name}: 类型不一致 {mism}")
            errors += 1
            continue
        print(f"[ OK ] {name}: {len(mf)} 字段一致")
    print(f"\n共 {len(PAIRS)} 对, 失败 {errors} 对")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
