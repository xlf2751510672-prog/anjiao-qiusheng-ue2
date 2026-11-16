# R5 薄入口：攻击发射（单次注入；多次命中靠分次重复调用，间隔≥2s 门控）。
# 用法：python -X utf8 Scripts/mcp_call.py Scripts/r5_step_attack_burst.py
import sys
import importlib
sys.path.insert(0, r"D:\Unreal Projects\Anjiao2\Scripts")
import r5_smoke_lib
importlib.reload(r5_smoke_lib)
r5_smoke_lib.run("attack_fire")
