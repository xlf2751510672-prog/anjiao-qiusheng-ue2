#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
mcp_call.py — Anjiao UE MCP 调用辅助（C5 临时工具；编辑器工具侧，用户 2026-11-14 授权自由使用）。
握手三步（initialize → Mcp-Session-Id → notifications/initialized），之后 call_tool / execute_python_code。
用法：python -X utf8 Scripts/mcp_call.py <python_file>   （在引擎内执行该文件的 Python 代码）
      python -X utf8 Scripts/mcp_call.py --wait          （仅等待编辑器 MCP 就绪）
"""
import json
import sys
import time
import urllib.request
import urllib.error

ENDPOINT = "http://127.0.0.1:8000/mcp"
HEADERS = {
    "Content-Type": "application/json",
    "Accept": "application/json, text/event-stream",
}


def post(payload, session=None, timeout=120):
    headers = dict(HEADERS)
    if session:
        headers["Mcp-Session-Id"] = session
    data = json.dumps(payload).encode("utf-8")
    req = urllib.request.Request(ENDPOINT, data=data, headers=headers, method="POST")
    resp = urllib.request.urlopen(req, timeout=timeout)
    sid = resp.headers.get("Mcp-Session-Id")
    body = resp.read().decode("utf-8", errors="replace")
    # SSE 或 JSON 两种响应格式都解析出 JSON-RPC 结果。
    result = None
    if body.strip().startswith("{"):
        result = json.loads(body)
    else:
        for line in body.splitlines():
            if line.startswith("data:"):
                chunk = line[5:].strip()
                if chunk and chunk != "[DONE]":
                    try:
                        result = json.loads(chunk)
                    except json.JSONDecodeError:
                        pass
    return sid, result, body


def handshake():
    sid, res, _ = post({
        "jsonrpc": "2.0", "id": 1, "method": "initialize",
        "params": {
            "protocolVersion": "2024-11-05",
            "capabilities": {},
            "clientInfo": {"name": "anjiao-c5", "version": "1.0"},
        },
    })
    if not sid:
        raise RuntimeError("握手未取到 Mcp-Session-Id")
    post({"jsonrpc": "2.0", "method": "notifications/initialized"}, session=sid)
    return sid


def wait_ready(max_wait=300):
    start = time.time()
    while time.time() - start < max_wait:
        try:
            sid = handshake()
            print(f"[mcp] 编辑器就绪，session={sid}")
            return sid
        except (urllib.error.URLError, ConnectionError, OSError, RuntimeError):
            time.sleep(5)
    raise RuntimeError(f"等待 {max_wait}s 编辑器 MCP 仍未就绪")


def execute_python(sid, code):
    _, res, raw = post({
        "jsonrpc": "2.0", "id": 2, "method": "tools/call",
        "params": {"name": "execute_python_code", "arguments": {"code": code}},
    }, session=sid, timeout=600)
    return res, raw


def call_tool(sid, name, arguments, timeout=600):
    _, res, raw = post({
        "jsonrpc": "2.0", "id": 3, "method": "tools/call",
        "params": {"name": name, "arguments": arguments},
    }, session=sid, timeout=timeout)
    return res, raw


def print_result(res, raw):
    if res and "result" in res:
        for item in res["result"].get("content", []):
            if item.get("type") == "text":
                print(item["text"])
        if res["result"].get("isError"):
            print("[mcp] 执行返回错误")
            return 1
    else:
        print(raw)
    return 0


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    if len(sys.argv) >= 2 and sys.argv[1] == "--wait":
        wait_ready()
        return 0
    if len(sys.argv) >= 2 and sys.argv[1] == "--list-toolsets":
        sid = wait_ready()
        res, raw = call_tool(sid, "list_toolsets", {})
        return print_result(res, raw)
    if len(sys.argv) >= 3 and sys.argv[1] == "--describe":
        sid = wait_ready()
        res, raw = call_tool(sid, "describe_toolset", {"toolset_name": sys.argv[2]})
        return print_result(res, raw)
    if len(sys.argv) >= 3 and sys.argv[1] == "--call":
        sid = wait_ready()
        args = json.loads(sys.argv[3]) if len(sys.argv) >= 4 else {}
        full = sys.argv[2]
        toolset = full.rsplit(".", 1)[0]  # 注册表全名
        short = full.rsplit(".", 1)[1]    # 短工具名
        try:
            res, raw = call_tool(sid, "call_tool", {"toolset_name": toolset, "tool_name": short, "arguments": args})
            return print_result(res, raw)
        except (ConnectionResetError, urllib.error.URLError, OSError) as e:
            # 异步长任务（如 RunTestsByFilter）可能在等待时断连，测试仍在后台跑；改读日志取结果。
            print("[mcp] 连接中断（异步任务可能仍在后台运行）：%s" % e)
            return 0
    if len(sys.argv) < 2:
        print("用法：mcp_call.py <python_file> | --wait | --list-toolsets | --describe <name> | --call <name> <json>")
        return 2
    sid = wait_ready()
    with open(sys.argv[1], "r", encoding="utf-8") as f:
        code = f.read()
    res, raw = execute_python(sid, code)
    return print_result(res, raw)


if __name__ == "__main__":
    sys.exit(main())