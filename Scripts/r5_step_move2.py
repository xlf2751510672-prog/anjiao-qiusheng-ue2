# R5 薄入口：移动第二段（+Y 持续注入）。用法：python -X utf8 Scripts/mcp_call.py Scripts/r5_step_move2.py
import sys
import importlib
sys.path.insert(0, r"D:\Unreal Projects\Anjiao2\Scripts")
import r5_smoke_lib
importlib.reload(r5_smoke_lib)
r5_smoke_lib.run("move2")
