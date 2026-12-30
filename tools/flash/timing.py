"""刷机、换机和独立备份共用的单调时钟。计时记录不包含设备标识或操作内容。"""
import json
import time
from contextlib import nullcontext


def elapsed(seconds):
    tenths = int(max(seconds, 0) * 10)
    mins, rest = divmod(tenths, 600)
    hours, mins = divmod(mins, 60)
    return (f"{hours}:" if hours else "") + f"{mins:02d}:{rest//10:02d}.{rest%10}"


def operation(title, log, timer):
    # 调用方已启动计时时，复用它的起点和报告。独立调用也得到完整的阶段统计。
    return nullcontext(timer) if timer is not None else RunTimer(title, log)


class RunTimer:
    def __init__(self, title, log, notify=None):
        self.title, self.log, self.notify = title, log, notify
        self.folders = []
        self.stages = []
        self.name = None

    def __enter__(self):
        self.started = time.monotonic()
        return self

    def _close_stage(self, now, ok):
        if not self.name:
            return
        seconds = now - self.changed
        part = dict(stage=self.name, elapsed_ms=round(seconds*1000), ok=ok)
        detail = ""
        if ok and self.size:
            part["bytes"] = self.size
            if seconds >= 0.01:
                detail = f"   ·   {self.size/1024/seconds:,.1f} KiB/s"
        self.stages.append(part)
        self.log(self.name + ("完成" if ok else "未完成") + "   ·   用时 " + elapsed(seconds) + detail)

    def stage(self, name, size=0):
        now = time.monotonic()
        self._close_stage(now, True)
        self.name, self.size, self.changed = name, size, now
        if self.notify:
            self.notify((self.started, name, now, None))

    def __exit__(self, kind, exc, tb):
        end = time.monotonic()
        ok = kind is None
        self._close_stage(end, ok)
        total = end - self.started
        if self.notify:
            self.notify((self.started, self.name or self.title, getattr(self, "changed", self.started), end))
        self.log(self.title + ("完成" if ok else "未完成") + "   ·   总用时 " + elapsed(total))
        if not self.folders:
            return
        record = dict(operation=self.title, ok=ok, elapsed_ms=round(total*1000), stages=self.stages)
        for folder in self.folders:
            # 统计文件仅供参考，不能覆盖备份，写失败也不改变烧录或核验结果。
            try:
                with (folder / "timing.json").open("x", encoding="utf-8", newline="\n") as f:
                    json.dump(record, f, ensure_ascii=False, indent=2)
                    f.write("\n")
            except OSError:
                self.log("无法保存用时统计，请查看窗口记录。")
