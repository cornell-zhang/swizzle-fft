# Copyright SwizzleFFT authors.
# SPDX-License-Identifier: MIT
"""Latency-throughput plots in the style of Fig. 3 and Fig. 4."""
import os

BASELINE = ("#946500", "s", "--")
BLUE = "#38599A"
GREEN = "#007A5B"
OURS = ("#BB284B", "o", "-")


def pyplot():
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    plt.rcParams.update({
        "font.family": "STIXGeneral", "mathtext.fontset": "stix", "font.size": 7,
        "axes.labelsize": 7, "axes.titlesize": 7.5, "legend.fontsize": 7, "xtick.labelsize": 6.5,
        "ytick.labelsize": 6.5, "pdf.fonttype": 42, "axes.linewidth": .6, "lines.linewidth": 1,
        "lines.markersize": 3})
    return plt


def performance_plot(path, panels, styles, height=1.56, top=.79, pad=6):
    """Two log-log panels. A panel is (title, curves, xticks, yticks, xlim, ylim). A curve is
    (label, points, labels), with points (W, GSa/s, us) and labels {W: offset of its text}.
    A label far from its point gets a leader line."""
    plt = pyplot()
    from matplotlib.lines import Line2D
    from matplotlib.ticker import FuncFormatter, NullFormatter
    fig, axes = plt.subplots(1, 2, figsize=(3.36, height))
    for i, (ax, (title, curves, xticks, yticks, xlim, ylim)) in enumerate(zip(axes, panels)):
        ax.set_xscale("log")
        ax.set_yscale("log")
        ax.set_title(title, pad=pad)
        ax.set_xlabel("Throughput (Gsamples/s)")
        if i == 0:
            ax.set_ylabel(r"Latency ($\mu$s)")
        ax.grid(which="major", color="#cccccc", lw=.5, ls="--")
        ax.grid(which="minor", color="#eeeeee", lw=.35)
        ax.set_axisbelow(True)
        ax.margins(x=.15, y=.2)
        for axis in (ax.xaxis, ax.yaxis):
            axis.set_minor_formatter(NullFormatter())
            axis.set_major_formatter(FuncFormatter(lambda value, _: "%g" % value))
        for label, points, widths in curves:
            color, marker, line = styles[label]
            ax.plot([p[1] for p in points], [p[2] for p in points], color=color, marker=marker, ls=line,
                    zorder=3)
            for w, x, y in points:
                if w in widths:
                    leader = dict(arrowstyle="-", color=color, lw=.6, shrinkA=1, shrinkB=2)
                    far = max(map(abs, widths[w])) >= 12
                    ax.annotate(str(w), (x, y), xytext=widths[w], textcoords="offset points", ha="center",
                                va="center", color=color, fontsize=6, zorder=4,
                                arrowprops=leader if far else None)
        ax.set_xticks(xticks)
        ax.set_yticks(yticks)
        if xlim:
            ax.set_xlim(xlim)
        ax.set_ylim(ylim)
    fig.legend(handles=[Line2D([], [], color=c, marker=k, ls=l, label=label)
                        for label, (c, k, l) in styles.items()],
               loc="upper center", ncol=4, frameon=False, bbox_to_anchor=(.52, 1.015), handlelength=1.4,
               columnspacing=.9, handletextpad=.35)
    fig.subplots_adjust(left=.14, right=.99, bottom=.23, top=top, wspace=.46)
    for extension in ("pdf", "png"):
        fig.savefig("%s.%s" % (path, extension), dpi=220, bbox_inches="tight", pad_inches=.035)
    plt.close(fig)
    return os.path.abspath(path + ".pdf")
