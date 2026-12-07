"""Серія експериментів для курсової (крок 6).

Що робить скрипт:
  1. Генерує набори процесів різних типів і зберігає їх у data/experiments/
     (щоб будь-який експеримент можна було повторити вручну через меню програми).
  2. Запускає scheduler.exe на кожному наборі (режим командного рядка).
  3. Усереднює результати по кількох випадкових наборах (різні seed)
     і записує зведені таблиці в results/experiments/.

Запуск (з папки курсової):  python experiments/run_experiments.py
Потрібен лише Python 3 (без додаткових бібліотек) і зібраний scheduler.exe.
"""

import csv
import random
import shutil
import statistics
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXE = ROOT / "scheduler.exe"
DATA = ROOT / "data" / "experiments"
OUT = ROOT / "results" / "experiments"

SEEDS = range(1, 31)          # кожна точка — середнє по 30 випадкових наборах
ALGOS = ["FCFS", "SJF", "SRTF", "RR(q=2)", "Priority", "Priority-P", "MLFQ(3)", "CFS"]
METRICS = ["avg_waiting", "avg_turnaround", "avg_response",
           "cpu_utilization", "throughput", "context_switches", "switch_time", "total_time"]


# ---------------------------------------------------------------------------
# Генерація наборів процесів
# ---------------------------------------------------------------------------
def burst_short(rng):
    return rng.randint(1, 5)            # середнє 3


def burst_long(rng):
    return rng.randint(20, 50)          # середнє 35


def burst_mixed(rng):
    # 80 % коротких (1..5) і 20 % довгих (30..60) — як у реальних системах:
    # більшість задач короткі, але трапляються «важкі». Середнє = 11.4
    return rng.randint(1, 5) if rng.random() < 0.8 else rng.randint(30, 60)


MEAN_BURST = {"short": 3.0, "long": 35.0, "mixed": 11.4}
BURST_FN = {"short": burst_short, "long": burst_long, "mixed": burst_mixed}


def generate(kind, n, seed, load, io_fraction=0.0, convoy=False):
    """Повертає список процесів (pid, arrival, burst, priority, io_at, io_dur).

    load — навантаження на процесор: середній burst / середній проміжок між
    приходами. load = 0.9 означає, що процесор зайнятий ~90 % часу;
    load > 1 — процеси приходять швидше, ніж процесор встигає їх обробити.
    Проміжки між приходами — випадкові з експоненційним розподілом
    (класична модель «потоку Пуассона» з теорії масового обслуговування).

    Метод спільних випадкових чисел: при тому самому seed самі процеси
    (burst, пріоритети, I/O) ОДНАКОВІ для будь-якого load і n, змінюється лише
    густота їхнього приходу (а для меншого n береться початок того самого
    списку). Тому різниця між точками графіка пояснюється саме зміною
    параметра, а не тим, що випадково трапились інші процеси.
    """
    rng = random.Random(f"jobs-{kind}-{seed}-{io_fraction}-{convoy}")
    gaps = random.Random(f"gaps-{seed}")
    mean_gap = MEAN_BURST[kind] / load
    procs = []
    t = 0
    for pid in range(1, n + 1):
        if convoy and pid == 1:
            burst = 100                  # «вантажівка» на початку черги
        else:
            burst = BURST_FN[kind](rng)
            if pid > 1:
                t += round(gaps.expovariate(1.0) * mean_gap)
        prio = rng.randint(0, 9)
        io_at = io_dur = None
        if io_fraction > 0 and burst >= 2 and rng.random() < io_fraction:
            io_at = rng.randint(1, burst - 1)
            io_dur = rng.randint(1, 10)
        procs.append((pid, t, burst, prio, io_at, io_dur))
    return procs


def save(procs, name, comment):
    DATA.mkdir(parents=True, exist_ok=True)
    path = DATA / f"{name}.txt"
    with open(path, "w", encoding="utf-8") as f:
        f.write(f"# {comment}\n# pid arrival burst priority [io_at io_duration]\n")
        for pid, arr, burst, prio, io_at, io_dur in procs:
            line = f"{pid} {arr} {burst} {prio}"
            if io_at is not None:
                line += f" {io_at} {io_dur}"
            f.write(line + "\n")
    return path


# ---------------------------------------------------------------------------
# Запуск симулятора
# ---------------------------------------------------------------------------
def run(dataset_path, extra_args=()):
    """Прогнати всі алгоритми на наборі. Повертає (метрики, процеси, діаграма Ганта)."""
    tmp = Path(tempfile.mkdtemp())
    try:
        prefix = tmp / "run"
        cmd = [str(EXE), "--file", str(dataset_path), "--quiet", "--csv", str(prefix),
               *map(str, extra_args)]
        res = subprocess.run(cmd, cwd=ROOT, capture_output=True)
        if res.returncode != 0:
            raise RuntimeError(f"помилка запуску {cmd}:\n{res.stdout.decode('utf-8', 'replace')}")
        with open(f"{prefix}_metrics.csv", encoding="utf-8") as f:
            metrics = list(csv.DictReader(f))
        with open(f"{prefix}_processes.csv", encoding="utf-8") as f:
            processes = list(csv.DictReader(f))
        with open(f"{prefix}_gantt.csv", encoding="utf-8") as f:
            gantt = list(csv.DictReader(f))
        return metrics, processes, gantt
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def average(rows_per_seed, algo_filter=None):
    """Усереднити метрики по seed. Повертає {алгоритм: {метрика: середнє}}."""
    acc = {}
    for rows in rows_per_seed:
        for r in rows:
            a = r["algorithm"]
            if algo_filter and not algo_filter(a):
                continue
            for m in METRICS:
                acc.setdefault(a, {}).setdefault(m, []).append(float(r[m]))
    return {a: {m: statistics.mean(v) for m, v in ms.items()} for a, ms in acc.items()}


def write_csv(path, header, rows):
    OUT.mkdir(parents=True, exist_ok=True)
    with open(path, "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(header)
        for row in rows:
            w.writerow([f"{x:.4f}" if isinstance(x, float) else x for x in row])
    print("  записано", path.relative_to(ROOT))


# ---------------------------------------------------------------------------
# Експерименти
# ---------------------------------------------------------------------------
def e1_example():
    """E1. Приклад з конспекту + діаграми Ганта для малюнка."""
    print("E1: приклад з конспекту")
    OUT.mkdir(parents=True, exist_ok=True)
    subprocess.run([str(EXE), "--file", "data/example.txt", "--quiet",
                    "--csv", "results/experiments/e1_example"], cwd=ROOT, check=True)


WORKLOADS = [
    # (код, підпис, тип burst, частка I/O, convoy)
    ("short", "Короткі", "short", 0.0, False),
    ("long", "Довгі", "long", 0.0, False),
    ("mixed", "Змішані", "mixed", 0.0, False),
    ("convoy", "Конвой", "short", 0.0, True),
    ("io", "Змішані + I/O", "mixed", 0.5, False),
]


def e2_workloads():
    """E2. Різні типи навантаження: n = 50, load = 0.9."""
    print("E2: типи навантаження")
    rows = []
    for code, label, kind, io, convoy in WORKLOADS:
        per_seed = []
        for s in SEEDS:
            procs = generate(kind, 50, s, 0.9, io, convoy)
            path = save(procs, f"e2_{code}_s{s}", f"E2 {label}, n=50, load=0.9, seed={s}")
            per_seed.append(run(path)[0])
        avg = average(per_seed)
        for a in ALGOS:
            rows.append([code, label, a] + [avg[a][m] for m in METRICS])
    write_csv(OUT / "e2_workloads.csv", ["workload", "label", "algorithm"] + METRICS, rows)


LOADS = [0.5, 0.6, 0.7, 0.8, 0.9, 1.0, 1.1]


def e3_load():
    """E3. Вплив навантаження: змішані процеси, n = 100, load 0.5..1.1."""
    print("E3: навантаження")
    rows = []
    for load in LOADS:
        per_seed = []
        for s in SEEDS:
            procs = generate("mixed", 100, s, load)
            path = save(procs, f"e3_load{load}_s{s}", f"E3 змішані, n=100, load={load}, seed={s}")
            per_seed.append(run(path)[0])
        avg = average(per_seed)
        for a in ALGOS:
            rows.append([load, a] + [avg[a][m] for m in METRICS])
    write_csv(OUT / "e3_load.csv", ["load", "algorithm"] + METRICS, rows)


QUANTA = [1, 2, 4, 8, 16, 32, 64, 128]


def e4_quantum():
    """E4. Вплив кванта Round Robin: набори з E3 при load = 0.9."""
    print("E4: квант Round Robin")
    rows = []
    paths = [DATA / f"e3_load0.9_s{s}.txt" for s in SEEDS]
    fcfs = sjf = None
    for q in QUANTA:
        per_seed = [run(p, ["--rr", q])[0] for p in paths]
        avg = average(per_seed)
        rr = avg[f"RR(q={q})"]
        fcfs, sjf = avg["FCFS"], avg["SRTF"]
        rows.append([q] + [rr[m] for m in METRICS])
    write_csv(OUT / "e4_quantum.csv", ["quantum"] + METRICS, rows)
    # Еталони для порівняння на графіку
    write_csv(OUT / "e4_reference.csv", ["algorithm"] + METRICS,
              [["FCFS"] + [fcfs[m] for m in METRICS], ["SRTF"] + [sjf[m] for m in METRICS]])


SIZES = [10, 25, 50, 100, 250, 500, 1000]


def e5_size():
    """E5. Кількість процесів: змішані, load = 0.9, n = 10..1000."""
    print("E5: кількість процесів")
    rows = []
    for n in SIZES:
        per_seed = []
        for s in SEEDS:
            procs = generate("mixed", n, s, 0.9)
            path = save(procs, f"e5_n{n}_s{s}", f"E5 змішані, n={n}, load=0.9, seed={s}")
            per_seed.append(run(path)[0])
        avg = average(per_seed)
        for a in ALGOS:
            rows.append([n, a] + [avg[a][m] for m in METRICS])
    write_csv(OUT / "e5_size.csv", ["n", "algorithm"] + METRICS, rows)


AGING = [0, 100, 50, 20, 10, 5]


def e6_aging():
    """E6. Голодування і старіння: пріоритетний з витісненням,
    змішані процеси, n = 200, load = 1.0 (процесор перевантажений)."""
    print("E6: старіння")
    paths = []
    for s in SEEDS:
        procs = generate("mixed", 200, s, 1.0)
        paths.append(save(procs, f"e6_s{s}", f"E6 змішані, n=200, load=1.0, seed={s}"))
    rows = []
    for aging in AGING:
        avg_w, max_w, low_w, high_w = [], [], [], []
        for p in paths:
            procs = run(p, ["--aging", aging])[1]
            rows_p = [r for r in procs if r["algorithm"].startswith("Priority-P")]
            waits = [int(r["waiting"]) for r in rows_p]
            low = [int(r["waiting"]) for r in rows_p if int(r["priority"]) >= 7]
            high = [int(r["waiting"]) for r in rows_p if int(r["priority"]) <= 2]
            avg_w.append(statistics.mean(waits))
            max_w.append(max(waits))
            low_w.append(statistics.mean(low))
            high_w.append(statistics.mean(high))
        rows.append([aging, statistics.mean(avg_w), statistics.mean(max_w),
                     statistics.mean(high_w), statistics.mean(low_w)])
    write_csv(OUT / "e6_aging.csv",
              ["aging_interval", "avg_waiting", "max_waiting",
               "avg_waiting_high_prio", "avg_waiting_low_prio"], rows)


QUANTA_E7 = [1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64]
SWITCH_COSTS = [0, 1, 2]


def e7_quantum_switch():
    """E7. Оптимальний квант RR з урахуванням вартості перемикання контексту.
    Набори з E3 при навантаженні 0.9 (змішані процеси, n = 100)."""
    print("E7: квант RR і вартість перемикання")
    paths = [DATA / f"e3_load0.9_s{s}.txt" for s in SEEDS]
    rows = []
    for c in SWITCH_COSTS:
        for q in QUANTA_E7:
            per_seed = [run(p, ["--rr", q, "--switch-cost", c])[0] for p in paths]
            rr = average(per_seed)[f"RR(q={q})"]
            overhead = 100.0 * rr["switch_time"] / rr["total_time"]
            rows.append([c, q] + [rr[m] for m in METRICS] + [overhead])
    write_csv(OUT / "e7_quantum_switch.csv",
              ["switch_cost", "quantum"] + METRICS + ["switch_overhead"], rows)

    # E7б. Як вартість перемикання впливає на всі алгоритми (ті самі набори).
    rows = []
    for c in SWITCH_COSTS:
        avg = average([run(p, ["--switch-cost", c])[0] for p in paths])
        for a in ALGOS:
            m = avg[a]
            rows.append([c, a] + [m[k] for k in METRICS] +
                        [100.0 * m["switch_time"] / m["total_time"]])
    write_csv(OUT / "e7b_switch_all.csv",
              ["switch_cost", "algorithm"] + METRICS + ["switch_overhead"], rows)

    # E7в. CFS: мінімальний квант (гранулярність) рятує від частих перемикань.
    rows = []
    for c in SWITCH_COSTS:
        for g in [1, 2, 4, 8]:
            m = average([run(p, ["--switch-cost", c, "--cfs-min", g])[0] for p in paths])["CFS"]
            rows.append([c, g] + [m[k] for k in METRICS] +
                        [100.0 * m["switch_time"] / m["total_time"]])
    write_csv(OUT / "e7c_cfs_granularity.csv",
              ["switch_cost", "min_granularity"] + METRICS + ["switch_overhead"], rows)


FAIR_WINDOW = 500


def e8_fairness():
    """E8. Справедливість розподілу процесора: 5 «важких» процесів (burst 400)
    з пріоритетами 0..4 приходять одночасно. Яку частку процесора кожен
    отримав за перші 500 тіків (усі ще працюють)?
    «Справедлива» частка — пропорційна вазі пріоритету 1024 / 1.25^p (як у CFS)."""
    print("E8: справедливість")
    procs = [(pid, 0, 400, pid - 1, None, None) for pid in range(1, 6)]
    path = save(procs, "e8_fair", "E8 п'ять процесів burst=400, пріоритети 0..4")
    weights = {pid: 1024 / 1.25 ** (pid - 1) for pid in range(1, 6)}
    total_w = sum(weights.values())
    _, _, gantt = run(path)
    share_rows, jain_rows = [], []
    for a in ["FCFS", "RR(q=2)", "Priority-P", "MLFQ(3)", "CFS"]:
        got = {pid: 0 for pid in weights}
        for g in gantt:
            if g["algorithm"] != a or int(g["pid"]) not in got:
                continue
            s, e = int(g["start"]), min(int(g["end"]), FAIR_WINDOW)
            if s < e:
                got[int(g["pid"])] += e - s
        x = []
        for pid, w in weights.items():
            share = 100.0 * got[pid] / FAIR_WINDOW
            ideal = 100.0 * w / total_w
            share_rows.append([a, pid, pid - 1, share, ideal])
            x.append(share / ideal)
        jain = sum(x) ** 2 / (len(x) * sum(v * v for v in x))  # індекс Джейна (1 — ідеально)
        jain_rows.append([a, jain])
    write_csv(OUT / "e8_fairness.csv", ["algorithm", "pid", "priority", "share", "ideal"], share_rows)
    write_csv(OUT / "e8_jain.csv", ["algorithm", "jain_index"], jain_rows)


def main():
    if not EXE.exists():
        raise SystemExit("Не знайдено scheduler.exe — спочатку запустіть build.bat")
    if DATA.exists():
        shutil.rmtree(DATA)  # набори перегенеровуються з тими самими seed
    e1_example()
    e2_workloads()
    e3_load()
    e4_quantum()
    e5_size()
    e6_aging()
    e7_quantum_switch()
    e8_fairness()
    print("Готово. Графіки: python experiments/make_plots.py")


if __name__ == "__main__":
    main()
