import json
import os
import subprocess
import tkinter as tk
from tkinter import filedialog, messagebox, simpledialog, ttk


class Backend:
    def __init__(self, exe_path):
        if not os.path.exists(exe_path):
            raise FileNotFoundError("Не найден " + exe_path)

        flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
        self.proc = subprocess.Popen(
            [exe_path, "--backend"],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            encoding="utf-8",
            errors="replace",
            bufsize=1,
            creationflags=flags
        )

    def _read_resp(self):
        if self.proc.poll() is not None:
            raise RuntimeError("Бэкенд упал: " + self.proc.stderr.read())
        line = self.proc.stdout.readline()
        if not line:
            raise RuntimeError("Нет ответа от бэкенда")
        return json.loads(line)

    def send(self, text):
        self.proc.stdin.write(text + "\n")
        self.proc.stdin.flush()
        return self._read_resp()

    def compile(self, code):
        lines = code.replace("\r\n", "\n").split("\n")
        self.proc.stdin.write(f"COMPILE {len(lines)}\n")
        for line in lines:
            self.proc.stdin.write(line + "\n")
        self.proc.stdin.flush()
        return self._read_resp()

    def step(self):
        return self.send("STEP")

    def run(self):
        return self.send("RUN")

    def send_input(self, val):
        return self.send("INPUT " + val)

    def set_bps(self, addrs):
        s = " ".join(str(a) for a in sorted(addrs))
        return self.send("SET_BPS " + s)

    def set_var(self, name, val):
        return self.send(f"SET_VAR {name} {val}")

    def reset(self):
        return self.send("RESET")

    def close(self):
        if self.proc and self.proc.poll() is None:
            try:
                self.proc.stdin.write("QUIT\n")
                self.proc.stdin.flush()
                self.proc.wait(timeout=1)
            except Exception:
                self.proc.kill()


class App(tk.Tk):
    def __init__(self, exe_path):
        super().__init__()
        self.title("NikiScript IDE")
        self.geometry("1200x740")
        self.minsize(900, 550)

        self.cur_file = None
        self.compiled = False
        self.poliz = []
        self.breakpoints = set()
        self.cur_pos = 0

        try:
            self.backend = Backend(exe_path)
        except Exception as e:
            messagebox.showerror("Ошибка", str(e))
            self.destroy()
            return

        self.init_ui()
        self.load_sample()

        self.bind("<Control-o>", lambda e: self.open_file())
        self.bind("<Control-s>", lambda e: self.save_file())
        self.bind("<F5>", lambda e: self.compile_code())
        self.bind("<F9>", lambda e: self.run_code())
        self.bind("<F10>", lambda e: self.step_code())
        self.protocol("WM_DELETE_WINDOW", self.on_close)

    def init_ui(self):
        # кнопки сверху
        top = ttk.Frame(self, padding=(8, 6))
        top.pack(side=tk.TOP, fill=tk.X)

        ttk.Button(top, text="Открыть", command=self.open_file).pack(side=tk.LEFT, padx=2)
        ttk.Button(top, text="Сохранить", command=self.save_file).pack(side=tk.LEFT, padx=2)
        ttk.Button(top, text="Сохранить как...", command=self.save_as).pack(side=tk.LEFT, padx=2)

        ttk.Separator(top, orient=tk.VERTICAL).pack(side=tk.LEFT, fill=tk.Y, padx=8)

        ttk.Button(top, text="Скомпилировать (F5)", command=self.compile_code).pack(side=tk.LEFT, padx=2)
        ttk.Button(top, text="Запуск (F9)", command=self.run_code).pack(side=tk.LEFT, padx=2)
        ttk.Button(top, text="Шаг (F10)", command=self.step_code).pack(side=tk.LEFT, padx=2)
        ttk.Button(top, text="Сброс", command=self.reset_code).pack(side=tk.LEFT, padx=2)

        self.status_lbl = tk.StringVar(value="Статус: Не скомпилировано")
        ttk.Label(top, textvariable=self.status_lbl, font=("Segoe UI", 9, "bold")).pack(side=tk.RIGHT, padx=6)

        self.main_pane = tk.PanedWindow(self, orient=tk.HORIZONTAL, sashwidth=5, bg="#d0d0d0")
        self.main_pane.pack(fill=tk.BOTH, expand=True, padx=6, pady=(0, 6))

        # левая панель - код и консоль
        left = tk.PanedWindow(self.main_pane, orient=tk.VERTICAL, sashwidth=5, bg="#d0d0d0")
        self.main_pane.add(left, width=500)

        ed_box = ttk.LabelFrame(left, text="Исходный код", padding=4)
        left.add(ed_box, height=460)

        self.line_nums = tk.Text(
            ed_box, width=4, padx=4, takefocus=0, border=0,
            bg="#f0f0f0", fg="#666666", state=tk.DISABLED, font=("Consolas", 11)
        )
        self.line_nums.tag_configure("bp", background="#ffcccc", foreground="#a00000")
        self.line_nums.pack(side=tk.LEFT, fill=tk.Y)
        self.line_nums.bind("<Button-1>", self.on_line_num_click)

        ed_scroll = ttk.Scrollbar(ed_box, orient=tk.VERTICAL)
        ed_scroll.pack(side=tk.RIGHT, fill=tk.Y)

        self.editor = tk.Text(
            ed_box, wrap=tk.NONE, undo=True,
            font=("Consolas", 11), yscrollcommand=self.on_editor_scroll
        )
        self.editor.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        ed_scroll.config(command=self.on_bar_scroll)

        self.editor.tag_configure("err_line", background="#ffd6d6")
        self.editor.tag_configure("cur_line", background="#d9ecff")
        self.editor.bind("<KeyRelease>", self.on_code_edit)
        self.editor.bind("<ButtonRelease-1>", lambda e: self.update_lines())
        self.editor.bind("<MouseWheel>", lambda e: self.after(1, self.update_lines))

        con_box = ttk.LabelFrame(left, text="Вывод и ошибки", padding=4)
        left.add(con_box, height=180)

        con_scroll = ttk.Scrollbar(con_box, orient=tk.VERTICAL)
        con_scroll.pack(side=tk.RIGHT, fill=tk.Y)

        self.console = tk.Text(
            con_box, height=8, state=tk.DISABLED, font=("Consolas", 10),
            bg="#1e1e1e", fg="#e6e6e6", yscrollcommand=con_scroll.set
        )
        self.console.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        con_scroll.config(command=self.console.yview)

        self.console.tag_configure("err", foreground="#ff6b6b")
        self.console.tag_configure("ok", foreground="#7bed9f")
        self.console.tag_configure("info", foreground="#70a1ff")

        # средняя панель - ПОЛИЗ
        poliz_box = ttk.LabelFrame(self.main_pane, text="ПОЛИЗ", padding=4)
        self.main_pane.add(poliz_box, width=320)

        p_scroll = ttk.Scrollbar(poliz_box, orient=tk.VERTICAL)
        p_scroll.pack(side=tk.RIGHT, fill=tk.Y)

        self.poliz_table = ttk.Treeview(
            poliz_box, columns=("ptr", "idx", "item"),
            show="headings", selectmode="browse", yscrollcommand=p_scroll.set
        )
        self.poliz_table.heading("ptr", text="")
        self.poliz_table.heading("idx", text="№")
        self.poliz_table.heading("item", text="Элемент")
        self.poliz_table.column("ptr", width=28, anchor=tk.CENTER, stretch=False)
        self.poliz_table.column("idx", width=42, anchor=tk.E, stretch=False)
        self.poliz_table.column("item", width=200, anchor=tk.W)
        self.poliz_table.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        p_scroll.config(command=self.poliz_table.yview)
        self.poliz_table.tag_configure("cur", background="#ffe082")
        self.poliz_table.bind("<Button-1>", self.on_poliz_click)
        self.poliz_table.bind("<Double-1>", self.on_poliz_double_click)

        # правая панель - стек и переменные
        right = tk.PanedWindow(self.main_pane, orient=tk.VERTICAL, sashwidth=5, bg="#d0d0d0")
        self.main_pane.add(right, width=340)

        st_box = ttk.LabelFrame(right, text="Стек (вершина сверху)", padding=4)
        right.add(st_box, height=280)

        st_scroll = ttk.Scrollbar(st_box, orient=tk.VERTICAL)
        st_scroll.pack(side=tk.RIGHT, fill=tk.Y)

        self.stack_box = tk.Listbox(st_box, font=("Consolas", 10), yscrollcommand=st_scroll.set)
        self.stack_box.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        st_scroll.config(command=self.stack_box.yview)

        v_box = ttk.LabelFrame(right, text="Таблица переменных", padding=4)
        right.add(v_box, height=340)

        v_scroll = ttk.Scrollbar(v_box, orient=tk.VERTICAL)
        v_scroll.pack(side=tk.RIGHT, fill=tk.Y)

        self.vars_table = ttk.Treeview(
            v_box, columns=("id", "name", "value"),
            show="headings", yscrollcommand=v_scroll.set
        )
        self.vars_table.heading("id", text="ID")
        self.vars_table.heading("name", text="Имя")
        self.vars_table.heading("value", text="Значение")
        self.vars_table.column("id", width=40, anchor=tk.CENTER, stretch=False)
        self.vars_table.column("name", width=130, anchor=tk.W)
        self.vars_table.column("value", width=130, anchor=tk.W)
        self.vars_table.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        v_scroll.config(command=self.vars_table.yview)
        self.vars_table.bind("<Double-1>", self.on_var_double_click)

    def highlight_line(self, line):
        self.editor.tag_remove("cur_line", "1.0", tk.END)
        if line and 1 <= line <= int(self.editor.index("end-1c").split(".")[0]):
            self.editor.tag_add("cur_line", f"{line}.0", f"{line}.end+1c")
            self.editor.see(f"{line}.0")

    def toggle_breakpoint(self, addr):
        if addr in self.breakpoints:
            self.breakpoints.remove(addr)
        else:
            self.breakpoints.add(addr)
        try:
            res = self.backend.set_bps(self.breakpoints)
            if not res.get("ok"):
                self.log("Ошибка установки точек останова: " + res.get("error", ""), "err")
        except Exception as e:
            messagebox.showerror("Ошибка бэкенда", str(e))
        self.draw_poliz(self.cur_pos)
        self.update_lines()

    def on_line_num_click(self, event):
        line = int(self.line_nums.index(f"@0,{event.y}").split(".")[0])
        addr = next(
            (i for i, item in enumerate(self.poliz) if item["line"] == line),
            None
        )
        if addr is not None:
            self.toggle_breakpoint(addr)
        return "break"

    def on_poliz_click(self, event):
        iid = self.poliz_table.identify_row(event.y)
        if iid and iid.isdigit():
            item = self.poliz[int(iid)]
            self.highlight_line(item["line"])

    def on_poliz_double_click(self, event):
        iid = self.poliz_table.identify_row(event.y)
        if iid and iid.isdigit():
            self.toggle_breakpoint(int(iid))
        return "break"

    def on_var_double_click(self, event):
        iid = self.vars_table.identify_row(event.y)
        if not iid:
            return "break"
        values = self.vars_table.item(iid, "values")
        name, value = values[1], values[2]
        new_val = simpledialog.askstring(
            "Изменить переменную",
            f"Новое значение для '{name}':",
            initialvalue=value,
            parent=self
        )
        if new_val is None:
            return "break"
        try:
            res = self.backend.set_var(name, new_val)
            if res.get("ok"):
                self.vars_table.delete(*self.vars_table.get_children())
                for var in res.get("vars", []):
                    self.vars_table.insert(
                        "", tk.END,
                        values=(var["id"], var["name"], var["value"])
                    )
            else:
                self.log("Ошибка изменения переменной: " + res.get("error", ""), "err")
        except Exception as e:
            messagebox.showerror("Ошибка бэкенда", str(e))
        return "break"

    def on_editor_scroll(self, *args):
        self.line_nums.yview_moveto(args[0])

    def on_bar_scroll(self, *args):
        self.editor.yview(*args)
        self.line_nums.yview(*args)

    def update_lines(self):
        cnt = int(self.editor.index("end-1c").split(".")[0])
        text = "\n".join(str(i) for i in range(1, cnt + 1))
        self.line_nums.config(state=tk.NORMAL)
        self.line_nums.delete("1.0", tk.END)
        self.line_nums.insert("1.0", text)
        bp_lines = {self.poliz[a]["line"] for a in self.breakpoints if 0 <= a < len(self.poliz)}
        for ln in bp_lines:
            self.line_nums.tag_add("bp", f"{ln}.0", f"{ln}.end+1c")
        self.line_nums.yview_moveto(self.editor.yview()[0])
        self.line_nums.config(state=tk.DISABLED)

    def on_code_edit(self, event=None):
        self.editor.tag_remove("err_line", "1.0", tk.END)
        self.update_lines()
        if self.compiled and event and event.keysym not in ("F5", "F9", "F10"):
            self.status_lbl.set("Статус: Код изменён (нажмите F5)")

    def load_sample(self):
        code = (
            "var choice;\n"
            "begin\n"
            "  again: read(choice);\n"
            "  case choice of\n"
            "    1: write('Выбрано 1');\n"
            "    2: begin\n"
            "         write('Выбрано 2 — выход');\n"
            "         goto finish;\n"
            "       end;\n"
            "    else begin\n"
            "      write('Неверно, повторите');\n"
            "      goto again;\n"
            "    end;\n"
            "  end;\n"
            "  finish: write('Конец');\n"
            "end.\n"
        )
        self.editor.insert("1.0", code)
        self.update_lines()

    def open_file(self):
        path = filedialog.askopenfilename(
            title="Открыть файл",
            filetypes=[("Pascal files", "*.pas *.txt"), ("All", "*.*")]
        )
        if not path:
            return
        try:
            with open(path, "r", encoding="utf-8") as f:
                data = f.read()
            self.editor.delete("1.0", tk.END)
            self.editor.insert("1.0", data)
            self.cur_file = path
            self.title("NikiScript IDE - " + os.path.basename(path))
            self.compiled = False
            self.update_lines()
            self.log("Открыт файл: " + path, "info")
        except Exception as e:
            messagebox.showerror("Ошибка", str(e))

    def save_file(self):
        if not self.cur_file:
            self.save_as()
            return
        try:
            with open(self.cur_file, "w", encoding="utf-8") as f:
                f.write(self.editor.get("1.0", "end-1c"))
            self.log("Сохранено: " + self.cur_file, "info")
        except Exception as e:
            messagebox.showerror("Ошибка", str(e))

    def save_as(self):
        path = filedialog.asksaveasfilename(
            title="Сохранить как",
            defaultextension=".pas",
            filetypes=[("Pascal files", "*.pas *.txt"), ("All", "*.*")]
        )
        if not path:
            return
        self.cur_file = path
        self.title("NikiScript IDE - " + os.path.basename(path))
        self.save_file()

    def clear_console(self):
        self.console.config(state=tk.NORMAL)
        self.console.delete("1.0", tk.END)
        self.console.config(state=tk.DISABLED)

    def log(self, msg, tag=""):
        self.console.config(state=tk.NORMAL)
        self.console.insert(tk.END, msg + "\n", tag if tag else None)
        self.console.see(tk.END)
        self.console.config(state=tk.DISABLED)

    def draw_poliz(self, cur_pos):
        self.poliz_table.delete(*self.poliz_table.get_children())
        for i, item in enumerate(self.poliz):
            is_cur = (i == cur_pos)
            is_breakpoint = i in self.breakpoints
            ptr = "●>" if is_breakpoint and is_cur else "●" if is_breakpoint else "->" if is_cur else ""
            tags = ("cur",) if is_cur else ()
            self.poliz_table.insert(
                "", tk.END, iid=str(i),
                values=(ptr, i, item.get("text", item)), tags=tags
            )
        if 0 <= cur_pos < len(self.poliz):
            self.poliz_table.see(str(cur_pos))

    def update_ui(self, res):
        st = res.get("status", "")
        self.status_lbl.set("Статус: " + st)
        self.cur_pos = res.get("pos", 0)
        self.draw_poliz(self.cur_pos)
        if 0 <= self.cur_pos < len(self.poliz):
            self.highlight_line(self.poliz[self.cur_pos]["line"])
        else:
            self.highlight_line(None)

        # переворачиваем стек
        self.stack_box.delete(0, tk.END)
        for i, val in enumerate(reversed(res.get("stack", []))):
            prefix = "TOP -> " if i == 0 else "       "
            self.stack_box.insert(tk.END, prefix + val)

        self.vars_table.delete(*self.vars_table.get_children())
        for v in res.get("vars", []):
            self.vars_table.insert("", tk.END, values=(v["id"], v["name"], v["value"]))

        self.clear_console()
        for out in res.get("outputs", []):
            self.log("[Вывод] " + out, "ok")

        if res.get("error"):
            self.log("Ошибка выполнения: " + res["error"], "err")
        elif st == "Finished":
            self.log("Выполнение программы завершено.", "info")

    def compile_code(self):
        self.editor.tag_remove("err_line", "1.0", tk.END)
        code = self.editor.get("1.0", "end-1c")

        try:
            self.breakpoints.clear()
            self.update_lines()
            res = self.backend.compile(code)
        except Exception as e:
            messagebox.showerror("Ошибка бэкенда", str(e))
            return False

        self.clear_console()

        if not res.get("ok"):
            self.compiled = False
            self.poliz = []
            self.draw_poliz(-1)
            line = res.get("line", 1)
            col = res.get("col", 1)
            kind = "Лексическая ошибка" if res.get("stage") == "lexer" else "Ошибка"
            self.log(f"{kind} [строка {line}, столбец {col}]: {res.get('error')}", "err")
            self.status_lbl.set("Статус: Ошибка компиляции")
            self.editor.tag_add("err_line", f"{line}.0", f"{line}.end+1c")
            self.editor.see(f"{line}.0")
            return False

        self.compiled = True
        self.poliz = res.get("poliz", [])
        self.update_ui(res)
        self.log("Компиляция прошла успешно!", "info")
        return True

    def ask_input_loop(self, res, keep_running):
        while res.get("status") == "WaitingInput":
            name = res.get("pendingVar", "")
            val = simpledialog.askstring("Ввод", f"Введите значение для '{name}':", parent=self)
            if val is None:
                self.log("Ввод отменён.", "info")
                return
            res = self.backend.send_input(val.strip())
            self.update_ui(res)
            if not res.get("ok"):
                return
            if keep_running and res.get("status") == "Running":
                res = self.backend.run()
                self.update_ui(res)

    def step_code(self):
        if not self.compiled and not self.compile_code():
            return
        try:
            res = self.backend.step()
            self.update_ui(res)
            self.ask_input_loop(res, False)
        except Exception as e:
            messagebox.showerror("Ошибка", str(e))

    def run_code(self):
        if not self.compiled and not self.compile_code():
            return
        try:
            res = self.backend.run()
            self.update_ui(res)
            self.ask_input_loop(res, True)
        except Exception as e:
            messagebox.showerror("Ошибка", str(e))

    def reset_code(self):
        if not self.compiled:
            return
        try:
            res = self.backend.reset()
            self.update_ui(res)
            self.log("Состояние сброшено.", "info")
        except Exception as e:
            messagebox.showerror("Ошибка", str(e))

    def on_close(self):
        self.backend.close()
        self.destroy()


if __name__ == "__main__":
    folder = os.path.dirname(os.path.abspath(__file__))
    exe = os.path.join(folder, "interp.exe" if os.name == "nt" else "interp")
    app = App(exe)
    app.mainloop()
