# -*- coding: utf-8 -*-
"""协议联调脚本（可选工具）：模拟一个房间节点验证主程序核心链路。

用法：先启动 envmonitor.exe（管理员自动登录、自动调节默认开启），再执行
    python tools/protocol_smoke_test.py --port 9527
脚本会验证：hello 注册、正常遥测、超温自动开/关风扇、光照联动开关灯、
重复 seq 被忽略、非法 JSON 与越界遥测被忽略。
"""
import argparse
import json
import socket
import time


class DeviceClient:
    def __init__(self, host, port):
        self.sock = socket.create_connection((host, port), timeout=5)
        self.sock.settimeout(0.3)
        self.buffer = b""

    def send(self, obj):
        payload = json.dumps(obj, ensure_ascii=False, separators=(",", ":")) + "\n"
        self.sock.sendall(payload.encode("utf-8"))

    def send_raw(self, text):
        self.sock.sendall(text.encode("utf-8"))

    def recv_json(self, timeout=2.0):
        deadline = time.time() + timeout
        while time.time() < deadline:
            if b"\n" in self.buffer:
                line, self.buffer = self.buffer.split(b"\n", 1)
                if line.strip():
                    return json.loads(line.decode("utf-8"))
            self.sock.settimeout(max(0.05, deadline - time.time()))
            try:
                chunk = self.sock.recv(4096)
            except socket.timeout:
                continue
            if not chunk:
                return None
            self.buffer += chunk
        return None

    def close(self):
        self.sock.close()


def now_ms():
    return int(time.time() * 1000)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=9527)
    parser.add_argument("--device", default="living")
    args = parser.parse_args()

    dev = args.device
    c = DeviceClient(args.host, args.port)

    def hello():
        c.send({"type": "hello", "device_id": dev, "seq": 1, "timestamp": now_ms(),
                "data": {"name": dev, "version": "smoke-test"}})

    def telemetry(seq, temp, hum=55.0, light=320.0):
        c.send({"type": "telemetry", "device_id": dev, "seq": seq, "timestamp": now_ms(),
                "data": {"temperature": temp, "humidity": hum, "light": light}})

    def expect_control(seq, command, on):
        frame = c.recv_json(2.0)
        assert frame is not None, "未收到期望的控制命令 %s on=%s" % (command, on)
        assert frame.get("type") == "control", "收到的不是 control：%r" % frame
        assert frame.get("device_id") == dev, "device_id 不匹配：%r" % frame
        assert frame.get("command") == command, "命令不符：%r" % frame
        assert frame.get("params", {}).get("on") is on, "参数不符：%r" % frame
        c.send({"type": "ack", "device_id": dev, "seq": frame["seq"], "timestamp": now_ms(),
                "command": command, "status": "ok", "detail": "smoke test ack"})
        print("PASS 收到控制命令 seq=%s %s on=%s 并应答" % (frame["seq"], command, on))
        return frame["seq"]

    hello()
    time.sleep(0.3)
    telemetry(1, 26.0, 55.0, 320.0)
    time.sleep(0.3)
    print("PASS 发送 hello 与正常遥测")

    telemetry(2, 35.0, 50.0, 300.0)
    seq_fan_on = expect_control(2, "set_fan", True)
    time.sleep(0.3)

    # 仍高于上限但风扇已开：不应重复下发
    telemetry(3, 31.0, 50.0, 300.0)
    unexpected = c.recv_json(0.8)
    assert unexpected is None, "31℃ 时不应重复下发命令：%r" % unexpected
    print("PASS 31℃ 未重复下发风扇命令")

    telemetry(4, 27.0, 50.0, 300.0)
    seq_fan_off = expect_control(4, "set_fan", False)
    assert seq_fan_off > seq_fan_on
    time.sleep(0.3)

    telemetry(5, 26.0, 55.0, 50.0)
    expect_control(5, "set_light", True)
    time.sleep(0.3)

    telemetry(6, 26.0, 55.0, 250.0)
    expect_control(6, "set_light", False)
    time.sleep(0.3)

    # 重复 seq：不应触发新命令、不应影响后续
    telemetry(6, 26.0, 55.0, 250.0)
    assert c.recv_json(0.8) is None, "重复 seq 不应产生控制命令"
    print("PASS 重复 seq 被忽略")

    c.send_raw("{not a json}\n")
    telemetry(7, 999.0, 50.0, 300.0)
    assert c.recv_json(0.8) is None, "非法 JSON / 越界遥测不应产生控制命令"
    print("PASS 非法 JSON 与越界遥测被忽略")

    c.send({"type": "heartbeat", "device_id": dev, "seq": 100, "timestamp": now_ms()})
    time.sleep(0.3)
    c.close()
    print("ALL PASS")


if __name__ == "__main__":
    main()
