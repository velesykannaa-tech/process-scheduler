"""Графіки і таблиці для курсової за результатами run_experiments.py.

Запуск (з папки курсової):  python experiments/make_plots.py
Потрібна бібліотека matplotlib (pip install matplotlib).
Результат: results/plots/*.png і results/experiments/tables.md
"""

import csv
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.ticker import FixedLocator, FuncFormatter, ScalarFormatter  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
EXP = ROOT / "results" / "experiments"
PLOTS = ROOT / "results" / "plots"

# Кожен алгоритм завжди має той самий колір і маркер на всіх графіках.
# Палітру перевірено на розрізнюваність для людей з порушеннями колірного зору;
# маркери й тип лінії дублюють колір (зручно і для чорно-білого друку).
ALGOS = ["FCFS", "SJF", "SRTF", "RR(q=2)", "Priority", "Priority-P", "MLFQ(3)", "CFS"]
COLORS = ["#2a78d6", "#eb6834", "#1baf7a", "#eda100", "#e87ba4", "#008300", "#6250d6",
          "#e34948"]
MARKERS = ["o", "s", "^", "D", "v", "P", "X", "*"]
LINESTYLES = ["-", "--", "-", "-.", ":", "--", "-", "--"]
# Послідовна шкала одного відтінку (світлий → темний) для впорядкованих рівнів,
# наприклад вартості перемикання 0 / 1 / 2.
BLUES = ["#86b6ef", "#2a78d6", "#104281"]
COST_MARKERS = ["o", "s", "^"]
STYLE = {a: dict(color=c, marker=m, linestyle=ls)
         for a, c, m, ls in zip(ALGOS, COLORS, MARKERS, LINESTYLES)}

TEXT = "#1f1f1e"
MUTED = "#6b6a66"
GRID = "#e4e3df"

plt.rcParams.update({
    "font.family": "DejaVu Sans",
    "font.size": 10,
    "axes.edgecolor": MUTED,
    "axes.labelcolor": TEXT,
    "axes.titlesize": 11,
    "axes.titleweight": "bold",
    "axes.spines.top": False,
    "axes.spines.right": False,
    "axes.grid": True,
    "grid.color": GRID,
    "grid.linewidth": 0.8,
    "axes.axisbelow": True,
    "xtick.color": MUTED,
    "ytick.color": MUTED,
    "legend.frameon": False,
    "lines.linewidth": 2,
    "lines.markersize": 6,
    "savefig.dpi": 200,
    "savefig.bbox": "tight",
    "figure.facecolor": "white",
})


def read(name):
    with open(EXP / name, encoding="utf-8") as f:
        return list(csv.DictReader(f))


def save(fig, name):
    PLOTS.mkdir(parents=True, exist_ok=True)
    fig.savefig(PLOTS / name)
    plt.close(fig)
    print("  записано", (PLOTS / name).relative_to(ROOT))


def legend_below(fig, ax, ncol=7):
    handles, labels = ax.get_legend_handles_labels()
    fig.legend(handles, labels, loc="lower center", ncol=ncol, bbox_to_anchor=(0.5, -0.04))


# ---------------------------------------------------------------------------
def fig_gantt():
    """Рис. 1 — діаграми Ганта всіх алгоритмів на прикладі з конспекту."""
    rows = read("e1_example_gantt.csv")
    algos = list(dict.fromkeys(r["algorithm"] for r in rows))
    proc_colors = {1: COLORS[0], 2: COLORS[1], 3: COLORS[2], 4: COLORS[6]}
    fig, ax = plt.subplots(figsize=(8, 4.7))
    for i, a in enumerate(algos):
        y = len(algos) - 1 - i
        for r in (r for r in rows if r["algorithm"] == a):
            pid, s, e = int(r["pid"]), int(r["start"]), int(r["end"])
            if pid < 0:
                continue
            # Біла обводка дає 2-піксельний проміжок між сусідніми відрізками.
            ax.barh(y, e - s, left=s, height=0.62, color=proc_colors[pid],
                    edgecolor="white", linewidth=2)
            ax.text((s + e) / 2, y, f"P{pid}", ha="center", va="center",
                    color="white", fontsize=9, fontweight="bold")
    ax.set_yticks(range(len(algos)))
    ax.set_yticklabels(list(reversed(algos)))
    ax.set_xticks(range(0, 19))
    ax.set_xlim(0, 18)
    ax.set_xlabel("Час, тіки")
    ax.grid(axis="y", visible=False)
    ax.tick_params(axis="y", length=0, labelcolor=TEXT)
    ax.set_title("Діаграми Ганта на прикладі з чотирьох процесів")
    save(fig, "fig1_gantt_example.png")


def bars_by_workload(metric, title, ylabel, filename):
    rows = read("e2_workloads.csv")
    workloads = list(dict.fromkeys((r["workload"], r["label"]) for r in rows))
    fig, axes = plt.subplots(1, len(workloads), figsize=(14, 4.1))
    for ax, (code, label) in zip(axes, workloads):
        vals = {r["algorithm"]: float(r[metric]) for r in rows if r["workload"] == code}
        xs = range(len(ALGOS))
        heights = [vals[a] for a in ALGOS]
        ax.bar(xs, heights, width=0.78, color=COLORS, edgecolor="white", linewidth=2)
        top = max(heights)
        for x, h in zip(xs, heights):  # підписи значень (дублюють колір числом)
            ax.text(x, h + top * 0.02, f"{h:.0f}" if h >= 10 else f"{h:.1f}",
                    ha="center", va="bottom", fontsize=7, color=TEXT)
        ax.set_ylim(0, top * 1.15)
        ax.set_xticks(list(xs))
        ax.set_xticklabels(ALGOS, rotation=55, ha="right", fontsize=8.5)
        ax.tick_params(axis="x", length=0, labelcolor=TEXT)
        ax.grid(axis="x", visible=False)
        ax.set_title(label)
    axes[0].set_ylabel(ylabel)
    fig.suptitle(title, fontweight="bold", y=0.99)
    fig.tight_layout(rect=(0, 0, 1, 0.94))
    save(fig, filename)


def lines(rows, xkey, metric, title, xlabel, ylabel, filename, logx=False, logy=False):
    fig, ax = plt.subplots(figsize=(7.5, 4.4))
    xs_all = sorted({float(r[xkey]) for r in rows})
    for a in ALGOS:
        pts = sorted((float(r[xkey]), float(r[metric])) for r in rows if r["algorithm"] == a)
        ax.plot([p[0] for p in pts], [p[1] for p in pts], label=a, **STYLE[a])
    if logx:
        ax.set_xscale("log")
        ax.xaxis.set_major_locator(FixedLocator(xs_all))
        ax.xaxis.set_major_formatter(ScalarFormatter())
        ax.xaxis.set_minor_locator(FixedLocator([]))
    else:
        ax.set_xticks(xs_all)
    if logy:
        ax.set_yscale("log")
        ax.yaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}".replace(".", ",")))
    ax.set_xlabel(xlabel)
    ax.set_ylabel(ylabel)
    ax.set_title(title)
    ax.legend(loc="upper left", ncol=2, fontsize=8.5)
    save(fig, filename)


def fig_quantum():
    rows = read("e4_quantum.csv")
    ref = {r["algorithm"]: r for r in read("e4_reference.csv")}
    qs = [int(r["quantum"]) for r in rows]
    panels = [
        ("avg_waiting", "Середній час очікування"),
        ("avg_response", "Середній час відгуку"),
        ("context_switches", "Кількість перемикань"),
    ]
    fig, axes = plt.subplots(1, 3, figsize=(13, 3.9))
    for ax, (m, title) in zip(axes, panels):
        ax.plot(qs, [float(r[m]) for r in rows], label="Round Robin", **{
            **STYLE["RR(q=2)"], "linestyle": "-"})
        ax.axhline(float(ref["FCFS"][m]), color=STYLE["FCFS"]["color"], linestyle="--",
                   linewidth=1.5, label="FCFS (еталон)")
        ax.axhline(float(ref["SRTF"][m]), color=STYLE["SRTF"]["color"], linestyle=":",
                   linewidth=1.8, label="SRTF (еталон)")
        ax.set_xscale("log", base=2)
        ax.xaxis.set_major_locator(FixedLocator(qs))
        ax.xaxis.set_major_formatter(ScalarFormatter())
        ax.xaxis.set_minor_locator(FixedLocator([]))
        ax.set_xlabel("Квант q, тіки")
        ax.set_title(title)
        ax.set_ylim(bottom=0)
    axes[0].set_ylabel("Тіки")
    axes[2].set_ylabel("Перемикань")
    fig.suptitle("Вплив кванта Round Robin (змішані процеси, n = 100, навантаження 0,9)",
                 fontweight="bold", y=0.99)
    fig.tight_layout(rect=(0, 0, 1, 0.94))
    legend_below(fig, axes[0], ncol=3)
    fig.subplots_adjust(bottom=0.24)
    save(fig, "fig6_rr_quantum.png")


def fig_aging():
    rows = read("e6_aging.csv")
    labels = ["вимк." if r["aging_interval"] == "0" else r["aging_interval"] for r in rows]
    xs = list(range(len(rows)))
    fig, axes = plt.subplots(1, 2, figsize=(12, 4))

    ax = axes[0]
    maxw = [float(r["max_waiting"]) for r in rows]
    ax.bar(xs, maxw, width=0.7, color=COLORS[0], edgecolor="white", linewidth=2)
    for x, v in zip(xs, maxw):
        ax.text(x, v + max(maxw) * 0.02, f"{v:.0f}", ha="center", va="bottom", fontsize=8.5)
    ax.set_title("Найдовше очікування одного процесу")
    ax.set_ylabel("Тіки")

    ax = axes[1]
    w = 0.38
    high = [float(r["avg_waiting_high_prio"]) for r in rows]
    low = [float(r["avg_waiting_low_prio"]) for r in rows]
    ax.bar([x - w / 2 for x in xs], high, width=w, color=COLORS[2], edgecolor="white",
           linewidth=2, label="важливі (пріоритет 0–2)")
    ax.bar([x + w / 2 for x in xs], low, width=w, color=COLORS[1], edgecolor="white",
           linewidth=2, label="неважливі (пріоритет 7–9)")
    ax.set_title("Середнє очікування за групами пріоритету")
    ax.legend(loc="upper right", fontsize=8.5)

    for ax in axes:
        ax.set_xticks(xs)
        ax.set_xticklabels(labels)
        ax.set_xlabel("Інтервал старіння, тіки (менше = сильніше старіння)")
        ax.grid(axis="x", visible=False)
        ax.tick_params(axis="x", length=0)
    fig.suptitle("Голодування і старіння (Priority-P, n = 200, навантаження 1,0)",
                 fontweight="bold", y=0.99)
    fig.tight_layout(rect=(0, 0, 1, 0.94))
    save(fig, "fig8_aging.png")


# ---------------------------------------------------------------------------
# Нові експерименти: вартість перемикання (E7) і справедливість CFS (E8)
# ---------------------------------------------------------------------------
def log2_axis(ax, ticks, label):
    ax.set_xscale("log", base=2)
    ax.xaxis.set_major_locator(FixedLocator(ticks))
    ax.xaxis.set_major_formatter(ScalarFormatter())
    ax.xaxis.set_minor_locator(FixedLocator([]))
    ax.set_xlabel(label)


def cost_label(c):
    if c == 0:
        return "миттєве перемикання"
    return f"перемикання = {c} " + ("тік" if c == 1 else "тіки")


MAX_BURST = 60  # найдовший процес у змішаних наборах: квант >= 60 перетворює RR на FCFS


def mark_min(ax, xs, ys, color):
    """Обвести найменше значення серед «справжніх» квантів (< MAX_BURST) і підписати."""
    cand = [k for k in range(len(xs)) if xs[k] < MAX_BURST]
    i = min(cand, key=lambda k: ys[k])
    ax.scatter([xs[i]], [ys[i]], s=170, facecolors="none", edgecolors=color, linewidths=2,
               zorder=5)
    ax.annotate(f"оптимум q = {xs[i]}", (xs[i], ys[i]), textcoords="offset points",
                xytext=(0, 14), ha="center", fontsize=9, color=TEXT, fontweight="bold")


def fig_switch_quantum():
    """Рис. 9 — оптимальний квант RR з урахуванням вартості перемикання."""
    rows = read("e7_quantum_switch.csv")
    costs = sorted({int(r["switch_cost"]) for r in rows})
    qs_all = sorted({int(r["quantum"]) for r in rows})
    fig, axes = plt.subplots(1, 2, figsize=(13, 4.4))
    for ci, c in enumerate(costs):
        rr = [r for r in rows if int(r["switch_cost"]) == c]
        qs = [int(r["quantum"]) for r in rr]
        style = dict(color=BLUES[ci], marker=COST_MARKERS[ci], label=cost_label(c))
        w = [float(r["avg_waiting"]) for r in rr]
        axes[0].plot(qs, w, **style)
        if c > 0:
            mark_min(axes[0], qs, w, BLUES[ci])
        axes[1].plot(qs, [float(r["switch_overhead"]) for r in rr], **style)
    for ax in axes:
        log2_axis(ax, qs_all, "Квант q, тіки (логарифмічна шкала)")
    axes[0].set_yscale("log")
    axes[0].yaxis.set_major_locator(FixedLocator([30, 50, 100, 200, 300, 500]))
    axes[0].yaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}"))
    axes[0].yaxis.set_minor_locator(FixedLocator([]))
    axes[0].set_ylim(30, 800)
    axes[0].axvspan(MAX_BURST * 0.9, 80, color=GRID, alpha=0.6, zorder=0)
    axes[0].text(64, 560, "q ≥ найдовшого\nпроцесу:\nRR = FCFS", ha="center", va="top",
                 fontsize=8, color=MUTED)
    axes[0].set_title("Середній час очікування Round Robin (лог. шкала)")
    axes[0].set_ylabel("Тіки")
    axes[1].set_ylim(bottom=0)
    axes[1].set_title("Частка часу на перемикання контексту")
    axes[1].set_ylabel("%")
    axes[1].legend(loc="upper right", fontsize=9)
    fig.suptitle("Пошук оптимального кванта з урахуванням вартості перемикання "
                 "(змішані процеси, n = 100, навантаження 0,9)", fontweight="bold", y=0.99)
    fig.tight_layout(rect=(0, 0, 1, 0.94))
    save(fig, "fig9_rr_switch_cost.png")


def fig_switch_all():
    """Рис. 10 — як вартість перемикання впливає на кожен алгоритм."""
    rows = read("e7b_switch_all.csv")
    costs = sorted({int(r["switch_cost"]) for r in rows})
    fig, axes = plt.subplots(1, 2, figsize=(14, 4.5))
    width = 0.27
    for ax, metric, title in [(axes[0], "avg_waiting", "Середній час очікування, тіки"),
                              (axes[1], "switch_overhead", "Частка часу на перемикання, %")]:
        for ci, c in enumerate(costs):
            vals = [float(next(r for r in rows if r["algorithm"] == a and
                               int(r["switch_cost"]) == c)[metric]) for a in ALGOS]
            xs = [i + (ci - 1) * width for i in range(len(ALGOS))]
            ax.bar(xs, vals, width=width, color=BLUES[ci], edgecolor="white", linewidth=1.5,
                   label=cost_label(c))
        ax.set_xticks(range(len(ALGOS)))
        ax.set_xticklabels(ALGOS, rotation=30, ha="right")
        ax.tick_params(axis="x", length=0, labelcolor=TEXT)
        ax.grid(axis="x", visible=False)
        ax.set_title(title)
    axes[0].legend(loc="upper left", fontsize=9)
    fig.suptitle("Вплив вартості перемикання контексту на алгоритми "
                 "(змішані процеси, n = 100, навантаження 0,9)", fontweight="bold", y=0.99)
    fig.tight_layout(rect=(0, 0, 1, 0.94))
    save(fig, "fig10_switch_all.png")


def fig_cfs_granularity():
    """Рис. 11 — мінімальний квант CFS проти вартості перемикання."""
    rows = read("e7c_cfs_granularity.csv")
    costs = sorted({int(r["switch_cost"]) for r in rows})
    fig, axes = plt.subplots(1, 2, figsize=(12, 4.3))
    for ci, c in enumerate(costs):
        rr = [r for r in rows if int(r["switch_cost"]) == c]
        gs = [int(r["min_granularity"]) for r in rr]
        style = dict(color=BLUES[ci], marker=COST_MARKERS[ci], label=cost_label(c))
        axes[0].plot(gs, [float(r["avg_waiting"]) for r in rr], **style)
        axes[1].plot(gs, [float(r["avg_response"]) for r in rr], **style)
    for ax in axes:
        log2_axis(ax, [1, 2, 4, 8], "Мінімальний квант CFS, тіки")
        ax.set_ylim(bottom=0)
        ax.set_ylabel("Тіки")
    axes[0].set_title("Середній час очікування")
    axes[1].set_title("Середній час відгуку")
    axes[0].legend(loc="upper right", fontsize=9)
    fig.suptitle("CFS: мінімальний квант захищає від надто частих перемикань "
                 "(змішані процеси, n = 100, навантаження 0,9)", fontweight="bold", y=0.99)
    fig.tight_layout(rect=(0, 0, 1, 0.94))
    save(fig, "fig11_cfs_granularity.png")


def fig_fairness():
    """Рис. 12 — частка процесора кожного процесу проти «справедливої» (за вагою)."""
    rows = read("e8_fairness.csv")
    jain = {r["algorithm"]: float(r["jain_index"]) for r in read("e8_jain.csv")}
    algos = list(dict.fromkeys(r["algorithm"] for r in rows))
    pids = sorted({int(r["pid"]) for r in rows})
    fig, ax = plt.subplots(figsize=(11, 4.8))
    width = 0.16
    for ai, a in enumerate(algos):
        vals = [float(next(r for r in rows if r["algorithm"] == a and int(r["pid"]) == p)["share"])
                for p in pids]
        xs = [i + (ai - (len(algos) - 1) / 2) * width for i in range(len(pids))]
        ax.bar(xs, vals, width=width, color=STYLE[a]["color"], edgecolor="white", linewidth=1.2,
               label=f"{a}  (індекс Джейна {jain[a]:.2f})".replace(".", ","))
    ideal = [float(next(r for r in rows if int(r["pid"]) == p)["ideal"]) for p in pids]
    for i, v in enumerate(ideal):
        ax.plot([i - 0.45, i + 0.45], [v, v], color=TEXT, linewidth=2, linestyle="--",
                label="справедлива частка (за вагою)" if i == 0 else None)
    ax.set_xticks(range(len(pids)))
    ax.set_xticklabels([f"P{p}\nпріоритет {p - 1}" for p in pids])
    ax.tick_params(axis="x", length=0, labelcolor=TEXT)
    ax.grid(axis="x", visible=False)
    ax.set_ylabel("Частка процесора за перші 500 тіків, %")
    ax.set_title("Справедливість: 5 однакових процесів з різними пріоритетами")
    ax.legend(loc="upper right", fontsize=8.5)
    save(fig, "fig12_cfs_fairness.png")


def tables_new(out):
    rows = read("e7_quantum_switch.csv")
    out.append("\n## E7. Середнє очікування RR залежно від кванта і вартості перемикання\n")
    qs = sorted({int(r["quantum"]) for r in rows})
    out.append("| Перемикання | " + " | ".join(f"q={q}" for q in qs) + " |")
    out.append("|---" * (len(qs) + 1) + "|")
    for c in sorted({int(r["switch_cost"]) for r in rows}):
        vals = {int(r["quantum"]): r["avg_waiting"] for r in rows if int(r["switch_cost"]) == c}
        best = min((q for q in vals if q < MAX_BURST), key=lambda q: float(vals[q]))
        cells = [("**" + fmt(vals[q], 1) + "**") if q == best else fmt(vals[q], 1) for q in qs]
        out.append(f"| {c} тік | " + " | ".join(cells) + " |")
    out.append("\nЖирним — оптимальний квант для кожної вартості перемикання (серед q < 60; "
               "при q ≥ 60, тобто не меншому за найдовший процес, RR збігається з FCFS).")

    rows = read("e7b_switch_all.csv")
    out.append("\n## E7б. Усі алгоритми з вартістю перемикання "
               "(очікування / % часу на перемикання)\n")
    out.append("| Алгоритм | 0 тіків | 1 тік | 2 тіки |\n|---|---|---|---|")
    for a in ALGOS:
        cells = []
        for c in (0, 1, 2):
            r = next(r for r in rows if r["algorithm"] == a and int(r["switch_cost"]) == c)
            cells.append(f"{fmt(r['avg_waiting'], 1)} / {fmt(r['switch_overhead'], 1)} %")
        out.append(f"| {a} | " + " | ".join(cells) + " |")

    rows = read("e7c_cfs_granularity.csv")
    out.append("\n## E7в. CFS: мінімальний квант (очікування / відгук / % на перемикання)\n")
    out.append("| Мін. квант | 0 тіків | 1 тік | 2 тіки |\n|---|---|---|---|")
    for g in (1, 2, 4, 8):
        cells = []
        for c in (0, 1, 2):
            r = next(r for r in rows
                     if int(r["min_granularity"]) == g and int(r["switch_cost"]) == c)
            cells.append(f"{fmt(r['avg_waiting'], 1)} / {fmt(r['avg_response'], 1)} / "
                         f"{fmt(r['switch_overhead'], 1)} %")
        out.append(f"| {g} | " + " | ".join(cells) + " |")

    rows = read("e8_fairness.csv")
    jain = {r["algorithm"]: r["jain_index"] for r in read("e8_jain.csv")}
    algos = list(dict.fromkeys(r["algorithm"] for r in rows))
    out.append("\n## E8. Частка процесора за перші 500 тіків, % (5 процесів, burst 400)\n")
    out.append("| Процес (пріоритет) | Справедлива | " + " | ".join(algos) + " |")
    out.append("|---" * (len(algos) + 2) + "|")
    for pid in sorted({int(r["pid"]) for r in rows}):
        rr = [r for r in rows if int(r["pid"]) == pid]
        out.append(f"| P{pid} ({pid - 1}) | {fmt(rr[0]['ideal'], 1)} | " +
                   " | ".join(fmt(next(r for r in rr if r["algorithm"] == a)["share"], 1)
                              for a in algos) + " |")
    out.append("| **Індекс Джейна** | 1,00 | " + " | ".join(fmt(jain[a]) for a in algos) + " |")


# ---------------------------------------------------------------------------
# Таблиці у форматі Markdown (для вставки в записку)
# ---------------------------------------------------------------------------
def fmt(x, digits=2):
    return f"{float(x):.{digits}f}".replace(".", ",")


def tables():
    out = ["# Таблиці результатів експериментів\n",
           "Згенеровано experiments/make_plots.py. Кожне число — середнє по 30 "
           "випадкових наборах (seed 1–30).\n"]

    rows = read("e2_workloads.csv")
    out.append("\n## E2. Типи навантаження (n = 50, навантаження 0,9)\n")
    for code, label in dict.fromkeys((r["workload"], r["label"]) for r in rows):
        out.append(f"\n### {label}\n\n| Алгоритм | Очікування | Оборот | Відгук | Перемикань |\n"
                   "|---|---|---|---|---|")
        for r in (r for r in rows if r["workload"] == code):
            out.append(f"| {r['algorithm']} | {fmt(r['avg_waiting'])} | "
                       f"{fmt(r['avg_turnaround'])} | {fmt(r['avg_response'])} | "
                       f"{fmt(r['context_switches'], 1)} |")
        r0 = next(r for r in rows if r["workload"] == code)
        out.append(f"\nЗавантаження ЦП: {fmt(r0['cpu_utilization'], 1)} %, "
                   f"пропускна здатність: {fmt(r0['throughput'], 4)} процесів/тік.")

    for name, key, title in [("e3_load.csv", "load", "E3. Середнє очікування залежно від навантаження"),
                             ("e5_size.csv", "n", "E5. Середнє очікування залежно від кількості процесів")]:
        rows = read(name)
        keys = list(dict.fromkeys(r[key] for r in rows))
        out.append(f"\n## {title}\n\n| Алгоритм | " + " | ".join(
            fmt(k, 1) if key == "load" else k for k in keys) + " |")
        out.append("|---" * (len(keys) + 1) + "|")
        for a in ALGOS:
            vals = {r[key]: r["avg_waiting"] for r in rows if r["algorithm"] == a}
            out.append(f"| {a} | " + " | ".join(fmt(vals[k], 1) for k in keys) + " |")

    rows = read("e4_quantum.csv")
    out.append("\n## E4. Вплив кванта Round Robin\n\n| Квант | Очікування | Оборот | Відгук | Перемикань |\n"
               "|---|---|---|---|---|")
    for r in rows:
        out.append(f"| {r['quantum']} | {fmt(r['avg_waiting'])} | {fmt(r['avg_turnaround'])} | "
                   f"{fmt(r['avg_response'])} | {fmt(r['context_switches'], 1)} |")
    ref = read("e4_reference.csv")
    out.append("\nДля порівняння: " + "; ".join(
        f"{r['algorithm']} — очікування {fmt(r['avg_waiting'])}, відгук {fmt(r['avg_response'])}"
        for r in ref) + ".")

    rows = read("e6_aging.csv")
    out.append("\n## E6. Старіння (Priority-P, n = 200, навантаження 1,0)\n\n"
               "| Інтервал старіння | Сер. очікування | Макс. очікування | "
               "Важливі (0–2) | Неважливі (7–9) |\n|---|---|---|---|---|")
    for r in rows:
        lab = "вимкнено" if r["aging_interval"] == "0" else r["aging_interval"]
        out.append(f"| {lab} | {fmt(r['avg_waiting'], 1)} | {fmt(r['max_waiting'], 1)} | "
                   f"{fmt(r['avg_waiting_high_prio'], 1)} | {fmt(r['avg_waiting_low_prio'], 1)} |")

    tables_new(out)
    path = EXP / "tables.md"
    path.write_text("\n".join(out) + "\n", encoding="utf-8")
    print("  записано", path.relative_to(ROOT))


def main():
    fig_gantt()
    bars_by_workload("avg_waiting", "Середній час очікування для різних типів навантаження",
                     "Тіки", "fig2_workloads_waiting.png")
    bars_by_workload("avg_response", "Середній час відгуку для різних типів навантаження",
                     "Тіки", "fig3_workloads_response.png")
    e3 = read("e3_load.csv")
    lines(e3, "load", "avg_waiting", "Середній час очікування залежно від навантаження",
          "Навантаження на процесор (частка часу, потрібна процесам)", "Тіки",
          "fig4_load_waiting.png")
    lines(e3, "load", "avg_response",
          "Середній час відгуку залежно від навантаження (логарифмічна шкала)",
          "Навантаження на процесор (частка часу, потрібна процесам)", "Тіки",
          "fig5_load_response.png", logy=True)
    fig_quantum()
    lines(read("e5_size.csv"), "n", "avg_waiting",
          "Середній час очікування залежно від кількості процесів",
          "Кількість процесів (логарифмічна шкала)", "Тіки", "fig7_size_waiting.png", logx=True)
    fig_aging()
    fig_switch_quantum()
    fig_switch_all()
    fig_cfs_granularity()
    fig_fairness()
    tables()


if __name__ == "__main__":
    main()
