"""Auxiliary program for the final project: plots, timing table and RTA.

Reads the files written by ./main for each scenario prefix:
    <prefix>_y.dat               t_us  y1  y2  y3  u1  u2   (task b, 10 ms)
    <prefix>_x_r.dat             t_us  xr  yr  thr          (task i, 50 ms)
    <prefix>_timing_<task>.dat   k  latency_us  comp_us  resp_us

Produces in ./figures:
    trajectory.png      y(k) in the plane with the reference (item 4)
    y_k.png             y(k), x_r(t) and y_r(t) along the time (item 4)
    comp_time.png       computation time of each task, no load x with load
    jitter.png          activation jitter of (a), (b) and (i) along the time (log scale)
    timing_statistics.csv
and prints:
    item 5: mean, var, std, min and max of the computation time and of the
            activation jitter (latency) of each task, no load x with load
    item 7: response time analysis with the measured WCET

Usage: python3 plot_project.py [noload_prefix] [load_prefix]
       (defaults: noload load)
"""

import math
import os
import sys

import matplotlib.pyplot as plt
import pandas as pd

OUTPUT_DIR = "figures"

# Same order as the priorities (highest first). Period in ms, SCHED_FIFO priority
# and the shared variables (critical sections) used by the task.
TASKS = [
    ("a_dynamics", 1.0, 90, {"u", "torque"}),
    ("c_torque", 1.0, 85, {"u", "torque", "v_cmd_1", "v_cmd_2"}),
    ("d_v_cmd_1", 2.0, 80, {"u", "u_r", "v_cmd_1"}),
    ("e_v_cmd_2", 2.0, 80, {"u", "u_r", "v_cmd_2"}),
    ("b_kinematics", 10.0, 75, {"u", "x", "buffer"}),
    ("f_x_bar", 10.0, 70, {"x", "x_r", "x_bar"}),
    ("g_polar", 10.0, 65, {"x_bar", "polar"}),
    ("h_u_r", 10.0, 60, {"polar", "u_r"}),
    ("i_x_r", 50.0, 55, {"x_r", "buffer"}),
]

SCENARIO_STYLE = {
    "no load": {"color": "#2a78d6"},
    "with load": {"color": "#eb6834"},
}
REFERENCE_COLOR = "#52514e"

plt.rcParams.update({
    "figure.dpi": 150,
    "axes.grid": True,
    "grid.color": "#e4e3df",
    "grid.linewidth": 0.6,
    "axes.edgecolor": "#b5b4ae",
    "axes.labelcolor": "#0b0b0b",
    "xtick.color": "#52514e",
    "ytick.color": "#52514e",
    "axes.spines.top": False,
    "axes.spines.right": False,
    "lines.linewidth": 1.2,
    "legend.frameon": False,
})


def load_signals(prefix):
    y = pd.read_csv(f"{prefix}_y.dat", sep=r"\s+", header=None,
                    names=["t_us", "y1", "y2", "y3", "u1", "u2"])
    x_r = pd.read_csv(f"{prefix}_x_r.dat", sep=r"\s+", header=None,
                      names=["t_us", "xr", "yr", "thr"])
    y["t_s"] = y["t_us"] / 1e6
    x_r["t_s"] = x_r["t_us"] / 1e6
    return y, x_r


def load_timing(prefix):
    data = {}
    for name, *_ in TASKS:
        path = f"{prefix}_timing_{name}.dat"
        if not os.path.exists(path):
            return None
        data[name] = pd.read_csv(path, sep=r"\s+", header=None,
                                 names=["k", "latency_us", "comp_us", "resp_us"])
    return data


def wrap(angle):
    return (angle + math.pi) % (2 * math.pi) - math.pi


def save(fig, name):
    path = os.path.join(OUTPUT_DIR, name)
    fig.tight_layout()
    fig.savefig(path)
    plt.close(fig)
    print(f"saved {path}")


def plot_trajectory(y, x_r, title):
    fig, ax = plt.subplots(figsize=(6, 6))
    ax.plot(x_r["xr"], x_r["yr"], color=REFERENCE_COLOR, linestyle="--", label="reference (x_r, y_r)")
    ax.plot(y["y1"], y["y2"], color=SCENARIO_STYLE["no load"]["color"], label="robot y(k)")
    ax.plot(y["y1"].iloc[0], y["y2"].iloc[0], "o", color=SCENARIO_STYLE["no load"]["color"])
    ax.set_xlabel("x [m]")
    ax.set_ylabel("y [m]")
    ax.set_aspect("equal")
    ax.set_title(title, loc="left")
    ax.legend(loc="upper right", fontsize=8)
    save(fig, "trajectory.png")


def plot_y_k(y, x_r):
    fig, axes = plt.subplots(3, 1, figsize=(8, 6.6), sharex=True)
    # angles shown inside (-pi, pi], the same normalization used by the controller
    x_r = x_r.assign(thr=wrap(x_r["thr"]))
    y = y.assign(y3=wrap(y["y3"]))
    pairs = [("y1", "xr", "x [m]"), ("y2", "yr", "y [m]"), ("y3", "thr", "θ [rad], wrapped")]
    for ax, (robot, ref, label) in zip(axes, pairs):
        ax.step(x_r["t_s"], x_r[ref], where="post", color=REFERENCE_COLOR, linestyle="--",
                linewidth=0.9, label="reference")
        ax.step(y["t_s"], y[robot], where="post", color=SCENARIO_STYLE["no load"]["color"],
                label="y(k)")
        ax.set_ylabel(label)
    axes[0].legend(loc="upper right", fontsize=8)
    axes[0].set_title("Sampled output y(k) and reference", loc="left")
    axes[-1].set_xlabel("t [s]")
    save(fig, "y_k.png")


def tracking_error(y, x_r):
    """Distance between the robot and the reference (last reference value)."""
    ref = pd.merge_asof(y[["t_us", "y1", "y2"]], x_r[["t_us", "xr", "yr"]], on="t_us")
    error = ((ref["y1"] - ref["xr"]) ** 2 + (ref["y2"] - ref["yr"]) ** 2) ** 0.5
    return ref["t_us"] / 1e6, error


def statistics_table(scenarios):
    rows = []
    for scenario, data in scenarios.items():
        for name, *_ in TASKS:
            df = data[name]
            row = {"scenario": scenario, "task": name}
            for column, label in (("comp_us", "C"), ("latency_us", "J")):
                values = df[column]
                row[f"{label} mean"] = values.mean()
                row[f"{label} var"] = values.var()
                row[f"{label} std"] = values.std()
                row[f"{label} min"] = values.min()
                row[f"{label} max"] = values.max()
            row["misses"] = int((df["resp_us"] > dict((t[0], t[1]) for t in TASKS)[name] * 1000).sum())
            rows.append(row)
    return pd.DataFrame(rows).set_index(["scenario", "task"])


def plot_comp_time(scenarios):
    fig, axes = plt.subplots(len(TASKS), 1, figsize=(8, 1.6 * len(TASKS)), sharex=False)
    order = sorted(scenarios, key=lambda s: s != "with load")
    for ax, (name, period, *_) in zip(axes, TASKS):
        for scenario in order:
            df = scenarios[scenario][name]
            ax.plot(df["k"], df["comp_us"], color=SCENARIO_STYLE[scenario]["color"],
                    linewidth=0.6, label=scenario)
        ax.set_ylabel("C [µs]")
        ax.set_title(f"{name} (T = {period:g} ms)", loc="left", fontsize=9)
    axes[0].legend(loc="upper right", fontsize=8)
    axes[-1].set_xlabel("k")
    save(fig, "comp_time.png")


def plot_jitter(scenarios):
    """Activation jitter along the time of one task of each period group."""
    selected = [("a_dynamics", "(a) dynamics"), ("b_kinematics", "(b) kinematics"),
                ("i_x_r", "(i) reference")]
    periods = dict((t[0], t[1]) for t in TASKS)
    fig, axes = plt.subplots(len(selected), 1, figsize=(8, 6), sharex=True)
    order = sorted(scenarios, key=lambda s: s != "no load")
    for ax, (name, label) in zip(axes, selected):
        for scenario in order:
            df = scenarios[scenario][name]
            ax.plot(df["k"] * periods[name] / 1000, df["latency_us"], linewidth=0.5,
                    color=SCENARIO_STYLE[scenario]["color"], label=scenario)
        ax.set_yscale("log")
        ax.set_ylabel("J [µs]")
        ax.set_title(f"{label}, T = {periods[name]:g} ms", loc="left", fontsize=9)
    axes[0].legend(loc="upper right", fontsize=8)
    axes[-1].set_xlabel("t [s]")
    save(fig, "jitter.png")


def response_time_analysis(wcet_us):
    """R = C + B + sum over higher (or equal) priority j of ceil(R / T_j) * C_j.

    B (blocking) is computed in two ways:
      B_icpp:   what the code uses, the Immediate Ceiling Priority Protocol. The
                ceiling of a semaphore is the highest priority of its users. Task i
                can be blocked once, by one critical section of a lower priority
                task (or of the logger) on a semaphore whose ceiling is >= the
                priority of i, even if i does not use that semaphore. The critical
                section is bounded by the whole C of the task.
      B_plain:  for comparison, plain semaphores without a protocol: while the
                lower task holds the semaphore, the tasks with priority between
                the two can preempt it (priority inversion), so their C is added too.
    The logger is not real time but uses the log queue (raised to its ceiling
    inside the critical section): its critical section (one buffer_take) is
    counted as 10 µs.
    """
    logger_cs_us = 10.0
    ceiling = {}
    for _, _, prio_t, resources_t in TASKS:
        for res in resources_t:
            ceiling[res] = max(ceiling.get(res, 0), prio_t)
    results = []
    for i, (name, period, prio, resources) in enumerate(TASKS):
        lower = [t for t in TASKS[i + 1:] if t[2] < prio]
        sharing = [t for t in lower if t[3] & resources]
        b_icpp = max([wcet_us[t[0]] for t in lower
                      if any(ceiling[res] >= prio for res in t[3])], default=0.0)
        if ceiling["buffer"] >= prio:
            b_icpp = max(b_icpp, logger_cs_us)
        b_plain = 0.0
        for t in sharing:
            between = [m for m in TASKS if t[2] < m[2] < prio]
            b_plain = max(b_plain, wcet_us[t[0]] + sum(wcet_us[m[0]] for m in between))
        if "buffer" in resources:
            between = [m for m in TASKS if m[2] < prio]
            b_plain = max(b_plain, logger_cs_us + sum(wcet_us[m[0]] for m in between))

        higher = [t for t in TASKS if t[2] >= prio and t[0] != name]
        row = {"task": name, "T_ms": period, "prio": prio, "C_us": wcet_us[name]}
        for label, blocking in (("icpp", b_icpp), ("plain", b_plain)):
            r = wcet_us[name] + blocking
            while True:
                new_r = wcet_us[name] + blocking + sum(
                    math.ceil(r / (t[1] * 1000)) * wcet_us[t[0]] for t in higher)
                if new_r == r or new_r > period * 1000:
                    r = new_r
                    break
                r = new_r
            row[f"B_{label}_us"] = blocking
            row[f"R_{label}_us"] = r
            row[f"ok_{label}"] = r <= period * 1000
        results.append(row)
    utilization = sum(wcet_us[t[0]] / (t[1] * 1000) for t in TASKS)
    return pd.DataFrame(results).set_index("task"), utilization


def main():
    prefixes = sys.argv[1:3] if len(sys.argv) > 1 else ["noload", "load"]
    names = ["no load", "with load"]

    scenarios = {}
    for name, prefix in zip(names, prefixes):
        data = load_timing(prefix)
        if data is None:
            print(f"warning: skipping prefix '{prefix}', timing files missing", file=sys.stderr)
            continue
        scenarios[name] = data
    if not scenarios:
        print("error: no scenario could be loaded", file=sys.stderr)
        return 1

    os.makedirs(OUTPUT_DIR, exist_ok=True)

    # item 4: uses the first scenario that has the signal files
    for name, prefix in zip(names, prefixes):
        if os.path.exists(f"{prefix}_y.dat") and os.path.exists(f"{prefix}_x_r.dat"):
            y, x_r = load_signals(prefix)
            plot_trajectory(y, x_r, f"Robot and reference in the plane ({name})")
            plot_y_k(y, x_r)
            t, error = tracking_error(y, x_r)
            print(f"\nPosition error ({name}): max after 5 s = {error[t > 5].max():.3f} m, "
                  f"mean after 5 s = {error[t > 5].mean():.3f} m")
            break

    # item 5
    table = statistics_table(scenarios)
    print("\nComputation time C and activation jitter J = start - (t0 + kT) [µs; var in µs²]\n")
    print(table.round(2).to_string())
    table.round(3).to_csv(os.path.join(OUTPUT_DIR, "timing_statistics.csv"))
    plot_comp_time(scenarios)
    plot_jitter(scenarios)

    # item 7: WCET = largest computation time measured in any scenario
    wcet_us = {name: max(data[name]["comp_us"].max() for data in scenarios.values())
               for name, *_ in TASKS}
    rta, utilization = response_time_analysis(wcet_us)
    print(f"\nResponse time analysis (one core), U = {utilization:.3f}\n")
    print(rta.round(1).to_string())
    rta.round(3).to_csv(os.path.join(OUTPUT_DIR, "rta.csv"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
