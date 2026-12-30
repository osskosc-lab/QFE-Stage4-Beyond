#!/usr/bin/env python3
"""Pure-Python SVG publication figure generator + headless Chrome 2x PNG rasterizer
for QFE-Stage4-Beyond. Zero external Python plotting dependencies.
"""
import html
import json
import math
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RESULTS = ROOT / "results"
FIGURES = ROOT / "figures"

# Okabe-Ito colorblind-safe palette on crisp white canvas
C_BLUE   = "#0072B2"
C_ORANGE = "#E69F00"
C_GREEN  = "#009E73"
C_VERM   = "#D55E00"
C_PURPLE = "#CC79A7"
C_SKY    = "#56B4E9"
C_INK    = "#1A202C"
C_MUTED  = "#4A5568"
C_GRID   = "#E2E8F0"
C_AXIS   = "#2D3748"
C_BG_SUB = "#F7FAFC"
C_WARN   = "#B7791F"
C_PASS   = "#22543D"
C_PASSBG = "#E6FFFA"
C_FAIL   = "#9B2C2C"
C_FAILBG = "#FFF5F5"

FONT = "'Inter', 'DejaVu Sans', 'Noto Sans CJK JP', Arial, sans-serif"
MONO = "'DejaVu Sans Mono', 'JetBrains Mono', monospace"


def esc(s) -> str:
    return html.escape(str(s))


class SVG:
    def __init__(self, w: int, h: int, bg: str = "#FFFFFF"):
        self.w = w
        self.h = h
        self.parts = [
            f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" '
            f'viewBox="0 0 {w} {h}" style="background:{bg};font-family:{FONT};">',
            '<defs>',
            '<marker id="arrow" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">',
            f'<path d="M 0 1 L 10 5 L 0 9 z" fill="{C_MUTED}"/>',
            '</marker>',
            '</defs>',
            f'<rect width="{w}" height="{h}" fill="{bg}"/>',
        ]

    def add(self, s: str):
        self.parts.append(s)

    def rect(self, x, y, w, h, fill="none", stroke="none", sw=1, rx=0, op=1.0, dash=""):
        da = f' stroke-dasharray="{dash}"' if dash else ""
        self.add(
            f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" rx="{rx}" '
            f'fill="{fill}" stroke="{stroke}" stroke-width="{sw}" opacity="{op}"{da}/>'
        )

    def line(self, x1, y1, x2, y2, stroke=C_AXIS, sw=1.2, dash="", op=1.0, marker_end=""):
        da = f' stroke-dasharray="{dash}"' if dash else ""
        me = f' marker-end="url(#{marker_end})"' if marker_end else ""
        self.add(
            f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" '
            f'stroke="{stroke}" stroke-width="{sw}" opacity="{op}"{da}{me}/>'
        )

    def polyline(self, pts, stroke=C_BLUE, sw=2.0, dash="", op=1.0, fill="none"):
        if len(pts) < 2:
            return
        d = " ".join(f"{x:.1f},{y:.1f}" for x, y in pts)
        da = f' stroke-dasharray="{dash}"' if dash else ""
        self.add(
            f'<polyline points="{d}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}" '
            f'stroke-linejoin="round" stroke-linecap="round" opacity="{op}"{da}/>'
        )

    def circle(self, cx, cy, r=3.5, fill=C_BLUE, stroke="#FFFFFF", sw=1.0, op=1.0):
        self.add(
            f'<circle cx="{cx:.1f}" cy="{cy:.1f}" r="{r:.1f}" fill="{fill}" '
            f'stroke="{stroke}" stroke-width="{sw}" opacity="{op}"/>'
        )

    def diamond(self, cx, cy, r=4.5, fill=C_ORANGE, stroke="#FFFFFF", sw=1.0):
        pts = f"{cx:.1f},{cy-r:.1f} {cx+r:.1f},{cy:.1f} {cx:.1f},{cy+r:.1f} {cx-r:.1f},{cy:.1f}"
        self.add(f'<polygon points="{pts}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}"/>')

    def square(self, cx, cy, r=3.8, fill=C_GREEN, stroke="#FFFFFF", sw=1.0):
        self.rect(cx - r, cy - r, 2 * r, 2 * r, fill=fill, stroke=stroke, sw=sw)

    def text(self, x, y, s, size=12, fill=C_INK, weight="normal", anchor="start", mono=False, rotate=0):
        ff = f' font-family="{MONO}"' if mono else ""
        tr = f' transform="rotate({rotate} {x:.1f} {y:.1f})"' if rotate else ""
        self.add(
            f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" fill="{fill}" '
            f'font-weight="{weight}" text-anchor="{anchor}"{ff}{tr}>{esc(s)}</text>'
        )

    def error_bar(self, cx, y_lo, y_hi, color, sw=1.5, cap=4.0):
        self.line(cx, y_lo, cx, y_hi, stroke=color, sw=sw)
        self.line(cx - cap, y_lo, cx + cap, y_lo, stroke=color, sw=sw)
        self.line(cx - cap, y_hi, cx + cap, y_hi, stroke=color, sw=sw)

    def save(self, path: Path):
        self.parts.append("</svg>")
        path.write_text("\n".join(self.parts), encoding="utf-8")


def draw_axes(svg: SVG, px, py, pw, ph, xticks, yticks, xlabel, ylabel, title,
              xmap, ymap, yright_ticks=None, yright_map=None, yright_label="", yright_color=C_VERM):
    svg.rect(px, py, pw, ph, fill="#FFFFFF", stroke=C_AXIS, sw=1.2)
    # Grid & yticks
    for val, lbl in yticks:
        yy = ymap(val)
        if py + 1 < yy < py + ph - 1:
            svg.line(px, yy, px + pw, yy, stroke=C_GRID, sw=1.0)
        svg.line(px - 4, yy, px, yy, stroke=C_AXIS, sw=1.1)
        svg.text(px - 8, yy + 4, lbl, size=11.5, fill=C_MUTED, anchor="end")
    # xticks
    for val, lbl in xticks:
        xx = xmap(val)
        if px + 1 < xx < px + pw - 1:
            svg.line(xx, py, xx, py + ph, stroke=C_GRID, sw=1.0)
        svg.line(xx, py + ph, xx, py + ph + 4, stroke=C_AXIS, sw=1.1)
        svg.text(xx, py + ph + 18, lbl, size=11.5, fill=C_MUTED, anchor="middle")
    # Optional right axis
    if yright_ticks and yright_map:
        for val, lbl in yright_ticks:
            yy = yright_map(val)
            svg.line(px + pw, yy, px + pw + 4, yy, stroke=yright_color, sw=1.1)
            svg.text(px + pw + 8, yy + 4, lbl, size=11.5, fill=yright_color, anchor="start")
        svg.text(px + pw + 48, py + ph / 2, yright_label, size=12, fill=yright_color, anchor="middle", rotate=90)
    # Labels
    svg.text(px + pw / 2, py - 12, title, size=13.5, fill=C_INK, weight="bold", anchor="middle")
    svg.text(px + pw / 2, py + ph + 38, xlabel, size=12, fill=C_INK, anchor="middle")
    svg.text(px - 46, py + ph / 2, ylabel, size=12, fill=C_INK, anchor="middle", rotate=-90)


def load_json(name: str):
    return json.loads((RESULTS / name).read_text(encoding="utf-8"))


def make_fig0(s0, s4a, s4b, s4c, lineage):
    svg = SVG(1200, 560)
    svg.rect(24, 18, 1152, 68, fill=C_BG_SUB, stroke=C_BLUE, sw=1.5, rx=6)
    svg.text(600, 44, "First-Order Qualia Ferry Equation (QFE): Stage I–III → Stage IV Beyond Extension",
             size=19, fill=C_INK, weight="bold", anchor="middle")
    svg.text(600, 68, "Epistemic Boundary: L0–L3 Operational Strata Only  |  Two-Ledger: EXISTING_THEORY_SUFFICIENT  |  FCF(Claim L5–L6) = SILENT_ABORT: ⊥",
             size=12, fill=C_BLUE, weight="600", anchor="middle", mono=True)

    # Row 1: Stage flow boxes
    boxes = [
        (34,  118, 195, 130, C_MUTED, "Stage I (Paper)", "Dual No-Go Theorems", ["Equilibrium 2-4-6 fails", "Plan A < 91%, Plan B 54%", "QF-12 ceiling: |β|osc < 4"]),
        (255, 118, 195, 130, C_BLUE,  "Stage II (Paper/S0)", "Plan B-Snowball (2D)", ["Break DB (θ_u = 0, g = 4)", f"S0: {s0['stage2_arms'][0]['pos']}/200 ({100*s0['stage2_arms'][0]['rate']:.1f}%)", "Compresses H_sign ≈ 0.03"]),
        (476, 118, 195, 130, C_GREEN, "Stage III (Paper/S0)", "2-DOF Fiber q_⊥", ["Even coupling r_⊥(m²)", f"S0 ε=0 UCL: {s0['stage3_fiber_check'][0]['mm_ucl95']:.4f}", f"ε_crit^QF12 = 0.01523"]),
    ]
    for x, y, w, h, col, head, sub, lines in boxes:
        svg.rect(x, y, w, h, fill="#FFFFFF", stroke=col, sw=2.0, rx=8)
        svg.rect(x, y, w, 28, fill=col, stroke=col, sw=1, rx=7)
        svg.rect(x, y + 18, w, 10, fill=col, stroke="none")
        svg.text(x + w / 2, y + 19, head, size=12, fill="#FFFFFF", weight="bold", anchor="middle")
        svg.text(x + w / 2, y + 50, sub, size=12.5, fill=C_INK, weight="bold", anchor="middle")
        for i, ln in enumerate(lines):
            svg.text(x + w / 2, y + 74 + i * 19, ln, size=11.5, fill=C_MUTED, anchor="middle")

    svg.line(229, 183, 253, 183, stroke=C_MUTED, sw=2.0, marker_end="arrow")
    svg.line(450, 183, 474, 183, stroke=C_MUTED, sw=2.0, marker_end="arrow")

    # Stage IV branching box
    s4_items = [
        (736, 104, 430, 62, C_ORANGE, "Stage IV-A: Multi-DOF K-Fiber Manifold",
         f"K∈{{1,2,4,8}} | Joint 2⁸ curse: {100*s4a['exp_k_scaling'][3]['joint_plug']/(8*math.log(2)):.1f}% vs Marg {100*s4a['exp_k_scaling'][3]['marg_sum_mm']/(8*math.log(2)):.1f}% | L₂ +0.76 nats"),
        (736, 178, 430, 62, C_VERM, "Stage IV-B: Non-Gaussian Noise (Lévy / Jump-Diff)",
         f"α∈[1.2,2.0] F_Sα(z_α) | Jump latch fracture | α=1.6 UCL {s4b['exp_levy_fiber'][0]['mm_ucl95']:.3f}"),
        (736, 252, 430, 62, C_PURPLE, "Stage IV-C: Coupled N-Node Network QFE",
         f"K₈/C₈/2×K₄ Fiedler J_c | √N SNR | J_⊥ K_eff: {s4c['exp_fiber_sync'][0]['k_eff']:.2f} → {s4c['exp_fiber_sync'][5]['k_eff']:.2f}"),
    ]
    for x, y, w, h, col, head, desc in s4_items:
        svg.rect(x, y, w, h, fill="#FFFFFF", stroke=col, sw=2.0, rx=7)
        svg.rect(x, y, 8, h, fill=col, stroke="none", rx=3)
        svg.text(x + 20, y + 24, head, size=13, fill=C_INK, weight="bold")
        svg.text(x + 20, y + 46, desc, size=11.5, fill=C_MUTED)
        svg.line(671, 183, x - 2, y + h / 2, stroke=col, sw=1.8, marker_end="arrow")

    # Stage 0 / Audit summary strip
    svg.rect(34, 344, 1132, 188, fill=C_BG_SUB, stroke=C_GRID, sw=1.5, rx=8)
    svg.text(54, 372, "Preregistered Stage 0 & Stage IV Gate Audit Summary (No Threshold Relaxation — prior_audit_lineage)",
             size=13.5, fill=C_INK, weight="bold")
    sx = 54
    card_w = 262
    for idx, run in enumerate(lineage["stage4_runs"]):
        cx = sx + idx * (card_w + 14)
        p_cnt = sum(1 for g in run["gates"] if g["passed"])
        t_cnt = len(run["gates"])
        all_ok = (p_cnt == t_cnt)
        bcol = C_PASS if all_ok else C_WARN
        bgcol = C_PASSBG if all_ok else "#FFFFF0"
        svg.rect(cx, 388, card_w, 126, fill="#FFFFFF", stroke=bcol, sw=1.6, rx=6)
        svg.rect(cx, 388, card_w, 28, fill=bgcol, stroke=bcol, sw=1.0, rx=5)
        svg.text(cx + 12, 407, f"{run['stage']}", size=12.5, fill=C_INK, weight="bold")
        svg.text(cx + card_w - 12, 407, f"{p_cnt}/{t_cnt} PASS", size=12, fill=bcol, weight="bold", anchor="end", mono=True)
        for gi, g in enumerate(run["gates"]):
            gy = 432 + gi * 17
            sym = "✓" if g["passed"] else "!"
            gc = C_PASS if g["passed"] else C_FAIL
            short_id = g["id"].replace("Gate_", "")
            svg.text(cx + 12, gy, f"{sym} {short_id}", size=11, fill=gc, weight="bold", mono=True)
            metric_txt = g["metric"]
            if len(metric_txt) > 25:
                metric_txt = metric_txt[:24] + "…"
            svg.text(cx + 76, gy, metric_txt, size=10.5, fill=C_MUTED, mono=True)

    svg.save(FIGURES / "fig0_stage4_architecture.svg")


def make_fig1_stage4a(s4a):
    svg = SVG(1200, 840)
    svg.text(600, 30, "Stage IV-A: Multi-DOF K-Fiber Orthogonal Manifold (L0–L3, N=200, dt=0.01)",
             size=18, fill=C_INK, weight="bold", anchor="middle")
    svg.text(600, 50, "Extensive Depth Scaling, Joint Miller–Madow Curse, Hypercubic→WTA Transition & L₂ Leakage Dilution",
             size=12.5, fill=C_MUTED, anchor="middle")

    # Panel (a): K-scaling & MM curse
    ks = s4a["exp_k_scaling"]
    px, py, pw, ph = 82, 96, 480, 290
    xmap = lambda k: px + (k - 0.5) / 8.0 * pw
    ymap = lambda h: py + ph - (h / 6.2) * ph
    draw_axes(svg, px, py, pw, ph,
              [(1, "1"), (2, "2"), (4, "4"), (8, "8")],
              [(0, "0"), (1, "1"), (2, "2"), (4, "4"), (5.545, "8 ln2")],
              "Number of Orthogonal Fibers K", "Conditional Entropy (nats)",
              "(a) Extensive Depth Scaling vs. Joint 2ᴷ Bias Curse", xmap, ymap)
    # Theory K*ln2
    svg.polyline([(xmap(x), ymap(x * math.log(2))) for x in [1, 2, 4, 8]], stroke=C_INK, sw=1.6, dash="6,4")
    # Joint MM bias pred
    jp_pts = [(xmap(d["K"]), ymap(max(0.0, d["joint_mm_bias_pred"]))) for d in ks]
    svg.polyline(jp_pts, stroke=C_VERM, sw=1.8, dash="3,3")
    # Marginal sum MM
    svg.polyline([(xmap(d["K"]), ymap(d["marg_sum_mm"])) for d in ks], stroke=C_BLUE, sw=2.4)
    svg.polyline([(xmap(d["K"]), ymap(d["joint_plug"])) for d in ks], stroke=C_ORANGE, sw=2.4)
    for d in ks:
        xx = xmap(d["K"])
        svg.error_bar(xx, ymap(d["marg_boot_lo5"]), ymap(d["marg_boot_ucl95"]), C_BLUE, sw=1.4, cap=4)
        svg.circle(xx, ymap(d["marg_sum_mm"]), r=4.8, fill=C_BLUE)
        svg.square(xx, ymap(d["joint_plug"]), r=4.2, fill=C_ORANGE)
        lbl_off = 15 if d["K"] < 8 else -14
        svg.text(xx + (0 if d["K"] < 8 else -30), ymap(d["joint_plug"]) + (16 if d["K"] < 8 else 18),
                 f"{d['uniq_states']}/{d['num_states']}", size=11, fill=C_VERM, anchor="middle")
    # Legend (a)
    svg.rect(px + 12, py + 10, 232, 82, fill="#FFFFFF", stroke=C_GRID, sw=1.0, rx=4, op=0.95)
    svg.line(px + 20, py + 26, px + 44, py + 26, stroke=C_INK, sw=1.6, dash="5,3")
    svg.text(px + 50, py + 30, "Theory K ln 2", size=11.5)
    svg.line(px + 20, py + 45, px + 44, py + 45, stroke=C_BLUE, sw=2.2)
    svg.text(px + 50, py + 49, "Marginal Σ H_MM (boot 5–95%)", size=11.5)
    svg.line(px + 20, py + 64, px + 44, py + 64, stroke=C_ORANGE, sw=2.2)
    svg.text(px + 50, py + 68, "Joint 2ᴷ plug-in (uniq/2ᴷ)", size=11.5)
    svg.line(px + 20, py + 82, px + 44, py + 82, stroke=C_VERM, sw=1.8, dash="3,3")
    svg.text(px + 50, py + 86, "MM bias pred. Kln2−B(2ᴷ−1)/2n", size=11)

    # Panel (b): Competition Sweep (K=4)
    comp = s4a["exp_competition"]
    px, py, pw, ph = 660, 96, 470, 290
    xmap = lambda l: px + (l / 2.05) * pw
    ymap_l = lambda pr: py + ph - ((pr - 0.8) / 3.5) * ph
    ymap_r = lambda a: py + ph - ((a - 0.8) / 3.5) * ph
    draw_axes(svg, px, py, pw, ph,
              [(0, "0"), (0.5, "0.5"), (1.0, "1.0"), (1.5, "1.5"), (2.0, "2.0")],
              [(1.0, "1.0"), (2.0, "2.0"), (3.0, "3.0"), (4.0, "4.0")],
              "Competitive Cross-Coupling λ_comp", "Participation Ratio (PR)",
              "(b) Hypercubic → WTA Transition (K=4, a_⊥=1.0)", xmap, ymap_l,
              [(1.0, "1.0"), (2.0, "2.0"), (3.0, "3.0"), (4.0, "4.0")], ymap_r, "Active Fibers (|qᵢ|>0.35)", C_GREEN)
    svg.line(xmap(1.0), py, xmap(1.0), py + ph, stroke=C_VERM, sw=1.5, dash="5,4")
    svg.text(xmap(1.0) + 6, py + 20, "λ_comp = a_⊥ (O(4) sym.)", size=11, fill=C_VERM, weight="bold")
    svg.line(px, ymap_l(1.6), px + pw, ymap_l(1.6), stroke=C_MUTED, sw=1.0, dash="2,3")
    svg.text(px + 8, ymap_l(1.6) - 5, "Gate PR<1.6", size=10.5, fill=C_MUTED, anchor="start")
    svg.polyline([(xmap(d["lambda_comp"]), ymap_l(d["pr_emp"])) for d in comp], stroke=C_BLUE, sw=2.4)
    svg.polyline([(xmap(d["lambda_comp"]), ymap_r(d["active_mean"])) for d in comp], stroke=C_GREEN, sw=2.2, dash="6,3")
    for d in comp:
        svg.circle(xmap(d["lambda_comp"]), ymap_l(d["pr_emp"]), r=4.3, fill=C_BLUE)
        svg.diamond(xmap(d["lambda_comp"]), ymap_r(d["active_mean"]), r=4.5, fill=C_GREEN)
    svg.rect(px + 252, py + 32, 206, 52, fill="#FFFFFF", stroke=C_GRID, sw=1.0, rx=4, op=0.95)
    svg.line(px + 260, py + 48, px + 286, py + 48, stroke=C_BLUE, sw=2.4)
    svg.text(px + 292, py + 52, "Empirical PR (finite D_⊥)", size=11.5)
    svg.line(px + 260, py + 68, px + 286, py + 68, stroke=C_GREEN, sw=2.2, dash="5,3")
    svg.text(px + 292, py + 72, "Active fibers (|qᵢ|>0.35)", size=11.5)

    # Panel (c): 2D (q1, q2) Phase Portraits (3 mini square plots)
    svg.text(322, 464, "(c) K=2 Orthogonal Fiber Phase Portraits (n=200 each)", size=13.5, fill=C_INK, weight="bold", anchor="middle")
    portraits = s4a["exp_k2_portraits"]
    labels_p = ["λ=0.0 (Hypercube)", "λ=1.0 (O(2) Ring)", "λ=1.8 (WTA Axes)"]
    cols_p = [C_BLUE, C_PURPLE, C_VERM]
    for i, p in enumerate(portraits):
        bx = 44 + i * 188
        by = 486
        bs = 158
        svg.rect(bx, by, bs, bs, fill="#FFFFFF", stroke=C_AXIS, sw=1.1)
        # zero crosshair
        svg.line(bx, by + bs / 2, bx + bs, by + bs / 2, stroke=C_GRID, sw=1.0)
        svg.line(bx + bs / 2, by, bx + bs / 2, by + bs, stroke=C_GRID, sw=1.0)
        if i == 1:
            r_ring = 0.976 / 1.5 * (bs / 2)
            svg.add(f'<circle cx="{bx+bs/2:.1f}" cy="{by+bs/2:.1f}" r="{r_ring:.1f}" fill="none" stroke="{C_PURPLE}" stroke-dasharray="4,3" stroke-width="1.2" opacity="0.7"/>')
        for q1, q2 in p["points"]:
            cx = bx + (q1 + 1.5) / 3.0 * bs
            cy = by + bs - (q2 + 1.5) / 3.0 * bs
            svg.circle(cx, cy, r=2.4, fill=cols_p[i], stroke="none", op=0.65)
        svg.text(bx + bs / 2, by + bs + 18, labels_p[i], size=11.5, fill=C_INK, weight="600", anchor="middle")
        svg.text(bx + bs / 2, by + bs + 34, f"PR = {p['pr_emp']:.2f}", size=11, fill=cols_p[i], anchor="middle", mono=True)
        svg.text(bx + bs / 2, by - 5, "q₁ ∈ [−1.5, 1.5]", size=10.5, fill=C_MUTED, anchor="middle")
        if i == 0:
            svg.text(bx - 12, by + bs / 2, "q₂", size=11.5, fill=C_MUTED, anchor="middle", rotate=-90)

    # Panel (c) caption note
    svg.rect(44, 694, 534, 82, fill=C_BG_SUB, stroke=C_GRID, sw=1.0, rx=6)
    svg.text(58, 718, "Diagnostic Finding (Finite-T PR Floor & Bootstrap Bias):", size=11.5, fill=C_INK, weight="bold")
    svg.text(58, 738, "• D_⊥=0.050 excites inactive modes (rms≈0.23): PR floor 1.81 (K=4), 1.27 (K=2).", size=10.5, fill=C_MUTED)
    svg.text(58, 757, "• Naive bootstrap of H_MM adds −KB/(2n) bias (Gate IV-A.1 UCL95 < K ln2 at K≥4).", size=10.5, fill=C_MUTED)

    # Panel (d): Leakage Dilution Modes (K=4)
    leak = s4a["exp_leakage_modes"]
    modes = [
        ("uniform_per_fiber", C_VERM, "Uniform (εᵢ = ε_tot)"),
        ("l2_budget_distributed", C_BLUE, "L₂ Distributed (εᵢ = ε_tot/√4)"),
        ("concentrated_single", C_GREEN, "Concentrated (ε₁ = ε_tot)"),
    ]
    px, py, pw, ph = 660, 486, 470, 290
    xmap = lambda e: px + (e / 0.125) * pw
    ymap = lambda h: py + ph - (h / 3.05) * ph
    draw_axes(svg, px, py, pw, ph,
              [(0, "0.00"), (0.03, "0.03"), (0.06, "0.06"), (0.09, "0.09"), (0.12, "0.12")],
              [(0, "0.0"), (0.693, "ln2"), (1.386, "2ln2"), (2.079, "3ln2"), (2.773, "4ln2")],
              "Total Leakage Parameter ε_tot", "Marginal-Sum Depth Σ H_MM (nats)",
              "(d) L₂ Leakage Dilution Advantage (K=4, λ_comp=0)", xmap, ymap)
    svg.line(xmap(0.01523), py, xmap(0.01523), py + ph, stroke=C_MUTED, sw=1.3, dash="4,3")
    svg.text(xmap(0.01523) + 4, py + 18, "ε_crit^QF12", size=10.5, fill=C_MUTED)
    for mkey, col, mlabel in modes:
        pts = [r for r in leak if r["mode"] == mkey]
        svg.polyline([(xmap(r["eps_tot"]), ymap(r["h_fp_sum"])) for r in pts], stroke=col, sw=1.4, dash="4,3", op=0.8)
        svg.polyline([(xmap(r["eps_tot"]), ymap(r["marg_sum_mm"])) for r in pts], stroke=col, sw=2.4)
        for r in pts:
            svg.circle(xmap(r["eps_tot"]), ymap(r["marg_sum_mm"]), r=4.2, fill=col)
    # Highlight +0.76 nats gap at 0.030
    u30 = next(r for r in leak if r["mode"] == "uniform_per_fiber" and abs(r["eps_tot"] - 0.03) < 1e-4)
    l30 = next(r for r in leak if r["mode"] == "l2_budget_distributed" and abs(r["eps_tot"] - 0.03) < 1e-4)
    svg.line(xmap(0.03), ymap(u30["marg_sum_mm"]), xmap(0.03), ymap(l30["marg_sum_mm"]), stroke=C_INK, sw=1.6)
    svg.text(xmap(0.03) + 6, (ymap(u30["marg_sum_mm"]) + ymap(l30["marg_sum_mm"])) / 2 + 4,
             f"+{l30['marg_sum_mm']-u30['marg_sum_mm']:.2f} nats", size=11, fill=C_INK, weight="bold")
    svg.rect(px + 236, py + 10, 224, 86, fill="#FFFFFF", stroke=C_GRID, sw=1.0, rx=4, op=0.95)
    for i, (_, col, mlabel) in enumerate(modes):
        yy = py + 26 + i * 19
        svg.line(px + 244, yy, px + 268, yy, stroke=col, sw=2.2)
        svg.text(px + 274, yy + 4, mlabel, size=11.0)
    svg.text(px + 348, py + 86, "(dashed: tensorized Fokker–Planck)", size=9.8, fill=C_MUTED, anchor="middle")

    svg.save(FIGURES / "fig1_stage4a_multidof.svg")


def make_fig2_stage4b(s4b):
    svg = SVG(1200, 840)
    svg.text(600, 30, "Stage IV-B: Non-Gaussian Noise (Lévy α-Stable Flights & Jump-Diffusion, L0–L3)",
             size=18, fill=C_INK, weight="bold", anchor="middle")
    svg.text(600, 50, "Exact Gil–Pelaez F_Sα(z_α) Law, Memory-Time Scaling Exponent (1−1/α), Latch Fracture & Non-Gaussian Fiber",
             size=12.5, fill=C_MUTED, anchor="middle")

    # Panel (a): Levy alpha sweep
    la = s4b["exp_levy_alpha"]
    ln = s4b["exp_levy_nulls"]
    px, py, pw, ph = 82, 96, 480, 290
    xmap = lambda a: px + (a - 1.15) / 0.92 * pw
    ymap = lambda p: py + ph - ((p - 0.35) / 0.70) * ph
    draw_axes(svg, px, py, pw, ph,
              [(1.2, "1.2"), (1.4, "1.4"), (1.6, "1.6"), (1.8, "1.8"), (2.0, "2.0")],
              [(0.4, "40%"), (0.5, "50%"), (0.7, "70%"), (0.95, "95%"), (1.0, "100%")],
              "Lévy Stability Index α (2.0 = Gaussian)", "Positive Branch Selection",
              "(a) Lévy α-Stable Snowball Amplification (n=250)", xmap, ymap)
    svg.line(px, ymap(0.95), px + pw, ymap(0.95), stroke=C_GREEN, sw=1.2, dash="5,4")
    svg.line(px, ymap(0.50), px + pw, ymap(0.50), stroke=C_MUTED, sw=1.0, dash="3,3")
    svg.polyline([(xmap(d["alpha"]), ymap(d["f_theory_lin"])) for d in la], stroke=C_INK, sw=1.9, dash="6,4")
    svg.polyline([(xmap(d["alpha"]), ymap(d["f_theory_renorm"])) for d in la], stroke=C_PURPLE, sw=1.8, dash="3,3")
    svg.polyline([(xmap(d["alpha"]), ymap(d["rate"])) for d in la], stroke=C_BLUE, sw=2.4)
    for d in la:
        xx = xmap(d["alpha"])
        svg.error_bar(xx, ymap(d["ci_lo"]), ymap(d["ci_hi"]), C_BLUE, sw=1.4, cap=4)
        svg.circle(xx, ymap(d["rate"]), r=4.6, fill=C_BLUE)
    for d in ln:
        xx = xmap(d["alpha"])
        svg.error_bar(xx, ymap(d["ci_lo"]), ymap(d["ci_hi"]), C_ORANGE, sw=1.2, cap=3.5)
        svg.diamond(xx, ymap(d["rate"]), r=5.0, fill=C_ORANGE)
    svg.rect(px + 256, py + 115, 212, 82, fill="#FFFFFF", stroke=C_GRID, sw=1.0, rx=4, op=0.95)
    items_a = [(C_BLUE, "", "Empirical (95% Wilson CI)"), (C_INK, "5,3", "Linear theory F_Sα(z_α)"),
               (C_PURPLE, "3,3", "Renorm. F_Sα(0.90 z_α)"), (C_ORANGE, "", "Symmetric null (h=0)")]
    for i, (col, dsh, txt) in enumerate(items_a):
        yy = py + 131 + i * 19
        svg.line(px + 264, yy, px + 288, yy, stroke=col, sw=2.0, dash=dsh)
        svg.text(px + 294, yy + 4, txt, size=10.8)

    # Panel (b): Memory-time scaling law
    lt = s4b["exp_levy_tau"]
    px, py, pw, ph = 660, 96, 470, 290
    xmap = lambda t: px + (t / 96.0) * pw
    ymap = lambda p: py + ph - ((p - 0.50) / 0.55) * ph
    draw_axes(svg, px, py, pw, ph,
              [(5, "5"), (15, "15"), (45, "45"), (90, "90")],
              [(0.5, "50%"), (0.7, "70%"), (0.85, "85%"), (0.95, "95%"), (1.0, "100%")],
              "Memory Timescale τ_u", "Positive Branch Selection",
              "(b) Scaling Law Test: z_α ∝ τ_u^(1−1/α)", xmap, ymap)
    svg.line(px, ymap(0.95), px + pw, ymap(0.95), stroke=C_GREEN, sw=1.2, dash="5,4")
    t_specs = [(2.0, C_BLUE, "α=2.0 (exp 0.50)"), (1.5, C_ORANGE, "α=1.5 (exp 0.33)"), (1.2, C_VERM, "α=1.2 (exp 0.17)")]
    for aval, col, lbl in t_specs:
        pts = [d for d in lt if abs(d["alpha"] - aval) < 1e-4]
        svg.polyline([(xmap(d["tau_u"]), ymap(d["f_theory_lin"])) for d in pts], stroke=col, sw=1.5, dash="5,3", op=0.8)
        svg.polyline([(xmap(d["tau_u"]), ymap(d["rate"])) for d in pts], stroke=col, sw=2.3)
        for d in pts:
            svg.circle(xmap(d["tau_u"]), ymap(d["rate"]), r=4.2, fill=col)
    svg.rect(px + 286, py + 196, 174, 72, fill="#FFFFFF", stroke=C_GRID, sw=1.0, rx=4, op=0.95)
    for i, (_, col, lbl) in enumerate(t_specs):
        yy = py + 214 + i * 20
        svg.line(px + 294, yy, px + 318, yy, stroke=col, sw=2.2)
        svg.text(px + 324, yy + 4, lbl, size=11)

    # Panel (c): Variance-matched Jump-Diffusion (categorical bars / points)
    jd = s4b["exp_jump_diffusion"]
    px, py, pw, ph = 82, 486, 480, 290
    nc = len(jd)
    xmap_c = lambda i: px + (i + 0.5) / nc * pw
    ymap_c = lambda p: py + ph - (p / 1.30) * ph
    xticks_c = [(i, "Gauss" if i == 0 else f"{d['lambda_j']:g}") for i, d in enumerate(jd)]
    draw_axes(svg, px, py, pw, ph, xticks_c,
              [(0, "0%"), (0.25, "25%"), (0.5, "50%"), (0.75, "75%"), (1.0, "100%")],
              "Poisson Jump Rate λ_J (D_tot ≡ 0.010, η_J = 0.50)", "Probability / Survival Rate",
              "(c) Jump-Diffusion: CLT Ignition vs. Latch Fracture", xmap_c, ymap_c)
    bw = 22
    for i, d in enumerate(jd):
        cx = xmap_c(i)
        # Ignition bar
        y1 = ymap_c(d["ig_rate"])
        svg.rect(cx - bw - 1, y1, bw, py + ph - y1, fill=C_BLUE, stroke="#FFFFFF", sw=0.8)
        svg.error_bar(cx - bw / 2 - 1, ymap_c(d["ig_ci_lo"]), ymap_c(d["ig_ci_hi"]), C_INK, sw=1.1, cap=3)
        # Latch survival bar (never exited m>0.5 in T=2000)
        y2 = ymap_c(d["latch_survival"])
        svg.rect(cx + 1, y2, bw, py + ph - y2, fill=C_VERM, stroke="#FFFFFF", sw=0.8)
        svg.error_bar(cx + bw / 2 + 1, ymap_c(d["latch_ci_lo"]), ymap_c(d["latch_ci_hi"]), C_INK, sw=1.1, cap=3)
        # Jump size tag above bar
        if i > 0:
            svg.text(cx, ymap_c(1.06), f"σ={d['sigma_j']:.2f}", size=9.6, fill=C_MUTED, anchor="middle")
    svg.rect(px + 12, py + 8, 456, 28, fill="#FFFFFF", stroke=C_GRID, sw=1.0, rx=4, op=0.95)
    svg.rect(px + 22, py + 17, 14, 10, fill=C_BLUE)
    svg.text(px + 42, py + 26, "Ignition Selection (T=5360)", size=11)
    svg.rect(px + 224, py + 17, 14, 10, fill=C_VERM)
    svg.text(px + 244, py + 26, "Latch Survival (never <0.5, T=2000)", size=11)

    # Panel (d): Non-Gaussian Orthogonal Fiber (alpha=1.6)
    lf = s4b["exp_levy_fiber"]
    px, py, pw, ph = 660, 486, 470, 290
    xmap = lambda e: px + (e / 0.125) * pw
    ymap = lambda h: py + ph - (h / 0.78) * ph
    draw_axes(svg, px, py, pw, ph,
              [(0, "0.00"), (0.03, "0.03"), (0.06, "0.06"), (0.09, "0.09"), (0.12, "0.12")],
              [(0, "0.0"), (0.2, "0.2"), (0.4, "0.4"), (0.693, "ln 2")],
              "Cross-Talk Leakage ε_leak", "Conditional Entropy H(Q_⊥ | Ω) (nats)",
              "(d) Non-Gaussian Fiber (α=1.6) Water-Depth Audit", xmap, ymap)
    svg.line(xmap(0.01523), py, xmap(0.01523), py + ph, stroke=C_GREEN, sw=1.3, dash="4,3")
    svg.text(xmap(0.01523) + 4, py + 24, "ε_crit^QF12", size=10.5, fill=C_GREEN)
    svg.polyline([(xmap(d["eps_leak"]), ymap(d["l_qf12_gauss_ref"])) for d in lf], stroke=C_GREEN, sw=1.6, dash="3,3")
    svg.polyline([(xmap(d["eps_leak"]), ymap(d["h_fp_gauss_ref"])) for d in lf], stroke=C_INK, sw=1.6, dash="6,4")
    svg.polyline([(xmap(d["eps_leak"]), ymap(d["h_mm"])) for d in lf], stroke=C_BLUE, sw=2.4)
    for d in lf:
        xx = xmap(d["eps_leak"])
        svg.error_bar(xx, ymap(d["mm_lo5"]), ymap(d["mm_ucl95"]), C_BLUE, sw=1.3, cap=4)
        svg.circle(xx, ymap(d["h_mm"]), r=4.4, fill=C_BLUE)
    svg.rect(px + 228, py + 14, 232, 66, fill="#FFFFFF", stroke=C_GRID, sw=1.0, rx=4, op=0.95)
    for i, (col, dsh, txt) in enumerate([
        (C_BLUE, "", "Lévy α=1.6 H_MM (boot 5–95%)"),
        (C_INK, "5,3", "Gaussian FP ref. H_FP"),
        (C_GREEN, "3,3", "QF-12 Gauss lower bound"),
    ]):
        yy = py + 30 + i * 19
        svg.line(px + 236, yy, px + 260, yy, stroke=col, sw=2.0, dash=dsh)
        svg.text(px + 266, yy + 4, txt, size=11)

    svg.save(FIGURES / "fig2_stage4b_nongaussian.svg")


def make_fig3_stage4c(s4c):
    svg = SVG(1200, 1140)
    svg.text(600, 30, "Stage IV-C: Coupled N-Node Network QFE (Normalized Laplacian L̃ = L/d̄, L0–L3)",
             size=18, fill=C_INK, weight="bold", anchor="middle")
    svg.text(600, 50, "Fiedler Thresholds, Sub-Fiedler Bias-Assisted Sync, √N Amplification, Fiber Sync & Adversarial Robustness",
             size=12.5, fill=C_MUTED, anchor="middle")

    topos = {t["name"]: t for t in s4c["topologies"]}
    tj = s4c["exp_topology_jc"]

    # Panel (a): Fiedler J_c sweep (symlog x = log10(1 + 4*J))
    px, py, pw, ph = 82, 96, 480, 290
    smap = lambda j: math.log10(1.0 + 4.0 * j)
    smax = smap(5.0)
    xmap = lambda j: px + smap(j) / smax * pw
    ymap = lambda p: py + ph - (p / 1.06) * ph
    xticks_a = [(0.0, "0"), (0.15, "0.15"), (0.5, "0.5"), (1.5, "1.5"), (5.0, "5.0")]
    draw_axes(svg, px, py, pw, ph, xticks_a,
              [(0, "0%"), (0.25, "25%"), (0.5, "50%"), (0.75, "75%"), (1.0, "100%")],
              "Diffusive Coupling Strength J (log-compressed)", "Consensus / Chimera Rate",
              "(a) Fiedler Sync Threshold J_c = r_ig / λ₂ (N=8)", xmap, ymap)
    tspecs = [
        ("complete_K8", C_BLUE, "K₈ (J_c=0.13)"),
        ("ring_C8", C_ORANGE, "C₈ (J_c=0.51)"),
        ("modular_2xK4", C_VERM, f"2×K₄ (J_c={topos['modular_2xK4']['Jc_theory']:.2f})"),
    ]
    for name, col, lbl in tspecs:
        jc = topos[name]["Jc_theory"]
        if jc <= 5.0:
            svg.line(xmap(jc), py, xmap(jc), py + ph, stroke=col, sw=1.2, dash="3,4", op=0.65)
        pts = [d for d in tj if d["topology"] == name]
        svg.polyline([(xmap(d["J"]), ymap(d["unan_rate"])) for d in pts], stroke=col, sw=2.4)
        svg.polyline([(xmap(d["J"]), ymap(d["chimera_rate"])) for d in pts], stroke=col, sw=1.4, dash="4,3", op=0.8)
        for d in pts:
            svg.circle(xmap(d["J"]), ymap(d["unan_rate"]), r=4.1, fill=col)
    svg.rect(px + 258, py + 118, 212, 84, fill="#FFFFFF", stroke=C_GRID, sw=1.0, rx=4, op=0.95)
    for i, (_, col, lbl) in enumerate(tspecs):
        yy = py + 135 + i * 19
        svg.line(px + 266, yy, px + 290, yy, stroke=col, sw=2.2)
        svg.text(px + 296, yy + 4, lbl, size=11)
    svg.text(px + 364, py + 194, "(solid: unanimous | dashed: chimera)", size=9.8, fill=C_MUTED, anchor="middle")

    # Panel (b): Modular 2xK4 Spatiotemporal Trajectories (2 stacked sub-panels)
    trajs = s4c["modular_trajectories"]
    svg.text(895, 84, "(b) Modular 2×K₄ Node Trajectories mᵢ(t)", size=13.5, fill=C_INK, weight="bold", anchor="middle")
    for ti, tr in enumerate(trajs):
        bx = 660
        by = 96 + ti * 155
        bw = 470
        bh = 132
        svg.rect(bx, by, bw, bh, fill="#FFFFFF", stroke=C_AXIS, sw=1.1)
        ym = lambda m: by + bh / 2 - (m / 1.65) * (bh / 2)
        xm = lambda t: bx + (t / 5360.0) * bw
        svg.line(bx, ym(0), bx + bw, ym(0), stroke=C_GRID, sw=1.0, dash="3,3")
        for node in range(8):
            col = C_BLUE if node < 4 else C_VERM
            pts = [(xm(s["t"]), ym(s["m"][node])) for s in tr["samples"]]
            svg.polyline(pts, stroke=col, sw=1.35, op=0.8)
        svg.text(bx + 10, by + bh - 12, f"{'Sub-Fiedler (bias-assisted sync)' if ti==0 else 'Super-Fiedler (tight lock)'}: J={tr['J']:.2f} (Blue=Clique A, Red=Clique B)",
                 size=10.8, fill=C_INK, weight="bold")
        for val, lbl in [(-1.5, "−1.5"), (0, "0"), (1.5, "+1.5")]:
            svg.text(bx - 6, ym(val) + 4, lbl, size=10.5, fill=C_MUTED, anchor="end")
        if ti == 1:
            for t in [0, 1000, 2000, 3000, 4000, 5000]:
                svg.text(xm(t), by + bh + 16, str(t), size=11, fill=C_MUTED, anchor="middle")
            svg.text(bx + bw / 2, by + bh + 34, "Time t", size=12, fill=C_INK, anchor="middle")

    # Panel (c): Collective sqrt(N) Scaling
    cn = s4c["exp_collective_N"]
    px, py, pw, ph = 82, 466, 480, 270
    xmap = lambda n: px + (n - 0.2) / 16.8 * pw
    ymap = lambda p: py + ph - ((p - 0.65) / 0.39) * ph
    draw_axes(svg, px, py, pw, ph,
              [(1, "1"), (4, "4"), (8, "8"), (16, "16")],
              [(0.7, "70%"), (0.8, "80%"), (0.9, "90%"), (0.95, "95%"), (1.0, "100%")],
              "Network Size N (Complete K_N, J=1.0, τ_u=8.0)", "Mean-Field Positive Rate",
              "(c) Collective √N Snowball SNR Amplification", xmap, ymap)
    svg.line(px, ymap(0.95), px + pw, ymap(0.95), stroke=C_GREEN, sw=1.2, dash="5,4")
    for mkey, col, lbl in [("fixed_h_tilde", C_BLUE, "Fixed h̃ᵢ = 0.02/√8 (√N gain)"), ("const_h_sys", C_ORANGE, "Const h = 0.02 (h̃ᵢ = h/√N)")]:
        pts = [d for d in cn if d["mode"] == mkey]
        svg.polyline([(xmap(d["N"]), ymap(d["phi_theory"])) for d in pts], stroke=col, sw=1.4, dash="5,3", op=0.8)
        svg.polyline([(xmap(d["N"]), ymap(d["mf_rate"])) for d in pts], stroke=col, sw=2.4)
        for d in pts:
            svg.error_bar(xmap(d["N"]), ymap(d["ci_lo"]), ymap(d["ci_hi"]), col, sw=1.3, cap=4)
            svg.circle(xmap(d["N"]), ymap(d["mf_rate"]), r=4.4, fill=col)
    svg.rect(px + 188, py + 184, 280, 62, fill="#FFFFFF", stroke=C_GRID, sw=1.0, rx=4, op=0.95)
    svg.line(px + 196, py + 202, px + 220, py + 202, stroke=C_BLUE, sw=2.2)
    svg.text(px + 226, py + 206, "Fixed h̃ᵢ = 0.02/√8 (dashed: Φ(√N z₀))", size=11)
    svg.line(px + 196, py + 224, px + 220, py + 224, stroke=C_ORANGE, sw=2.2)
    svg.text(px + 226, py + 228, "Const h = 0.02 (dashed: Φ(√8 z₀))", size=11)

    # Panel (d): Collective theta_u Noise Resilience
    ct = s4c["exp_collective_theta"]
    px, py, pw, ph = 660, 466, 470, 270
    xmap = lambda th: px + (th / 1.05) * pw
    ymap = lambda p: py + ph - ((p - 0.40) / 0.65) * ph
    draw_axes(svg, px, py, pw, ph,
              [(0, "0.0"), (0.15, "0.15"), (0.35, "0.35"), (0.65, "0.65"), (1.0, "1.0")],
              [(0.5, "50%"), (0.7, "70%"), (0.9, "90%"), (1.0, "100%")],
              "Loop Noise Temperature Ratio θ_u", "Mean-Field Positive Rate",
              "(d) Collective Loop-Noise Resilience (K₈ vs. N=1)", xmap, ymap)
    svg.line(px, ymap(0.50), px + pw, ymap(0.50), stroke=C_MUTED, sw=1.0, dash="3,3")
    for nval, col, lbl in [(8, C_BLUE, "Complete K₈ (N=8, J=1.0)"), (1, C_VERM, "Single Node (N=1)")]:
        pts = [d for d in ct if d["N"] == nval]
        svg.polyline([(xmap(d["theta_u"]), ymap(d["phi_theory"])) for d in pts], stroke=col, sw=1.4, dash="5,3", op=0.8)
        svg.polyline([(xmap(d["theta_u"]), ymap(d["mf_rate"])) for d in pts], stroke=col, sw=2.4)
        for d in pts:
            svg.error_bar(xmap(d["theta_u"]), ymap(d["ci_lo"]), ymap(d["ci_hi"]), col, sw=1.3, cap=4)
            svg.circle(xmap(d["theta_u"]), ymap(d["mf_rate"]), r=4.4, fill=col)
    svg.rect(px + 224, py + 16, 234, 52, fill="#FFFFFF", stroke=C_GRID, sw=1.0, rx=4, op=0.95)
    svg.line(px + 232, py + 32, px + 256, py + 32, stroke=C_BLUE, sw=2.2)
    svg.text(px + 262, py + 36, "Complete K₈ (dashed: theory)", size=11)
    svg.line(px + 232, py + 52, px + 256, py + 52, stroke=C_VERM, sw=2.2)
    svg.text(px + 262, py + 56, "Single Node N=1 (dashed: theory)", size=11)

    # Panel (e): Fiber-Sync Entropy Compression
    fs = s4c["exp_fiber_sync"]
    px, py, pw, ph = 82, 816, 430, 260
    xmap = lambda j: px + (j / 1.25) * pw
    ymap_l = lambda k: py + ph - ((k - 0.5) / 8.0) * ph
    ymap_r = lambda mi: py + ph - (mi / 0.75) * ph
    draw_axes(svg, px, py, pw, ph,
              [(0, "0.0"), (0.15, "0.15"), (0.30, "0.30"), (0.60, "0.60"), (1.20, "1.20")],
              [(1, "1"), (2, "2"), (4, "4"), (6, "6"), (8, "8")],
              "Orthogonal-Fiber Coupling J_⊥ (K₈)", "Effective Indep. DOF K_eff",
              "(e) Fiber-Sync Entropy Compression (8ln2 → ln2)", xmap, ymap_l,
              [(0, "0.0"), (0.25, "0.25"), (0.50, "0.50"), (0.693, "ln2")], ymap_r, "Pairwise MI (nats)", C_VERM)
    svg.polyline([(xmap(d["J_perp"]), ymap_l(d["k_eff"])) for d in fs], stroke=C_BLUE, sw=2.4)
    svg.polyline([(xmap(d["J_perp"]), ymap_r(d["mi_pair_mm"])) for d in fs], stroke=C_VERM, sw=2.2, dash="5,3")
    for d in fs:
        svg.circle(xmap(d["J_perp"]), ymap_l(d["k_eff"]), r=4.4, fill=C_BLUE)
        svg.diamond(xmap(d["J_perp"]), ymap_r(d["mi_pair_mm"]), r=4.6, fill=C_VERM)
    svg.rect(px + 206, py + 110, 212, 52, fill="#FFFFFF", stroke=C_GRID, sw=1.0, rx=4, op=0.95)
    svg.line(px + 214, py + 126, px + 238, py + 126, stroke=C_BLUE, sw=2.2)
    svg.text(px + 244, py + 130, "Effective DOF K_eff", size=11)
    svg.line(px + 214, py + 146, px + 238, py + 146, stroke=C_VERM, sw=2.2, dash="5,3")
    svg.text(px + 244, py + 150, "Mean pairwise MI_MM", size=11)

    # Panel (f): Adversarial Minority Perturbation
    adv = s4c["exp_adversarial"]
    px, py, pw, ph = 700, 816, 430, 260
    xmap = lambda k: px + (k + 0.35) / 4.7 * pw
    ymap = lambda p: py + ph - (p / 1.06) * ph
    draw_axes(svg, px, py, pw, ph,
              [(0, "0/8"), (1, "1/8"), (2, "2/8"), (3, "3/8"), (4, "4/8")],
              [(0, "0%"), (0.25, "25%"), (0.5, "50%"), (0.75, "75%"), (1.0, "100%")],
              "Flipped Minority Nodes k_adv (hᵢ = −h̃, J=0.80)", "Consensus / Chimera Rate",
              "(f) Adversarial Minority Robustness (K₈ vs. C₈)", xmap, ymap)
    for tname, col, lbl in [("complete_K8", C_BLUE, "K₈ unanimous+"), ("ring_C8", C_ORANGE, "C₈ unanimous+")]:
        pts = [d for d in adv if d["topology"] == tname]
        svg.polyline([(xmap(d["k_adv"]), ymap(d["unan_rate"])) for d in pts], stroke=col, sw=2.4)
        svg.polyline([(xmap(d["k_adv"]), ymap(d["chimera_rate"])) for d in pts], stroke=col, sw=1.4, dash="4,3")
        for d in pts:
            svg.error_bar(xmap(d["k_adv"]), ymap(d["ci_lo"]), ymap(d["ci_hi"]), col, sw=1.2, cap=3.5)
            svg.circle(xmap(d["k_adv"]), ymap(d["unan_rate"]), r=4.4, fill=col)
    svg.rect(px + 14, py + 150, 206, 66, fill="#FFFFFF", stroke=C_GRID, sw=1.0, rx=4, op=0.95)
    svg.line(px + 22, py + 166, px + 46, py + 166, stroke=C_BLUE, sw=2.2)
    svg.text(px + 52, py + 170, "Complete K₈ (solid: unan+)", size=11)
    svg.line(px + 22, py + 186, px + 46, py + 186, stroke=C_ORANGE, sw=2.2)
    svg.text(px + 52, py + 190, "Ring C₈ (solid: unan+)", size=11)
    svg.text(px + 117, py + 206, "(dashed: chimera rate)", size=10, fill=C_MUTED, anchor="middle")

    svg.save(FIGURES / "fig3_stage4c_network.svg")


def rasterize_svgs(pairs):
    """Render SVGs to crisp 2x PNGs via Playwright Chromium."""
    try:
        from playwright.sync_api import sync_playwright
    except ImportError:
        print("[WARN] playwright unavailable; skipping PNG rasterization")
        return False

    with sync_playwright() as p:
        browser = p.chromium.launch(headless=True)
        for svg_path, png_path, w, h in pairs:
            page = browser.new_page(viewport={"width": w, "height": h}, device_scale_factor=2)
            svg_txt = svg_path.read_text(encoding="utf-8")
            page.set_content(f"<html><body style='margin:0;padding:0;background:#fff'>{svg_txt}</body></html>")
            page.wait_for_timeout(150)
            page.screenshot(path=str(png_path), full_page=False)
            page.close()
            print(f"[PNG] Rendered {png_path.name} ({w*2}x{h*2}px)")
        browser.close()
    return True


def main():
    FIGURES.mkdir(parents=True, exist_ok=True)
    s0 = load_json("stage0_baseline.json")
    s4a = load_json("stage4a_multi_dof.json")
    s4b = load_json("stage4b_nongaussian.json")
    s4c = load_json("stage4c_network.json")
    lineage = load_json("audit_lineage.json")

    make_fig0(s0, s4a, s4b, s4c, lineage)
    make_fig1_stage4a(s4a)
    make_fig2_stage4b(s4b)
    make_fig3_stage4c(s4c)
    print("[SVG] Generated fig0..fig3.")

    pairs = [
        (FIGURES / "fig0_stage4_architecture.svg", FIGURES / "fig0_stage4_architecture.png", 1200, 560),
        (FIGURES / "fig1_stage4a_multidof.svg",    FIGURES / "fig1_stage4a_multidof.png",    1200, 840),
        (FIGURES / "fig2_stage4b_nongaussian.svg", FIGURES / "fig2_stage4b_nongaussian.png", 1200, 840),
        (FIGURES / "fig3_stage4c_network.svg",     FIGURES / "fig3_stage4c_network.png",     1200, 1140),
    ]
    ok = rasterize_svgs(pairs)
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
