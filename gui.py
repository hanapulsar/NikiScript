import json
import os
import subprocess
import tkinter as tk
from tkinter import messagebox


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

        try:
            self.backend = Backend(exe_path)
        except Exception as e:
            messagebox.showerror("Ошибка", str(e))
            self.destroy()
            return

        self.protocol("WM_DELETE_WINDOW", self.on_close)

    def on_close(self):
        self.backend.close()
        self.destroy()


if __name__ == "__main__":
    folder = os.path.dirname(os.path.abspath(__file__))
    exe = os.path.join(folder, "interp.exe" if os.name == "nt" else "interp")
    app = App(exe)
    app.mainloop()
