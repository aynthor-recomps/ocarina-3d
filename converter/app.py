#!/usr/bin/env python3
"""The converter's window: what to make (the game on this computer, or an .apk for the AYN Thor), the player's copy of
the game, Convert.

Without a window:  app.py convert GAME.3ds android|mac [OUT.apk]"""
import os, sys

if len(sys.argv) > 2 and sys.argv[1] == '--run':      # the packed app, as the Python that runs the port's tools
    import runpy
    sys.argv = sys.argv[2:]
    if sys.argv[0] == '-m':
        sys.argv = sys.argv[1:]
        sys.path.insert(0, os.getcwd())
        runpy.run_module(sys.argv[0], run_name='__main__', alter_sys=True)
    else:
        sys.path.insert(0, os.path.dirname(os.path.abspath(sys.argv[0])))
        runpy.run_path(sys.argv[0], run_name='__main__')
    sys.exit(0)

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import queue, subprocess, threading
import core

if len(sys.argv) > 2 and sys.argv[1] == 'convert':
    try:
        print('done', core.convert(sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else 'android',
                                   sys.argv[4] if len(sys.argv) > 4 else None,
                                   lambda text, part: print('%.3f %s' % (part, text), flush=True)), flush=True)
    except core.Problem as e:
        print('problem', str(e).replace('\n', ' '), flush=True)
        sys.exit(1)
    sys.exit(0)

import tkinter as tk
from tkinter import filedialog
BACK, CARD, EDGE, TEXT, DIM, GOLD, HOT, INK = '#0C1A14', '#16302A', '#2A5246', '#FFFFFF', '#9DBDB0', '#E8B83A', '#F5CF62', '#1A1400'
FONT = 'Segoe UI' if core.WIN else 'Helvetica Neue'
W, H = 760, 520
HERE = 'PC' if core.WIN else 'Mac'
MODES = {   # what the player can make, as the first page shows it
    'here': ('Install on this ' + HERE, 'Play on this computer.', 'The game is installed and gets its own icon.'),
    'apk': ('Make an .apk', 'Play on the AYN Thor.', 'You get a file to copy to it and install.'),
}
KINDS = [('3DS game', '*.3ds *.cci *.cxi *.cia *.3DS *.CCI *.CXI *.CIA'), ('All files', '*')]


def rounded(c, x0, y0, x1, y1, r, **kw):
    p = [x0 + r, y0, x1 - r, y0, x1, y0, x1, y0 + r, x1, y1 - r, x1, y1, x1 - r, y1, x0 + r, y1, x0, y1, x0, y1 - r, x0, y0 + r, x0, y0]
    return c.create_polygon(p, smooth=True, **kw)


def thor(c, x, y, s=1.0):
    """our own pictogram: the Thor, with its two screens"""
    L = lambda *p: [v * s + (x if i % 2 == 0 else y) for i, v in enumerate(p)]
    rounded(c, *L(-50, -58, 50, -4), 10 * s, fill=GOLD, outline='')
    rounded(c, *L(-42, -51, 42, -11), 4 * s, fill=BACK, outline='')
    rounded(c, *L(-50, 2, 50, 58), 10 * s, fill=GOLD, outline='')
    rounded(c, *L(-26, 10, 26, 46), 4 * s, fill=BACK, outline='')
    for dx, dy in ((-39, 18), (-39, 34), (39, 18), (39, 34)):
        c.create_oval(L(dx - 4, dy - 4, dx + 4, dy + 4), fill=BACK, outline='')


def computer(c, x, y, s=1.0):
    """our own pictogram: a computer"""
    L = lambda *p: [v * s + (x if i % 2 == 0 else y) for i, v in enumerate(p)]
    rounded(c, *L(-56, -44, 56, 28), 10 * s, fill=GOLD, outline='')
    rounded(c, *L(-48, -36, 48, 20), 4 * s, fill=BACK, outline='')
    c.create_polygon(L(-12, 28, 12, 28, 16, 44, -16, 44), fill=GOLD, outline='')
    rounded(c, *L(-32, 42, 32, 50), 3 * s, fill=GOLD, outline='')


class Card(tk.Canvas):
    """one of the two things to make: picture, name, what it is"""
    def __init__(self, parent, mode, go):
        super().__init__(parent, width=330, height=270, bg=BACK, highlightthickness=0, cursor='hand2', takefocus=1)
        name, line, more = MODES[mode]
        self.shape = rounded(self, 3, 3, 327, 267, 22, fill=CARD, outline=EDGE, width=2)
        (computer if mode == 'here' else thor)(self, 165, 76, 0.8)
        self.create_text(165, 150, text=name, fill=TEXT, font=(FONT, 21, 'bold'))
        self.create_text(165, 186, text=line, fill=TEXT, font=(FONT, 14), width=290, justify='center')
        self.create_text(165, 226, text=more, fill=DIM, font=(FONT, 13), width=280, justify='center')
        self.bind('<Enter>', lambda e: self.itemconfig(self.shape, outline=GOLD))
        self.bind('<Leave>', lambda e: self.itemconfig(self.shape, outline=EDGE))
        for k in ('<ButtonRelease-1>', '<Return>', '<space>'):
            self.bind(k, lambda e: go())


class Button(tk.Canvas):
    """a rounded button (a Mac's own buttons take no colour)"""
    def __init__(self, parent, text, go, main=True, width=320):
        super().__init__(parent, width=width, height=52, bg=parent['bg'], highlightthickness=0, cursor='hand2', takefocus=1)
        self.colours = (GOLD, HOT, INK) if main else (CARD, EDGE, TEXT)
        self.shape = rounded(self, 2, 2, width - 2, 50, 14, fill=self.colours[0], outline='')
        self.create_text(width // 2, 26, text=text, fill=self.colours[2], font=(FONT, 16, 'bold'))
        self.bind('<Enter>', lambda e: self.itemconfig(self.shape, fill=self.colours[1]))
        self.bind('<Leave>', lambda e: self.itemconfig(self.shape, fill=self.colours[0]))
        for k in ('<ButtonRelease-1>', '<Return>', '<space>'):
            self.bind(k, lambda e: go())


class App:
    def __init__(self):
        self.w = tk.Tk()
        self.w.title('Ocarina 3D Converter')
        self.w.configure(bg=BACK)
        self.w.resizable(False, False)
        self.w.geometry('%dx%d+%d+%d' % (W, H, (self.w.winfo_screenwidth() - W) // 2, (self.w.winfo_screenheight() - H) // 3))
        self.w.protocol('WM_DELETE_WINDOW', lambda: os._exit(0))
        self.page = self.game = self.dropped = self.mode = None
        self.mail = queue.Queue()
        self.w.after(50, self.listen)
        if len(sys.argv) == 2 and os.path.isfile(sys.argv[1]):      # (a file dropped on the app, on Windows)
            self.dropped = sys.argv[1]
        self.start()

    # ---- the frame of every page: the three steps on top
    def new(self, step):
        if self.page:
            self.page.destroy()
        self.page = tk.Frame(self.w, bg=BACK, width=W, height=H)
        self.page.place(x=0, y=0)
        top = tk.Canvas(self.page, width=W, height=64, bg=BACK, highlightthickness=0)
        top.place(x=0, y=0)
        for i, name in enumerate(('What to make', 'Your game', 'Convert')):
            x = 150 + i * 230
            on = i + 1 <= step
            if i:
                top.create_line(x - 205, 32, x - 25, 32, fill=GOLD if on else EDGE, width=3)
            top.create_oval(x - 14, 18, x + 14, 46, fill=GOLD if on else CARD, outline='')
            top.create_text(x, 32, text=str(i + 1), fill=INK if on else DIM, font=(FONT, 13, 'bold'))
            top.create_text(x, 58, text=name, fill=TEXT if i + 1 == step else DIM, font=(FONT, 11))
        body = tk.Frame(self.page, bg=BACK)
        body.place(relx=.5, y=(H + 64) // 2, anchor='center')
        return body

    def text(self, where, words, size=14, colour=DIM, bold=False, pad=(0, 0)):
        tk.Label(where, text=words, bg=BACK, fg=colour, font=(FONT, size, 'bold' if bold else 'normal'), wraplength=W - 100,
                 justify='center').pack(pady=pad)

    def picture(self, where):
        c = tk.Canvas(where, width=140, height=130, bg=BACK, highlightthickness=0)
        (computer if self.mode == 'here' else thor)(c, 70, 65)
        c.pack(pady=(0, 12))

    def chip(self, where):
        """what is being made, all along"""
        c = tk.Canvas(where, width=300, height=34, bg=BACK, highlightthickness=0)
        rounded(c, 2, 2, 298, 32, 15, fill=CARD, outline='')
        c.create_text(150, 17, text='→ ' + (MODES['here'][0] if self.mode == 'here' else 'An .apk for the AYN Thor'), fill=GOLD,
                      font=(FONT, 13, 'bold'))
        c.pack(pady=(0, 10))

    def buttons(self, where, *items):
        row = tk.Frame(where, bg=BACK)
        row.pack(pady=(22, 0))
        for i, (text, go, main) in enumerate(items):
            Button(row, text, go, main, 250 if len(items) > 1 else 320).grid(row=0, column=i, padx=8)

    # ---- 1: what to make
    def start(self, problem=None):
        b = self.new(1)
        self.text(b, 'What do you want to make?', 26, TEXT, True, (0, 22))
        row = tk.Frame(b, bg=BACK)
        row.pack()
        modes = ['here', 'apk'] if core.can_install_here() else ['apk']
        for i, m in enumerate(modes):
            Card(row, m, lambda m=m: self.choose(m)).grid(row=0, column=i, padx=12)
        self.text(b, problem or 'Bring your own copy of The Legend of Zelda: Ocarina of Time 3D (European version).', 13,
                  '#FF8A80' if problem else DIM, False, (22, 0))

    def choose(self, mode):
        self.mode = mode
        if self.dropped:
            f, self.dropped = self.dropped, None
            self.read(f)
        else:
            self.ask()

    # ---- 2: the game
    def ask(self, problem=None):
        b = self.new(2)
        self.chip(b)
        self.picture(b)
        self.text(b, 'Choose your game', 26, TEXT, True)
        self.text(b, problem or 'Your own copy of The Legend of Zelda: Ocarina of Time 3D (European version): a .3ds, .cci, '
                  '.cxi or .cia file. An encrypted copy also needs boot9.bin from your own 3DS, next to it.', 14,
                  '#FF8A80' if problem else DIM, False, (8, 0))
        self.buttons(b, ('Back', self.start, False), ('Choose the game', self.pick, True))

    def pick(self):
        f = filedialog.askopenfilename(parent=self.w, title='Choose your game', filetypes=KINDS)
        if f:
            self.read(f)

    def read(self, f):
        b = self.new(2)
        self.chip(b)
        self.picture(b)
        self.text(b, 'Reading the game…', 20, TEXT, True)
        self.text(b, 'This can take a minute.', 13, DIM, False, (6, 0))
        self.work(lambda: core.which(f), lambda r: self.found(f, *r), self.ask)

    def found(self, f, tid, region):
        self.game = f
        b = self.new(3)
        self.chip(b)
        self.picture(b)
        self.text(b, core.NAME, 22, TEXT, True)
        self.text(b, '%s version  ·  %s' % (region, os.path.basename(f)), 13, DIM, False, (4, 0))
        self.buttons(b, ('Other file', self.ask, False), ('Convert', self.go, True))

    # ---- 3: convert
    def go(self):
        target, out = core.HERE_TARGET, None
        if self.mode == 'apk':
            target = 'android'
            out = filedialog.asksaveasfilename(parent=self.w, title='Save the .apk', defaultextension='.apk',
                                               initialfile='Ocarina of Time 3D (AYN Thor).apk', filetypes=[('Android app', '*.apk')])
            if not out:
                return
        show = self.progress()
        self.work(lambda: core.convert(self.game, target, out, lambda text, part: self.mail.put(lambda: show(text, part))),
                  self.done, self.ask)

    def progress(self):
        b = self.new(3)
        self.chip(b)
        self.picture(b)
        self.text(b, core.NAME, 20, TEXT, True, (0, 18))
        bar = tk.Canvas(b, width=460, height=14, bg=BACK, highlightthickness=0)
        bar.pack()
        rounded(bar, 0, 0, 460, 14, 7, fill=CARD, outline='')
        fill = rounded(bar, 0, 0, 14, 14, 7, fill=GOLD, outline='')
        label = tk.Label(b, text='', bg=BACK, fg=TEXT, font=(FONT, 14))
        label.pack(pady=(12, 0))
        self.text(b, 'This takes a few minutes. You can leave it working.', 12, DIM, False, (4, 0))

        def show(text, part):
            label.config(text=text)
            x = 14 + (460 - 14) * min(1, part)
            bar.coords(fill, *[v for p in ((7, 0), (x - 7, 0), (x, 0), (x, 7), (x, 7), (x, 14), (x - 7, 14), (7, 14), (0, 14), (0, 7),
                                           (0, 7), (0, 0)) for v in p])
        return show

    def done(self, made):
        b = self.new(3)
        self.picture(b)
        if self.mode == 'here':
            self.text(b, 'Ready to play!', 26, TEXT, True)
            self.text(b, 'Ocarina of Time 3D is installed. It is also in %s.' % (
                'the Start menu' if core.WIN else 'Applications, in your home folder'), 14, DIM, False, (8, 0))
            self.buttons(b, ('Convert again', self.start, False), ('Play', lambda: self.open(made), True))
            return
        self.text(b, 'Your .apk is ready!', 26, TEXT, True)
        box = tk.Frame(b, bg=CARD, padx=26, pady=14)
        box.pack(pady=(14, 0))
        for i, step in enumerate(('Copy the .apk to the AYN Thor (it has the game inside).', 'Open it there to install it.',
                                  'Play: the game is on the top screen, the map and items on the bottom one.')):
            tk.Label(box, text='%d   %s' % (i + 1, step), bg=CARD, fg=TEXT, font=(FONT, 14), anchor='w').pack(fill='x', pady=2)
        self.buttons(b, ('Convert again', self.start, False), ('Show the .apk', lambda: self.show(made), True))

    # ---- helpers
    def show(self, path):
        subprocess.Popen(['explorer', '/select,', os.path.normpath(path)] if core.WIN else
                         ['open', '-R', path] if core.MAC else ['xdg-open', os.path.dirname(path)])

    def open(self, path):
        subprocess.Popen([path], cwd=os.path.dirname(path)) if core.WIN else subprocess.Popen(['open', path])

    def work(self, do, then, fail):
        """do: out of the window's thread; then / fail: in it"""
        def run():
            try:
                r = do()
                self.mail.put(lambda: then(r))
            except core.Problem as e:
                text = str(e)
                self.mail.put(lambda: fail(text))
            except Exception as e:
                text = 'Something went wrong: %s' % e
                self.mail.put(lambda: fail(text))
        threading.Thread(target=run, daemon=True).start()

    def listen(self):
        while not self.mail.empty():
            try:
                self.mail.get()()
            except tk.TclError:      # (a page already gone)
                pass
        self.w.after(50, self.listen)


if __name__ == '__main__':
    App().w.mainloop()
