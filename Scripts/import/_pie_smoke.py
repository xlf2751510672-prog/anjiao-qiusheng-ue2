import unreal
import time

# PIE 冒烟：真实表全链装配（GameInstance.Init → AssembleProcess；GameMode.InitGame → AssembleWorld）。
if unreal.WidgetService.is_pie_running():
    unreal.WidgetService.stop_pie()
    time.sleep(2)

unreal.WidgetService.start_pie()
time.sleep(8)
running = unreal.WidgetService.is_pie_running()
print("PIE_RUNNING:", running)
unreal.WidgetService.stop_pie()
time.sleep(2)
print("PIE_SMOKE_DONE")
