"""赛博盒子 USB 向导。选择界面只枚举设备，明确确认后才打开所选端口。"""
import json
import os
from pathlib import Path
import queue
import re
import threading
import time
import tkinter as tk
from tkinter import filedialog, messagebox, simpledialog, ttk

import device
import firmware
import transfer
from timing import RunTimer, elapsed

ROOT = Path(__file__).resolve().parents[2]
SETTINGS = ROOT / ".local" / "flash-wizard.json"
NAVY, TEAL, INK, MUTED = "#113044", "#006d63", "#173548", "#496577"
FONT = "Microsoft YaHei UI"
NATIVE = ("ASR 离线语音（含模型）", "网络电台", "日期时间", "TTS 语音合成")


def preferences():
    try:
        obj = json.loads(SETTINGS.read_text(encoding="utf-8"))
        aliases = {device._serial(k): v for k, v in obj["aliases"].items() if isinstance(v, str)}
        return aliases, str(obj["backup"])
    except (AttributeError, ValueError, OSError, KeyError, TypeError):
        return {}, str(Path.home() / "CyberBox-Backups")


def candidates():
    # 不探测 USB 转串口或其他未知外设。
    return [d for d in device.list_devices() if (d.vid, d.pid) == (0x303A, 0x1001)
            and re.fullmatch("[0-9A-F]{12}", device._serial(d.serial))]


class Wizard:
    def __init__(self, root, mode):
        self.root, self.moving = root, mode == "transfer"
        self.title = "一键换机" if self.moving else "一键刷机"
        self.aliases, self.backup = preferences()
        self.busy = False
        self.events = queue.Queue()
        self.network = tk.BooleanVar(value=True)
        root.title("赛博盒子  ·  " + self.title)
        root.protocol("WM_DELETE_WINDOW", self.close)
        root.option_add("*Font", (FONT, 10))
        root.option_add("*TCombobox*Listbox.font", (FONT, 10))
        style = ttk.Style(root)
        style.theme_use("clam")
        style.configure(".", font=(FONT, 10), foreground=INK, background="white")
        style.configure("TButton", background="#e8f1f3", borderwidth=0, padding=(11, 7))
        style.map("TButton", background=[("active", "#d6e8ed")])
        style.configure("TCombobox", padding=6)
        style.map("TCombobox", fieldbackground=[("readonly", "#f5f9fb")],
                  selectbackground=[("readonly", "#f5f9fb")], selectforeground=[("readonly", INK)])
        for name in ("TRadiobutton", "TCheckbutton"):
            style.map(name, background=[("active", "#f1f9f7")])
        style.configure("Run.TButton", foreground="white", background=TEAL,
                        font=(FONT, 10, "bold"), padding=(20, 10))
        style.map("Run.TButton", background=[("disabled", "#9bb1b2"), ("active", "#005c53")])
        style.configure("Horizontal.TProgressbar", background=TEAL, troughcolor="#e8eff2")
        head = tk.Frame(root, bg=NAVY, padx=23, pady=15)
        head.pack(fill="x")
        tk.Label(head, text="赛博盒子   /   " + self.title, font=(FONT, 15, "bold"),
                 bg=NAVY, fg="white").pack(side="left")
        tk.Label(head, text="小智 S3    ·    N16R8    ·    1.54 英寸", bg=NAVY,
                 fg="#b9e3df").pack(side="right")
        self.body = ttk.Frame(root, padding=(24, 14, 24, 18))
        self.body.pack(fill="both", expand=True)
        self.form()
        root.update_idletasks()
        w, h = root.winfo_reqwidth(), root.winfo_reqheight()
        root.minsize(w, h)
        root.geometry(f"{w}x{h}+{max(0, (root.winfo_screenwidth()-w)//2)}+"
                      f"{max(0, (root.winfo_screenheight()-h)//2-32)}")

    def close(self):
        if self.busy:
            messagebox.showinfo("任务进行中", "正在读写或校验。请保留 USB 连接，等待任务结束。")
        else:
            self.root.destroy()

    def remember(self):
        try:
            SETTINGS.parent.mkdir(parents=True, exist_ok=True)
            SETTINGS.write_text(json.dumps({"aliases": self.aliases, "backup": self.backup},
                                           ensure_ascii=False, indent=2), encoding="utf-8")
        except OSError:
            messagebox.showwarning("本机偏好未保存", "无法保存别名与目录，本次仍可继续。")

    def clear(self):
        for child in self.body.winfo_children():
            child.destroy()

    def row(self, pady=4):
        frame = ttk.Frame(self.body)
        frame.pack(fill="x", pady=pady)
        return frame

    def label(self, title):
        ttk.Label(self.body, text=title, foreground=TEAL,
                  font=(FONT, 11, "bold")).pack(anchor="w", pady=(6, 2))

    def select_row(self, button, action):
        line = self.row()
        select = ttk.Combobox(line, state="readonly", width=54)
        select.pack(side="left", fill="x", expand=True)
        ttk.Button(line, text=button, command=action, width=10).pack(side="right", padx=(10, 0))
        return select

    def form(self):
        self.clear()
        self.fw = None
        self.mode = tk.StringVar(value="upgrade")
        self.expand = tk.BooleanVar(value=False)
        self.dry = tk.BooleanVar(value=False)
        if self.moving:
            self.label("01    从哪台复制  ·  A 源机")
            self.source = self.select_row("设置别名", lambda: self.rename(self.source))
            self.source.bind("<<ComboboxSelected>>", self.update_targets)
            self.label("02    覆盖哪台  ·  B 目标机")
        else:
            self.label("01    选择正式固件 ZIP")
            self.package = self.select_row("浏览文件", self.browse)
            self.package.bind("<<ComboboxSelected>>", self.pick)
            self.info = ttk.Label(self.body, foreground=MUTED, wraplength="420p")
            self.info.pack(anchor="w")
            self.paths = firmware.packages_in(ROOT)
            self.label("02    选择要刷入的设备")
        self.target = self.select_row("设置别名", lambda: self.rename(self.target))
        self.target.bind("<<ComboboxSelected>>", self.update)
        tools = self.row()
        self.count = ttk.Label(tools, foreground=MUTED)
        self.count.pack(side="left")
        ttk.Button(tools, text="刷新设备", command=self.refresh, width=10).pack(side="right")
        self.label("03    " + ("迁移范围" if self.moving else "安装方式"))
        options = self.row()
        if self.moving:
            ttk.Checkbutton(options, text="同步 A 的家庭 Wi-Fi", variable=self.network,
                            command=self.update).pack(side="left")
        else:
            for key, caption in (("upgrade", "保留升级"), ("factory", "清除安装")):
                ttk.Radiobutton(options, text=caption, variable=self.mode, value=key,
                                command=self.update).pack(side="left", padx=(0, 18))
            self.extra = ttk.Checkbutton(options, text="额外预装 5 个 Lua 玩法", variable=self.expand,
                                         command=self.update)
            self.extra.pack(side="left")
            native = self.row()
            ttk.Label(native, text="预装并自启", foreground=MUTED).pack(side="left", padx=(0, 14))
            self.preinstall = []
            for label in NATIVE:
                enabled = tk.BooleanVar(value=False)
                check = ttk.Checkbutton(native, text=label, variable=enabled)
                check.pack(side="left", padx=(0, 10))
                self.preinstall.append((enabled, check))
        self.hint = ttk.Label(self.body, wraplength="420p", foreground=MUTED, justify="left")
        self.hint.pack(anchor="w", pady=(0, 6))
        self.label("04    本机备份目录  ·  请勿公开")
        path = self.row()
        self.location = ttk.Entry(path, width=54, state="readonly")
        self.location.pack(side="left", fill="x", expand=True, ipady=5)
        ttk.Button(path, text="更改目录", command=self.folder, width=10).pack(side="right", padx=(10, 0))
        self.show_folder()
        ttk.Separator(self.body).pack(fill="x", pady=10)
        bottom = self.row()
        ttk.Checkbutton(bottom, text="只读演练（仍会备份和重启）", variable=self.dry,
                        command=self.update).pack(side="left")
        self.start = ttk.Button(bottom, style="Run.TButton", command=self.confirm)
        self.start.pack(side="right")
        if not self.moving:
            self.pick()
        self.refresh()

    def browse(self):
        path = filedialog.askopenfilename(title="选择项目正式固件", filetypes=[("赛博盒子 ZIP", "*.zip")])
        if path:
            self.paths.insert(0, Path(path))
            self.package.set("")
            self.pick()

    def pick(self, event=None):
        index = max(0, self.package.current()) if event else 0
        self.package["values"] = [p.name if p.parent == ROOT / "packages/firmware" else str(p)
                                  for p in self.paths]
        self.fw = None
        self.mode.set("upgrade")
        self.expand.set(False)
        if self.paths:
            self.package.current(index)
            try:
                self.fw = f = firmware.inspect_package(self.paths[index])
                kind = "有声" if f.hardware == "s3-speaker" else "无声"
                self.info.configure(text=f"小智 {kind}版    ·    应用 {f.app_size/1048576:.2f} MiB"
                                         f"    ·    {f.theme_count} 个预装玩法    ·    布局 {f.layout}")
            except (OSError, ValueError) as e:
                self.info.configure(text=str(e))
        else:
            self.info.configure(text="未找到正式固件，请选择 packages/firmware 下的 ZIP。")
        self.update()

    def name(self, d):
        return f"{self.aliases.get(device._serial(d.serial), '未命名设备')}    /    {d.port}    /    {d.serial}"

    def rename(self, box):
        if box.current() < 0:
            messagebox.showinfo(self.title, "请先选择一台设备。")
            return
        d = (self.targets if box is self.target else self.devices)[box.current()]
        key = device._serial(d.serial)
        alias = simpledialog.askstring("本机别名", f"{d.port}  ·  {d.serial}\n别名仅保存在本机，留空可移除。",
                                       initialvalue=self.aliases.get(key, ""))
        if alias is None:
            return
        self.aliases[key] = " ".join(alias.split())[:18] or "未命名设备"
        self.remember()
        for selector, items in [(self.target, self.targets)] + (
                [(self.source, self.devices)] if self.moving else []):
            old = selector.current()
            selector["values"] = [self.name(item) for item in items]
            if old >= 0:
                selector.current(old)

    def refresh(self):
        try:
            self.devices = candidates()
        except Exception as e:
            self.devices = []
            messagebox.showerror("无法枚举端口", str(e))
        self.count.configure(text=f"发现 {len(self.devices)} 个原生 USB 接口。请按设备别名或序列号核对。")
        if self.moving:
            self.source.set("")
            self.source["values"] = [self.name(d) for d in self.devices]
        self.update_targets()

    def update_targets(self, event=None):
        i = self.source.current() if self.moving else -1
        self.targets = [d for d in self.devices if i < 0 or
                        device._serial(d.serial) != device._serial(self.devices[i].serial)]
        self.target.set("")
        self.target["values"] = [self.name(d) for d in self.targets]
        self.update()

    def update(self, event=None):
        valid = self.target.current() >= 0
        if self.moving:
            valid = valid and self.source.current() >= 0
            hint = ("A 只读，B 将被覆盖。复制固件、玩法、音频、留言、闹钟和已保存的设置。\n"
                    "B 保留独立身份，离线 ASR 无需配对。" +
                    ("A 有家庭网络时一并迁移。" if self.network.get() else "仅保留 B 兼容的家庭网络。"))
        else:
            valid = valid and self.fw is not None
            factory = self.mode.get() == "factory"
            expandable = factory and self.fw and self.fw.can_expand
            if not expandable:
                self.expand.set(False)
            self.extra.configure(state="normal" if expandable else "disabled")
            for i, (enabled, check) in enumerate(self.preinstall):
                selectable = factory and self.fw and i < self.fw.native_count
                check.configure(state="normal" if selectable else "disabled")
                if not selectable:
                    enabled.set(False)
            n = self.fw.theme_count if self.fw else 0
            hint = (f"将清空全部原数据，安装所选固件及 {n + 5*self.expand.get()} 个玩法。\n"
                    "适合首次安装或重装。后续需要重新设置家庭网络。" if factory else
                    "更新应用及必要的配套插件，保留玩法、音频、留言和设置。\n"
                    "适合同机型的赛博盒子。固定资源或布局不兼容时停止，不自动清除。")
        self.hint.configure(text=hint)
        self.start.configure(text="开始只读演练" if self.dry.get() else "开始" + self.title[2:],
                             state="normal" if valid else "disabled")

    def folder(self):
        selected = filedialog.askdirectory(title="选择 Git 仓库以外的本地目录", initialdir=self.backup)
        if selected:
            self.backup = str(Path(selected))
            self.remember()
            self.show_folder()

    def show_folder(self):
        self.location.configure(state="normal")
        self.location.delete(0, "end")
        self.location.insert(0, self.backup)
        self.location.configure(state="readonly")

    def confirm(self):
        if self.busy or self.target.current() < 0:
            return
        target = self.targets[self.target.current()]
        src = None
        dry, network, expand = self.dry.get(), self.network.get(), self.expand.get()
        mode, fw, backup = self.mode.get(), self.fw, Path(self.backup)
        if self.moving:
            if self.source.current() < 0:
                return
            src = self.devices[self.source.current()]
            description = f"A  源机（只读）    {self.name(src)}\nB  目标机    {self.name(target)}"
            warning = "覆盖 B 的固件与应用数据。" + ("复制 A 已保存的家庭 Wi-Fi。" if network else "不复制家庭 Wi-Fi。")
            warning += "\nB 原为其他系统时，旧配对和旧网络配置将丢失。"
        elif fw:
            description = f"{fw.path.name}\n目标机    {self.name(target)}"
            chosen = tuple(i for i, (enabled, _) in enumerate(self.preinstall) if enabled.get())
            warning = ("清空目标机，安装所选固件及 " + str(fw.theme_count + 5*expand) + " 个玩法。"
                       if mode == "factory" else "保留数据，更新应用及必要的配套插件。")
            if chosen:
                warning += "\n预装并自启 " + "、".join(NATIVE[i] for i in chosen)
            elif mode == "upgrade" and fw.native_count >= 3:
                warning += "\n首次从双槽或更早版本迁入时安装日期时间，保留闹钟。"
                if fw.native_count == 3:
                    warning += "\n旧版 Wi-Fi 探人不随固件升级，可在升级后按需安装扩展插件。"
        else:
            return
        if dry:
            warning = "只读演练。备份并验证以下方案，本次不写入设备。\n" + warning
        if not messagebox.askokcancel("确认只读演练" if dry else "请再次核对目标机",
                f"{description}\n\n{warning}\n将重启并备份所选设备。请保持连接，完成前不要断电。"
                "\n\n确认所选硬件均为小智 1.54 英寸 ST7789、N16R8，屏幕及音频接线兼容？",
                icon="warning", default="cancel"):
            return
        self.busy = True
        self.clear()
        self.label(description)
        self.status = ttk.Label(self.body, text=warning, wraplength="420p")
        self.status.pack(fill="x", pady=10)
        stats = self.row()
        self.stage_time = ttk.Label(stats, text="正在准备", foreground=MUTED)
        self.stage_time.pack(side="left")
        self.total_time = ttk.Label(stats, text="已用时  00:00.0", foreground=TEAL, font=(FONT, 10, "bold"))
        self.total_time.pack(side="right")
        self.clock = None
        self.progress = ttk.Progressbar(self.body, mode="determinate", maximum=100)
        self.progress.pack(fill="x", pady=8)
        self.log = tk.Text(self.body, height=8, width=34, font=(FONT, 10), wrap="char",
                           bg="#f2f7fa", fg=INK, relief="flat", padx=10, pady=8, state="disabled")
        self.log.pack(fill="both", expand=True, pady=8)
        self.footer = self.row()
        self.back = ttk.Button(self.footer, text="返回选择", command=self.form, state="disabled")
        self.back.pack(side="right")

        def work():
            def report(text):
                self.events.put(("log", text))

            def percent(value):
                self.events.put(("bar", value))
            try:
                title = self.title + (" · 只读演练" if dry else "")
                with RunTimer(title, report, lambda state: self.events.put(("clock", state))) as clock:
                    if src:
                        transfer.migrate(src, target, backup, report, percent,
                                         copy_network=network, dry_run=dry, timer=clock)
                    else:
                        clock.stage("准备固件")
                        plan = firmware.make_plan(fw, mode, expand, preinstall=chosen)
                        device.flash(target, plan, backup, report, percent, dry_run=dry, timer=clock)
            except Exception as e:
                self.events.put(("error", str(e)))
            else:
                self.events.put(("done", "只读演练通过，设备未写入。" if dry else self.title + "完成，校验通过。"))

        threading.Thread(target=work, daemon=False).start()
        self.root.after(80, self.poll)

    def tick(self):
        if self.clock:
            start, name, changed, end = self.clock
            now = time.monotonic() if end is None else end
            self.stage_time.configure(text=f"{name}   ·   {elapsed(now - changed)}")
            prefix = "已用时" if end is None else "总用时"
            self.total_time.configure(text=prefix + "  " + elapsed(now - start))

    def poll(self):
        while True:
            try:
                key, value = self.events.get_nowait()
            except queue.Empty:
                self.tick()
                self.root.after(100, self.poll)
                return
            if key == "clock":
                self.clock = value
                self.tick()
                continue
            if key == "bar":
                self.progress["value"] = value
                continue
            self.log.configure(state="normal")
            self.log.insert("end", value + "\n\n")
            self.log.see("end")
            self.log.configure(state="disabled")
            if key in ("error", "done"):
                self.busy = False
                self.status.configure(text=value if key == "done" else "任务未完成，请查看下方记录。",
                                      foreground=TEAL if key == "done" else "#ac321e")
                self.back.configure(state="normal")
                if os.name == "nt" and Path(self.backup).is_dir():
                    ttk.Button(self.footer, text="打开备份目录",
                               command=lambda: os.startfile(os.path.abspath(self.backup))).pack(side="left")
                return
