# R5 薄入口：长休尝试（床铺材料不足被挡=已知报告项）。用法：python -X utf8 Scripts/mcp_call.py Scripts/r5_step_long_rest.py
import sys
import importlib
sys.path.insert(0, r"D:\Unreal Projects\Anjiao2\Scripts")
import r5_smoke_lib
importlib.reload(r5_smoke_lib)
r5_smoke_lib.run("long_rest")
