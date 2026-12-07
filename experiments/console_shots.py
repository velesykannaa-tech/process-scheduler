"""Знімки консольної версії: справжній вивід scheduler.exe, намальований
у вигляді вікна консолі (для записки і презентації).

Запуск: python experiments/console_shots.py  →  results/screenshots/c*.png
"""

import subprocess
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
EXE = ROOT / "scheduler.exe"
OUT = ROOT / "results" / "screenshots"

FONT = ImageFont.truetype("consola.ttf", 17)
TITLE_FONT = ImageFont.truetype("segoeui.ttf", 15)


def capture(args, stdin_text=""):
    r = subprocess.run([str(EXE), *args], cwd=ROOT, input=stdin_text.encode("utf-8"),
                       capture_output=True)
    return r.stdout.decode("utf-8", "replace").replace("\r", "")


def render(text, name, title):
    lines = text.rstrip("\n").split("\n")
    w = max(FONT.getbbox(l or " ")[2] for l in lines) + 40
    lh = 21
    h = 36 + len(lines) * lh + 24
    img = Image.new("RGB", (max(w, 700), h), "#0c0c0c")
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, img.width, 30], fill="#f3f3f3")
    d.text((12, 6), title, font=TITLE_FONT, fill="#1f1f1f")
    for i, line in enumerate(lines):
        d.text((20, 44 + i * lh), line, font=FONT, fill="#cccccc")
    img.save(OUT / name)
    print("  записано", (OUT / name).relative_to(ROOT))


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    # Головне меню (вводимо 0 — вихід, щоб програма завершилась)
    menu = capture([], "0\n")
    menu = menu.split("Ваш вибір")[0] + "Ваш вибір: _"
    render(menu, "c01_console_menu.png", "scheduler.exe — головне меню")
    # Порівняння алгоритмів на прикладі з конспекту з діаграмами Ганта
    render(capture(["--file", "data/example.txt", "--gantt"]), "c02_console_compare.png",
           "scheduler.exe --file data/example.txt --gantt")
    # Самоперевірка
    render(capture(["--test"]), "c03_console_selftest.png", "scheduler.exe --test")


if __name__ == "__main__":
    main()
