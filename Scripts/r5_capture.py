# R5 截图辅助：调顶层 capture_image（source=game 含 UMG HUD），把返回 PNG 落盘。
# 用法：python -X utf8 Scripts/r5_capture.py <out.png>
import base64
import sys
import os

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__))))
import mcp_call

out = sys.argv[1] if len(sys.argv) > 1 else "r5_capture.png"
sid = mcp_call.wait_ready()
res, raw = mcp_call.call_tool(sid, "capture_image", {"source": "game"})
if not res or "result" not in res:
    print("CAPTURE_FAIL:", raw[:500])
    sys.exit(1)
saved = False
for item in res["result"].get("content", []):
    t = item.get("type")
    if t == "image":
        data = item.get("data")
        if data:
            with open(out, "wb") as f:
                f.write(base64.b64decode(data))
            print("CAPTURE_SAVED:", out)
            saved = True
    elif t == "text":
        print("CAPTURE_TEXT:", item.get("text", "")[:300])
if not saved:
    print("CAPTURE_NO_IMAGE")
    sys.exit(1)
