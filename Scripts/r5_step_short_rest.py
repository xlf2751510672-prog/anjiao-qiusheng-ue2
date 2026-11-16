# R5 薄入口：短休（真实菜单按钮）。用法：python -X utf8 Scripts/mcp_call.py Scripts/r5_step_short_rest.py
import sys
import importlib
sys.path.insert(0, r"D:\Unreal Projects\Anjiao2\Scripts")
import r5_smoke_lib
importlib.reload(r5_smoke_lib)
r5_smoke_lib.run("short_rest")
