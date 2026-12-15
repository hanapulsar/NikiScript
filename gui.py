import json
import os
import subprocess
import tkinter as tk
from tkinter import filedialog, messagebox, ttk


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
        self.line_nums.pack(side=tk.LEFT, fill=tk.Y)

        ed_scroll = ttk.Scrollbar(ed_box, orient=tk.VERTICAL)
        ed_scroll.pack(side=tk.RIGHT, fill=tk.Y)

        self.editor = tk.Text(
            ed_box, wrap=tk.NONE, undo=True,
            font=("Consolas", 11), yscrollcommand=self.on_editor_scroll
        )
        self.editor.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        ed_scroll.config(command=self.on_bar_scroll)

        self.editor.tag_configure("err_line", background="#ffd6d6")
        self.editor.bind("<KeyRelease>", self.on_code_edit)
        self.editor.bind("<ButtonRelease-1>", lambda e: self.update_lines())
        self.editor.bind("<MouseWheel>", lambda e: self.after(1, self.update_lines))

        # консоль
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
        self.line_nums.yview_moveto(self.editor.yview()[0])
        self.line_nums.config(state=tk.DISABLED)

    def on_code_edit(self, event=None):
        self.editor.tag_remove("err_line", "1.0", tk.END)
        self.update_lines()
        if self.compiled and event and event.keysym not in ("F5", "F9", "F10"):
            self.status_lbl.set("Статус: Код изменён (нажмите F5)")

    def load_sample(self):
        code = (
            "var a, b, c;\n"
            "begin\n"
            "  read(a);\n"
            "  read(b);\n"
            "  if (a <= 3.14) and not (b <> 0) then\n"
            "    begin\n"
            "      a := -a + b * 2.5 / 2;\n"
            "      c := 3 / 2;\n"
            "    end\n"
            "  else\n"
            "    a := 0;\n"
            "  write(a);\n"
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

    def compile_code(self):
        self.editor.tag_remove("err_line", "1.0", tk.END)
        code = self.editor.get("1.0", "end-1c")

        try:
            res = self.backend.compile(code)
        except Exception as e:
            messagebox.showerror("Ошибка бэкенда", str(e))
            return False

        self.clear_console()

        if not res.get("ok"):
            self.compiled = False
            self.poliz = []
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
        self.status_lbl.set("Статус: " + res.get("status", "Ready"))
        self.log("Компиляция прошла успешно!", "info")
        return True

    def on_close(self):
        self.backend.close()
        self.destroy()


if __name__ == "__main__":
    folder = os.path.dirname(os.path.abspath(__file__))
    exe = os.path.join(folder, "interp.exe" if os.name == "nt" else "interp")
    app = App(exe)
    app.mainloop()