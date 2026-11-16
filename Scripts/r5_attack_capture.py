# R5 攻击动作连拍：注入攻击后 0.35s 截帧（槽蒙太奇约 1s，窗口内捕获挥击姿态）。
# 用法：python -X utf8 Scripts/r5_attack_capture.py <out.png>
import sys
import os
import base64

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__))))
import mcp_call

out = sys.argv[1] if len(sys.argv) > 1 else "Saved/r5_attack_anim.png"
sid = mcp_call.wait_ready()
code = (
    "import sys, time, importlib\n"
    "sys.path.insert(0, r'D:\\Unreal Projects\\Anjiao2\\Scripts')\n"
    "import r5_smoke_lib\n"
    "importlib.reload(r5_smoke_lib)\n"
    "w = r5_smoke_lib.pie_world()\n"
    "print('HP_BEFORE:', r5_smoke_lib.dummy_hp(w))\n"
    "print('INJECT:', r5_smoke_lib.inject(r5_smoke_lib.IA_ATTACK))\n"
    "time.sleep(0.35)\n"
    "print('ATTACK_ANIM_FRAME_READY')\n"
)
res, raw = mcp_call.execute_python(sid, code)
mcp_call.print_result(res, raw)
res2, raw2 = mcp_call.call_tool(sid, "capture_image", {"source": "game"})
if res2 and "result" in res2:
    for item in res2["result"].get("content", []):
        if item.get("type") == "image" and item.get("data"):
            with open(out, "wb") as f:
                f.write(base64.b64decode(item["data"]))
            print("CAPTURE_SAVED:", out)
