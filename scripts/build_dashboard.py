#!/usr/bin/env python3
"""Build zero-CDN standalone interactive dashboard docs/index.html for GitHub Pages
from real JSON outputs in results/*.json.
"""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RESULTS = ROOT / "results"
DOCS = ROOT / "docs"


def load_json(name: str):
    return json.loads((RESULTS / name).read_text(encoding="utf-8"))


HTML_TEMPLATE = r"""<!DOCTYPE html>
<html lang="ja" data-theme="light">
<head>
<meta charset="UTF-8" />
<meta name="viewport" content="width=device-width, initial-scale=1.0" />
<title>QFE Stage IV Beyond — Interactive Visualization Dashboard (L0–L3)</title>
<style>
:root {
  --bg: #f8fafc;
  --surface: #ffffff;
  --surface-alt: #f1f5f9;
  --border: #cbd5e1;
  --text: #0f172a;
  --muted: #475569;
  --primary: #0072B2;
  --accent: #009E73;
  --warn: #D55E00;
  --gold: #E69F00;
  --purple: #CC79A7;
  --pass-bg: #dcfce7;
  --pass-fg: #166534;
  --fail-bg: #fee2e2;
  --fail-fg: #991b1b;
  --grid: #e2e8f0;
}
[data-theme="dark"] {
  --bg: #0b1220;
  --surface: #111b2e;
  --surface-alt: #18253d;
  --border: #2a3b58;
  --text: #f1f5f9;
  --muted: #94a3b8;
  --primary: #38bdf8;
  --accent: #34d399;
  --warn: #fb923c;
  --gold: #fbbf24;
  --purple: #e879f9;
  --pass-bg: #064e3b;
  --pass-fg: #a7f3d0;
  --fail-bg: #7f1d1d;
  --fail-fg: #fecaca;
  --grid: #1e2d47;
}
* { box-sizing: border-box; }
body {
  margin: 0;
  font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", "Noto Sans JP", sans-serif;
  background: var(--bg);
  color: var(--text);
  line-height: 1.5;
  font-size: 14px;
}
.mono { font-family: ui-monospace, SFMono-Regular, Menlo, Monaco, Consolas, monospace; }
.wrap { max-width: 1240px; margin: 0 auto; padding: 16px 18px 48px; }
header {
  display: flex; flex-wrap: wrap; align-items: center; justify-content: space-between; gap: 12px;
  padding-bottom: 14px; border-bottom: 1px solid var(--border);
}
header h1 { margin: 0; font-size: 20px; font-weight: 700; }
header .sub { color: var(--muted); font-size: 12.5px; margin-top: 2px; }
.banner {
  margin: 14px 0; padding: 10px 14px; border-radius: 8px;
  border: 1px solid var(--primary); background: var(--surface-alt);
  font-size: 12px; color: var(--text); display: flex; flex-wrap: wrap; gap: 8px; align-items: center; justify-content: space-between;
}
.btn {
  border: 1px solid var(--border); background: var(--surface); color: var(--text);
  padding: 6px 12px; border-radius: 6px; cursor: pointer; font-size: 12.5px; font-weight: 600;
}
.btn:hover { border-color: var(--primary); }
.btn.active { background: var(--primary); color: #ffffff; border-color: var(--primary); }
.tabs {
  display: flex; gap: 8px; overflow-x: auto; padding: 8px 0 14px; white-space: nowrap;
}
.grid { display: grid; gap: 14px; }
.grid-2 { grid-template-columns: repeat(2, minmax(0, 1fr)); }
.grid-4 { grid-template-columns: repeat(4, minmax(0, 1fr)); }
@media (max-width: 860px) { .grid-2 { grid-template-columns: 1fr; } .grid-4 { grid-template-columns: repeat(2, minmax(0, 1fr)); } }
@media (max-width: 500px) { .grid-4 { grid-template-columns: 1fr; } }
.card {
  background: var(--surface); border: 1px solid var(--border); border-radius: 10px; padding: 14px 16px; min-width: 0;
}
.card h2 { margin: 0 0 8px; font-size: 15px; font-weight: 700; }
.card h3 { margin: 0 0 6px; font-size: 13.5px; font-weight: 700; }
.kpi-val { font-size: 24px; font-weight: 800; margin: 4px 0; font-variant-numeric: tabular-nums; }
.kpi-label { font-size: 12px; color: var(--muted); }
.kpi-sub { font-size: 11.5px; color: var(--muted); }
.badge {
  display: inline-block; padding: 2px 8px; border-radius: 999px; font-size: 11px; font-weight: 700;
}
.badge-pass { background: var(--pass-bg); color: var(--pass-fg); }
.badge-fail { background: var(--fail-bg); color: var(--fail-fg); }
.panel { display: none; }
.panel.active { display: block; }
svg.plot { width: 100%; height: auto; display: block; }
.calc-row { display: flex; flex-wrap: wrap; gap: 14px; align-items: center; margin-top: 8px; }
.calc-row label { display: flex; flex-direction: column; gap: 4px; font-size: 12px; color: var(--muted); min-width: 150px; }
.calc-row input[type=range], .calc-row select { accent-color: var(--primary); }
.calc-out {
  padding: 10px 12px; border-radius: 8px; background: var(--surface-alt); border: 1px solid var(--border);
  font-size: 12.5px; margin-top: 10px; display: flex; flex-wrap: wrap; gap: 18px;
}
table { width: 100%; border-collapse: collapse; font-size: 12px; }
th, td { padding: 7px 8px; border-bottom: 1px solid var(--border); text-align: left; vertical-align: top; }
th { background: var(--surface-alt); font-weight: 700; position: sticky; top: 0; }
.table-wrap { overflow-x: auto; }
.legend { display: flex; flex-wrap: wrap; gap: 12px; font-size: 11.5px; color: var(--muted); margin-top: 6px; }
.sw { display: inline-block; width: 14px; height: 3px; vertical-align: middle; margin-right: 4px; border-radius: 2px; }
.note { font-size: 12px; color: var(--muted); margin-top: 8px; padding: 8px 10px; background: var(--surface-alt); border-radius: 6px; border-left: 3px solid var(--primary); }
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div>
      <h1>QFE Stage IV Beyond — 解析・可視化ダッシュボード</h1>
      <div class="sub">First-Order Phase-Transition Qualia Ferry Equation: Multi-DOF K-Fiber / Non-Gaussian Noise / Coupled N-Node Networks</div>
    </div>
    <button id="themeBtn" class="btn" type="button">Dark Mode</button>
  </header>

  <div class="banner">
    <div><strong>Epistemic Boundary (L0–L3):</strong> Two-Ledger Governance <span class="mono">EXISTING_THEORY_SUFFICIENT</span> | <span class="mono">FCF(Claim L5–L6) = SILENT_ABORT: ⊥</span></div>
    <div id="auditSummaryBadge" class="mono"></div>
  </div>

  <div class="tabs" role="tablist">
    <button class="btn active" data-tab="overview">概要 (Overview)</button>
    <button class="btn" data-tab="s4a">Stage IV-A: 多自由度 K-Fiber</button>
    <button class="btn" data-tab="s4b">Stage IV-B: 非ガウスノイズ</button>
    <button class="btn" data-tab="s4c">Stage IV-C: N-Node ネットワーク</button>
    <button class="btn" data-tab="audit">監査系譜 (Audit Lineage)</button>
  </div>

  <!-- OVERVIEW -->
  <section id="tab-overview" class="panel active">
    <div id="kpiGrid" class="grid grid-4"></div>
    <div class="grid grid-2" style="margin-top:14px;">
      <div class="card">
        <h2>Stage 0 回帰検証（Paper Stage II / III 再現）</h2>
        <div class="table-wrap"><table id="tblStage0"></table></div>
        <div class="note">論文凍結パラメータ（a=2, b=1, r₀=-0.85, g=4.0, τ_u=45.0, D_diff=0.010, D_⊥=0.050, h=0.020, N_node=8）を純C/OpenMPで厳密再現。</div>
      </div>
      <div class="card">
        <h2>Stage IV 主な数理・数値的発見（L0–L3）</h2>
        <ul style="margin:6px 0 0;padding-left:18px;font-size:13px;line-height:1.65;">
          <li><strong>Joint Miller–Madow の呪い (IV-A):</strong> <code>K=8</code> (2⁸=256状態) では <code>n=200</code> の同時 plug-in エントロピーが <strong>68.3%</strong> に崩壊（139/256状態観測）する一方、周辺和 <code>ΣH_MM</code> は <strong>100.3%</strong> を維持。また <code>H_MM</code> の単純ブートストラップ自体に <code>−KB/(2n)</code> の2次下方バイアスが存在することを確認。</li>
          <li><strong>L₂ 漏洩希釈優位 (IV-A):</strong> <code>K=4, ε_tot=0.030</code> で均一漏洩 (<code>1.75</code> nats) に対し L₂ 分散 (<code>2.51</code> nats) は <strong>+0.76 nats</strong> の水深を温存。</li>
          <li><strong>有限温度 PR フロア (IV-A):</strong> 競合結合 <code>λ_comp=2.0 &gt; a_⊥</code> で WTA へ崩れるが、<code>D_⊥=0.050</code> の熱揺らぎにより PR は <code>3.61 → 1.81</code> のフロアに留まる。</li>
          <li><strong>ボックス制限 Lévy 緩和 &amp; ラッチ破断 (IV-B):</strong> 強非ガウス (<code>α=1.2</code>) では境界クランプにより無制限線形理論 <code>F_Sα(z_α)</code> を上回る選択率を記録。ジャンプ拡散 (<code>λ_J=0.02</code>) では点火 <strong>98.8%</strong> を維持しつつラッチ初脱出が <strong>0.4%</strong> へ破断（ただし遅い記憶 <code>u</code> による終端自己修復あり）。さらに <code>α=1.6</code> ファイバーでは重裾ジャンプが漏洩崩壊を阻害（<em>反ガラス箱効果</em>）。</li>
          <li><strong>Fiedler 閾値・√N 増幅・ファイバー同期圧縮 (IV-C):</strong> <code>J_c = r_ig / λ₂</code> によりトポロジー別の同期・キメラ相が出現。<code>J_⊥</code> 増大で独立実効自由度 <code>K_eff</code> が <code>~8 → ~1</code> へ圧縮。</li>
        </ul>
      </div>
    </div>
  </section>

  <!-- STAGE IV-A -->
  <section id="tab-s4a" class="panel">
    <div class="grid grid-2">
      <div class="card">
        <h2>(a) 示量的水深スケーリング vs. Joint 2ᴷ バイアスの呪い</h2>
        <div id="plot4aK"></div>
        <div class="legend">
          <span><span class="sw" style="background:var(--primary)"></span>周辺和 ΣH_MM (boot 5–95%)</span>
          <span><span class="sw" style="background:var(--gold)"></span>同時 2ᴷ plug-in</span>
          <span><span class="sw" style="background:var(--text)"></span>理論 K ln2</span>
        </div>
      </div>
      <div class="card">
        <h2>(b) Hypercubic → WTA 競合転移 (K=4, a_⊥=1.0)</h2>
        <div id="plot4aComp"></div>
        <div class="legend">
          <span><span class="sw" style="background:var(--primary)"></span>実測 PR</span>
          <span><span class="sw" style="background:var(--accent)"></span>活性ファイバー数 (|qᵢ|&gt;0.35)</span>
        </div>
      </div>
      <div class="card">
        <h2>(c) K=2 位相空間ポートレート (n=200)</h2>
        <div style="display:flex;gap:6px;margin-bottom:8px;">
          <button class="btn active" data-lam2="0">λ=0.0 (Hypercube)</button>
          <button class="btn" data-lam2="1">λ=1.0 (O(2) Ring)</button>
          <button class="btn" data-lam2="2">λ=1.8 (WTA Axes)</button>
        </div>
        <div id="plot4aPort"></div>
      </div>
      <div class="card">
        <h2>(d) L₂ 漏洩希釈優位 (K=4, λ_comp=0)</h2>
        <div id="plot4aLeak"></div>
        <div class="legend">
          <span><span class="sw" style="background:var(--warn)"></span>Uniform (εᵢ=ε_tot)</span>
          <span><span class="sw" style="background:var(--primary)"></span>L₂ 分散 (εᵢ=ε_tot/√4)</span>
          <span><span class="sw" style="background:var(--accent)"></span>集中 (ε₁=ε_tot)</span>
        </div>
      </div>
    </div>
    <div class="card" style="margin-top:14px;">
      <h3>インタラクティブ計算機: 反転障壁 ΔV_flip(K, λ_comp)</h3>
      <div class="calc-row">
        <label>ファイバー数 K: <span id="valK" class="mono">4</span><input id="inK" type="range" min="1" max="12" step="1" value="4"></label>
        <label>競合結合 λ_comp: <span id="valLam" class="mono">0.50</span><input id="inLam" type="range" min="0" max="2.0" step="0.05" value="0.50"></label>
        <label>a_⊥ (既定 1.0): <span id="valAp" class="mono">1.00</span><input id="inAp" type="range" min="0.5" max="2.0" step="0.05" value="1.00"></label>
      </div>
      <div id="out4aCalc" class="calc-out mono"></div>
    </div>
  </section>

  <!-- STAGE IV-B -->
  <section id="tab-s4b" class="panel">
    <div class="grid grid-2">
      <div class="card">
        <h2>(a) Lévy α-安定 Snowball 選択率 (n=250)</h2>
        <div id="plot4bAlpha"></div>
        <div class="legend">
          <span><span class="sw" style="background:var(--primary)"></span>実測 (95% Wilson CI)</span>
          <span><span class="sw" style="background:var(--text)"></span>線形理論 F_Sα(z_α)</span>
          <span><span class="sw" style="background:var(--gold)"></span>対称Null (h=0)</span>
        </div>
      </div>
      <div class="card">
        <h2>(b) 記憶時間スケーリング法則 z_α ∝ τ_u^(1−1/α)</h2>
        <div id="plot4bTau"></div>
        <div class="legend">
          <span><span class="sw" style="background:var(--primary)"></span>α=2.0 (0.50)</span>
          <span><span class="sw" style="background:var(--gold)"></span>α=1.5 (0.33)</span>
          <span><span class="sw" style="background:var(--warn)"></span>α=1.2 (0.17)</span>
        </div>
      </div>
      <div class="card">
        <h2>(c) 分散一致ジャンプ拡散: CLT点火 vs ラッチ破断</h2>
        <div id="plot4bJD"></div>
        <div class="legend">
          <span><span class="sw" style="background:var(--primary)"></span>点火選択率 (T=5360)</span>
          <span><span class="sw" style="background:var(--warn)"></span>ラッチ無脱出生存率 (T=2000)</span>
        </div>
      </div>
      <div class="card">
        <h2>(d) 非ガウス直交ファイバー (α=1.6) 反ガラス箱監査</h2>
        <div id="plot4bFiber"></div>
        <div class="legend">
          <span><span class="sw" style="background:var(--primary)"></span>Lévy α=1.6 H_MM (boot 5–95%)</span>
          <span><span class="sw" style="background:var(--text)"></span>ガウス FP 参照</span>
          <span><span class="sw" style="background:var(--accent)"></span>QF-12 下界</span>
        </div>
      </div>
    </div>
    <div class="card" style="margin-top:14px;">
      <h3>インタラクティブ計算機: Lévy 安定指数 z_α と Gil–Pelaez 選択率 F_Sα(z_α)</h3>
      <div class="calc-row">
        <label>安定指数 α: <span id="valAlpha" class="mono">1.60</span><input id="inAlpha" type="range" min="1.15" max="2.00" step="0.05" value="1.60"></label>
        <label>記憶時間 τ_u: <span id="valTau" class="mono">45</span><input id="inTau" type="range" min="5" max="120" step="5" value="45"></label>
        <label>ゲイン g: <span id="valG" class="mono">4.0</span><input id="inG" type="range" min="1.5" max="8.0" step="0.5" value="4.0"></label>
      </div>
      <div id="out4bCalc" class="calc-out mono"></div>
    </div>
  </section>

  <!-- STAGE IV-C -->
  <section id="tab-s4c" class="panel">
    <div class="grid grid-2">
      <div class="card">
        <h2>(a) Fiedler 同期閾値 J_c = r_ig / λ₂ (N=8)</h2>
        <div id="plot4cTopo"></div>
        <div class="legend">
          <span><span class="sw" style="background:var(--primary)"></span>完全 K₈</span>
          <span><span class="sw" style="background:var(--gold)"></span>リング C₈</span>
          <span><span class="sw" style="background:var(--warn)"></span>モジュラー 2×K₄</span>
        </div>
      </div>
      <div class="card">
        <h2>(b) モジュラー 2×K₄ 時空間軌跡 mᵢ(t)</h2>
        <div style="display:flex;gap:6px;margin-bottom:8px;">
          <button class="btn active" data-traj="0">J=0.15 (Sub-Fiedler同期)</button>
          <button class="btn" data-traj="1">J=5.00 (Super-Fiedler同期)</button>
        </div>
        <div id="plot4cTraj"></div>
        <div class="legend">
          <span><span class="sw" style="background:var(--primary)"></span>Clique A (ノード 0–3)</span>
          <span><span class="sw" style="background:var(--warn)"></span>Clique B (ノード 4–7)</span>
        </div>
      </div>
      <div class="card">
        <h2>(c) 集団 √N 増幅 (K_N, τ_u=8.0)</h2>
        <div id="plot4cScale"></div>
        <div class="legend">
          <span><span class="sw" style="background:var(--primary)"></span>固定 h̃ᵢ=0.02/√8</span>
          <span><span class="sw" style="background:var(--gold)"></span>一定 h=0.02 (h̃ᵢ=h/√N)</span>
        </div>
      </div>
      <div class="card">
        <h2>(d) 集団ループノイズ耐性 θ_u (K₈ vs N=1)</h2>
        <div id="plot4cTheta"></div>
        <div class="legend">
          <span><span class="sw" style="background:var(--primary)"></span>Complete K₈</span>
          <span><span class="sw" style="background:var(--warn)"></span>Single N=1</span>
        </div>
      </div>
      <div class="card">
        <h2>(e) 直交ファイバー同期エントロピー圧縮 (K₈)</h2>
        <div id="plot4cFiber"></div>
        <div class="legend">
          <span><span class="sw" style="background:var(--primary)"></span>実効自由度 K_eff</span>
          <span><span class="sw" style="background:var(--warn)"></span>平均ペア MI_MM</span>
        </div>
      </div>
      <div class="card">
        <h2>(f) 敵対的少数ノード反転耐性 (J=0.80)</h2>
        <div id="plot4cAdv"></div>
        <div class="legend">
          <span><span class="sw" style="background:var(--primary)"></span>K₈ 全員一致+</span>
          <span><span class="sw" style="background:var(--gold)"></span>C₈ 全員一致+</span>
        </div>
      </div>
    </div>
    <div class="card" style="margin-top:14px;">
      <h3>インタラクティブ計算機: Fiedler 臨界結合 J_c &amp; 集団 SNR ゲイン</h3>
      <div class="calc-row">
        <label>トポロジー:
          <select id="inTopo">
            <option value="K8">Complete K₈ (λ₂ = 1.1429)</option>
            <option value="C8">Ring C₈ (λ₂ = 0.2929)</option>
            <option value="MOD">Modular 2×K₄ (w_b=0.2)</option>
          </select>
        </label>
        <label>ノード数 N (完全グラフ SNR): <span id="valNetN" class="mono">8</span><input id="inNetN" type="range" min="1" max="64" step="1" value="8"></label>
      </div>
      <div id="out4cCalc" class="calc-out mono"></div>
    </div>
  </section>

  <!-- AUDIT LINEAGE -->
  <section id="tab-audit" class="panel">
    <div class="card">
      <h2>Preregistered Gate 監査結果一覧（閾値緩和ゼロ / prior_audit_lineage 保全）</h2>
      <div class="table-wrap"><table id="tblGates"></table></div>
    </div>
    <div class="card" style="margin-top:14px;">
      <h2>先行論文系譜（Stage I–III, 2026-12-25）</h2>
      <div class="table-wrap"><table id="tblPrior"></table></div>
    </div>
  </section>
</div>

<script>
const DATA = __DATA_PAYLOAD__;

const cssVar = (name) => getComputedStyle(document.documentElement).getPropertyValue(name).trim();
const esc = (s) => String(s).replace(/[&<>"']/g, m => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[m]));

function erfc(x) {
  const z = Math.abs(x), t = 1 / (1 + 0.5 * z);
  const ans = t * Math.exp(-z * z - 1.26551223 + t * (1.00002368 + t * (0.37409196 +
    t * (0.09678418 + t * (-0.18628806 + t * (0.27886807 + t * (-1.13520398 +
    t * (1.48851587 + t * (-0.82215223 + t * 0.17087277)))))))));
  return x >= 0 ? ans : 2 - ans;
}
function normCdf(z) { return 0.5 * erfc(-z / Math.SQRT2); }
function stableCdf(z, alpha) {
  if (Math.abs(z) < 1e-12) return 0.5;
  if (alpha >= 1.9999) return normCdf(z / Math.SQRT2);
  const N = 800, Tmax = 22.0, h = Tmax / N;
  let sum = z;
  for (let i = 1; i < N; i++) {
    const t = i * h;
    sum += ((i & 1) ? 4 : 2) * (Math.sin(t * z) / t) * Math.exp(-Math.pow(t, alpha));
  }
  sum += (Math.sin(Tmax * z) / Tmax) * Math.exp(-Math.pow(Tmax, alpha));
  return Math.max(0, Math.min(1, 0.5 + (h / 3) * sum / Math.PI));
}

function makeAxesSVG(w, h, pad, xticks, yticks, xlabel, ylabel, xmap, ymap) {
  const fg = cssVar('--text'), mu = cssVar('--muted'), gr = cssVar('--grid'), bd = cssVar('--border');
  let s = `<svg class="plot" viewBox="0 0 ${w} ${h}">`;
  const pw = w - pad.l - pad.r, ph = h - pad.t - pad.b;
  s += `<rect x="${pad.l}" y="${pad.t}" width="${pw}" height="${ph}" fill="none" stroke="${bd}" stroke-width="1.2"/>`;
  yticks.forEach(([v, lbl]) => {
    const y = ymap(v);
    s += `<line x1="${pad.l}" y1="${y}" x2="${pad.l+pw}" y2="${y}" stroke="${gr}" stroke-width="1"/>`;
    s += `<text x="${pad.l-6}" y="${y+4}" text-anchor="end" font-size="11" fill="${mu}">${esc(lbl)}</text>`;
  });
  xticks.forEach(([v, lbl]) => {
    const x = xmap(v);
    s += `<line x1="${x}" y1="${pad.t}" x2="${x}" y2="${pad.t+ph}" stroke="${gr}" stroke-width="1"/>`;
    s += `<text x="${x}" y="${pad.t+ph+15}" text-anchor="middle" font-size="11" fill="${mu}">${esc(lbl)}</text>`;
  });
  s += `<text x="${pad.l+pw/2}" y="${h-6}" text-anchor="middle" font-size="11.5" fill="${fg}">${esc(xlabel)}</text>`;
  s += `<text x="14" y="${pad.t+ph/2}" text-anchor="middle" font-size="11.5" fill="${fg}" transform="rotate(-90 14 ${pad.t+ph/2})">${esc(ylabel)}</text>`;
  return s;
}
const pline = (pts, col, sw=2, dash="") => `<polyline points="${pts.map(p=>p[0].toFixed(1)+','+p[1].toFixed(1)).join(' ')}" fill="none" stroke="${col}" stroke-width="${sw}" stroke-dasharray="${dash}"/>`;
const dot = (x, y, col, r=4, tip="") => `<circle cx="${x.toFixed(1)}" cy="${y.toFixed(1)}" r="${r}" fill="${col}" stroke="${cssVar('--surface')}" stroke-width="1">${tip?`<title>${esc(tip)}</title>`:''}</circle>`;
const ebar = (x, ylo, yhi, col) => `<line x1="${x}" y1="${ylo}" x2="${x}" y2="${yhi}" stroke="${col}" stroke-width="1.3"/><line x1="${x-3.5}" y1="${ylo}" x2="${x+3.5}" y2="${ylo}" stroke="${col}" stroke-width="1.3"/><line x1="${x-3.5}" y1="${yhi}" x2="${x+3.5}" y2="${yhi}" stroke="${col}" stroke-width="1.3"/>`;

function renderAll() {
  const s0 = DATA.s0, s4a = DATA.s4a, s4b = DATA.s4b, s4c = DATA.s4c, lin = DATA.lineage;
  const P = cssVar('--primary'), A = cssVar('--accent'), W = cssVar('--warn'), G = cssVar('--gold'), PU = cssVar('--purple'), FG = cssVar('--text'), MU = cssVar('--muted');

  // Summary badge & KPIs
  document.getElementById('auditSummaryBadge').textContent =
    `Gates: ${lin.summary.passed_gates}/${lin.summary.total_gates} PASS (${lin.summary.lineage_fail_gates} lineage notes)`;
  const kpis = [
    ["Stage 0 Snowball", `${s0.stage2_arms[0].pos}/200 (${(100*s0.stage2_arms[0].rate).toFixed(1)}%)`, `Wilson LCB ${(100*s0.stage2_arms[0].ci_lo).toFixed(1)}% | ε=0 UCL ${s0.stage3_fiber_check[0].mm_ucl95.toFixed(4)}`, P],
    ["IV-A Joint 2⁸ Curse", `${(100*s4a.exp_k_scaling[3].joint_plug/(8*Math.LN2)).toFixed(1)}%`, `vs Marg ΣH_MM ${(100*s4a.exp_k_scaling[3].marg_sum_mm/(8*Math.LN2)).toFixed(1)}% (${s4a.exp_k_scaling[3].uniq_states}/256 states)`, G],
    ["IV-B Jump Latch Fracture", `${(100*s4b.exp_jump_diffusion[6].latch_survival).toFixed(1)}%`, `vs Gauss 100% | Ignition ${(100*s4b.exp_jump_diffusion[6].ig_rate).toFixed(1)}%`, W],
    ["IV-C Fiber-Sync K_eff", `${s4c.exp_fiber_sync[0].k_eff.toFixed(2)} → ${s4c.exp_fiber_sync[5].k_eff.toFixed(2)}`, `J_⊥: 0.00 → 1.20 | Pair MI ${s4c.exp_fiber_sync[5].mi_pair_mm.toFixed(3)}`, A],
  ];
  document.getElementById('kpiGrid').innerHTML = kpis.map(([lbl, val, sub, col]) =>
    `<div class="card"><div class="kpi-label">${esc(lbl)}</div><div class="kpi-val" style="color:${col}">${esc(val)}</div><div class="kpi-sub">${esc(sub)}</div></div>`
  ).join('');

  // Stage 0 table
  document.getElementById('tblStage0').innerHTML =
    `<tr><th>Arm / Test</th><th>Pos/n</th><th>Rate (95% CI)</th><th>Metric</th></tr>` +
    s0.stage2_arms.map(a => `<tr><td class="mono">${esc(a.name)}</td><td>${a.pos}/${a.n}</td><td>${(100*a.rate).toFixed(1)}% [${(100*a.ci_lo).toFixed(1)}, ${(100*a.ci_hi).toFixed(1)}]</td><td class="mono">H=${a.h_sign.toFixed(3)} p=${a.p_binom.toFixed(3)}</td></tr>`).join('') +
    s0.stage3_fiber_check.map(e => `<tr><td class="mono">Fiber ε=${e.eps_leak.toFixed(3)}</td><td>${e.latch_ok}/${e.n} latch</td><td>UCL95=${e.mm_ucl95.toFixed(4)}</td><td class="mono">H_MM=${e.h_mm.toFixed(4)} FP=${e.h_fp.toFixed(4)}</td></tr>`).join('');

  // IV-A (a) K scaling
  {
    const w=520,h=280,pad={l:54,r:16,t:14,b:38},pw=w-pad.l-pad.r,ph=h-pad.t-pad.b;
    const xm = k => pad.l + (k-0.5)/8*pw, ym = v => pad.t + ph - (v/6.2)*ph;
    let s = makeAxesSVG(w,h,pad,[[1,"1"],[2,"2"],[4,"4"],[8,"8"]],[[0,"0"],[2,"2"],[4,"4"],[5.545,"8ln2"]],"K Fibers","Entropy (nats)",xm,ym);
    s += pline([[1,Math.LN2],[8,8*Math.LN2]].map(([k,v])=>[xm(k),ym(v)]), FG, 1.5, "5,4");
    s += pline(s4a.exp_k_scaling.map(d=>[xm(d.K),ym(d.marg_sum_mm)]), P, 2.2);
    s += pline(s4a.exp_k_scaling.map(d=>[xm(d.K),ym(d.joint_plug)]), G, 2.2);
    s4a.exp_k_scaling.forEach(d => {
      s += ebar(xm(d.K), ym(d.marg_boot_lo5), ym(d.marg_boot_ucl95), P);
      s += dot(xm(d.K), ym(d.marg_sum_mm), P, 4.5, `K=${d.K}: marg_MM=${d.marg_sum_mm.toFixed(4)} (UCL ${d.marg_boot_ucl95.toFixed(4)})`);
      s += dot(xm(d.K), ym(d.joint_plug), G, 4.2, `K=${d.K}: joint_plug=${d.joint_plug.toFixed(4)} (${d.uniq_states}/${d.num_states})`);
    });
    document.getElementById('plot4aK').innerHTML = s + '</svg>';
  }
  // IV-A (b) Competition
  {
    const w=520,h=280,pad={l:54,r:16,t:14,b:38},pw=w-pad.l-pad.r,ph=h-pad.t-pad.b;
    const xm = l => pad.l + (l/2.05)*pw, ym = v => pad.t + ph - ((v-0.8)/3.5)*ph;
    let s = makeAxesSVG(w,h,pad,[[0,"0"],[0.5,"0.5"],[1,"1.0"],[1.5,"1.5"],[2,"2.0"]],[[1,"1"],[2,"2"],[3,"3"],[4,"4"]],"λ_comp","PR / Active Count",xm,ym);
    s += `<line x1="${xm(1)}" y1="${pad.t}" x2="${xm(1)}" y2="${pad.t+ph}" stroke="${W}" stroke-dasharray="4,3"/>`;
    s += pline(s4a.exp_competition.map(d=>[xm(d.lambda_comp),ym(d.pr_emp)]), P, 2.2);
    s += pline(s4a.exp_competition.map(d=>[xm(d.lambda_comp),ym(d.active_mean)]), A, 2.0, "5,3");
    s4a.exp_competition.forEach(d => {
      s += dot(xm(d.lambda_comp), ym(d.pr_emp), P, 4, `λ=${d.lambda_comp}: PR=${d.pr_emp.toFixed(3)}, dV_flip=${d.dv_flip_theory.toFixed(4)}`);
      s += dot(xm(d.lambda_comp), ym(d.active_mean), A, 3.6, `λ=${d.lambda_comp}: active=${d.active_mean.toFixed(2)}`);
    });
    document.getElementById('plot4aComp').innerHTML = s + '</svg>';
  }
  // IV-A (c) Portrait
  renderPortrait(currentLam2);
  // IV-A (d) Leakage
  {
    const w=520,h=280,pad={l:54,r:16,t:14,b:38},pw=w-pad.l-pad.r,ph=h-pad.t-pad.b;
    const xm = e => pad.l + (e/0.125)*pw, ym = v => pad.t + ph - (v/3.05)*ph;
    let s = makeAxesSVG(w,h,pad,[[0,"0"],[0.03,"0.03"],[0.06,"0.06"],[0.09,"0.09"],[0.12,"0.12"]],[[0,"0"],[1.386,"2ln2"],[2.773,"4ln2"]],"ε_tot","Σ H_MM (nats)",xm,ym);
    [["uniform_per_fiber",W],["l2_budget_distributed",P],["concentrated_single",A]].forEach(([mk,col])=>{
      const pts = s4a.exp_leakage_modes.filter(r=>r.mode===mk);
      s += pline(pts.map(r=>[xm(r.eps_tot),ym(r.h_fp_sum)]), col, 1.3, "4,3");
      s += pline(pts.map(r=>[xm(r.eps_tot),ym(r.marg_sum_mm)]), col, 2.2);
      pts.forEach(r => s += dot(xm(r.eps_tot), ym(r.marg_sum_mm), col, 4, `${mk} ε=${r.eps_tot}: H_MM=${r.marg_sum_mm.toFixed(4)} (FP ${r.h_fp_sum.toFixed(4)})`));
    });
    document.getElementById('plot4aLeak').innerHTML = s + '</svg>';
  }

  // IV-B (a) Levy alpha
  {
    const w=520,h=280,pad={l:54,r:16,t:14,b:38},pw=w-pad.l-pad.r,ph=h-pad.t-pad.b;
    const xm = a => pad.l + (a-1.15)/0.92*pw, ym = p => pad.t + ph - ((p-0.35)/0.70)*ph;
    let s = makeAxesSVG(w,h,pad,[[1.2,"1.2"],[1.4,"1.4"],[1.6,"1.6"],[1.8,"1.8"],[2,"2.0"]],[[0.4,"40%"],[0.5,"50%"],[0.75,"75%"],[0.95,"95%"],[1,"100%"]],"α","Selection Rate",xm,ym);
    s += `<line x1="${pad.l}" y1="${ym(0.95)}" x2="${pad.l+pw}" y2="${ym(0.95)}" stroke="${A}" stroke-dasharray="4,3"/>`;
    s += pline(s4b.exp_levy_alpha.map(d=>[xm(d.alpha),ym(d.f_theory_lin)]), FG, 1.6, "5,3");
    s += pline(s4b.exp_levy_alpha.map(d=>[xm(d.alpha),ym(d.rate)]), P, 2.2);
    s4b.exp_levy_alpha.forEach(d => {
      s += ebar(xm(d.alpha), ym(d.ci_lo), ym(d.ci_hi), P);
      s += dot(xm(d.alpha), ym(d.rate), P, 4.3, `α=${d.alpha}: ${(100*d.rate).toFixed(1)}% vs lin ${(100*d.f_theory_lin).toFixed(1)}%`);
    });
    s4b.exp_levy_nulls.forEach(d => {
      s += ebar(xm(d.alpha), ym(d.ci_lo), ym(d.ci_hi), G);
      s += dot(xm(d.alpha), ym(d.rate), G, 4.5, `Null α=${d.alpha}: ${(100*d.rate).toFixed(1)}% (p=${d.p_binom.toFixed(3)})`);
    });
    document.getElementById('plot4bAlpha').innerHTML = s + '</svg>';
  }
  // IV-B (b) Tau scaling
  {
    const w=520,h=280,pad={l:54,r:16,t:14,b:38},pw=w-pad.l-pad.r,ph=h-pad.t-pad.b;
    const xm = t => pad.l + t/96*pw, ym = p => pad.t + ph - ((p-0.5)/0.55)*ph;
    let s = makeAxesSVG(w,h,pad,[[5,"5"],[15,"15"],[45,"45"],[90,"90"]],[[0.5,"50%"],[0.7,"70%"],[0.9,"90%"],[1,"100%"]],"τ_u","Selection Rate",xm,ym);
    [[2.0,P],[1.5,G],[1.2,W]].forEach(([av,col])=>{
      const pts = s4b.exp_levy_tau.filter(d=>Math.abs(d.alpha-av)<1e-4);
      s += pline(pts.map(d=>[xm(d.tau_u),ym(d.f_theory_lin)]), col, 1.3, "4,3");
      s += pline(pts.map(d=>[xm(d.tau_u),ym(d.rate)]), col, 2.2);
      pts.forEach(d => s += dot(xm(d.tau_u), ym(d.rate), col, 4, `α=${av}, τ=${d.tau_u}: ${(100*d.rate).toFixed(1)}%`));
    });
    document.getElementById('plot4bTau').innerHTML = s + '</svg>';
  }
  // IV-B (c) Jump-Diffusion bars
  {
    const jd = s4b.exp_jump_diffusion;
    const w=520,h=280,pad={l:54,r:16,t:14,b:38},pw=w-pad.l-pad.r,ph=h-pad.t-pad.b;
    const xm = i => pad.l + (i+0.5)/jd.length*pw, ym = p => pad.t + ph - (p/1.08)*ph;
    let s = makeAxesSVG(w,h,pad,jd.map((d,i)=>[i,i===0?'Gauss':String(d.lambda_j)]),[[0,"0%"],[0.5,"50%"],[1,"100%"]],"Jump Rate λ_J","Rate / Survival",xm,ym);
    jd.forEach((d,i)=>{
      const x = xm(i), bw = 18;
      s += `<rect x="${x-bw-1}" y="${ym(d.ig_rate)}" width="${bw}" height="${pad.t+ph-ym(d.ig_rate)}" fill="${P}"><title>Ignition ${(100*d.ig_rate).toFixed(1)}%</title></rect>`;
      s += `<rect x="${x+1}" y="${ym(d.latch_survival)}" width="${bw}" height="${pad.t+ph-ym(d.latch_survival)}" fill="${W}"><title>Latch survival ${(100*d.latch_survival).toFixed(1)}%, FET=${d.mean_fet.toFixed(1)}</title></rect>`;
    });
    document.getElementById('plot4bJD').innerHTML = s + '</svg>';
  }
  // IV-B (d) Levy fiber
  {
    const lf = s4b.exp_levy_fiber;
    const w=520,h=280,pad={l:54,r:16,t:14,b:38},pw=w-pad.l-pad.r,ph=h-pad.t-pad.b;
    const xm = e => pad.l + e/0.125*pw, ym = v => pad.t + ph - v/0.78*ph;
    let s = makeAxesSVG(w,h,pad,[[0,"0"],[0.03,"0.03"],[0.06,"0.06"],[0.09,"0.09"],[0.12,"0.12"]],[[0,"0"],[0.35,"0.35"],[0.693,"ln2"]],"ε_leak","H(Q_⊥|Ω) (nats)",xm,ym);
    s += pline(lf.map(d=>[xm(d.eps_leak),ym(d.l_qf12_gauss_ref)]), A, 1.5, "3,3");
    s += pline(lf.map(d=>[xm(d.eps_leak),ym(d.h_fp_gauss_ref)]), FG, 1.5, "5,3");
    s += pline(lf.map(d=>[xm(d.eps_leak),ym(d.h_mm)]), P, 2.2);
    lf.forEach(d=>{
      s += ebar(xm(d.eps_leak), ym(d.mm_lo5), ym(d.mm_ucl95), P);
      s += dot(xm(d.eps_leak), ym(d.h_mm), P, 4.2, `ε=${d.eps_leak}: H_MM=${d.h_mm.toFixed(4)} (Gauss FP ${d.h_fp_gauss_ref.toFixed(4)})`);
    });
    document.getElementById('plot4bFiber').innerHTML = s + '</svg>';
  }

  // IV-C (a) Topo Jc
  {
    const w=520,h=280,pad={l:54,r:16,t:14,b:38},pw=w-pad.l-pad.r,ph=h-pad.t-pad.b;
    const lm = j => Math.log10(1 + 4*j), lmax = lm(5.0);
    const xm = j => pad.l + lm(j)/lmax*pw, ym = p => pad.t + ph - (p/1.06)*ph;
    let s = makeAxesSVG(w,h,pad,[[0,"0"],[0.15,"0.15"],[0.5,"0.5"],[1.5,"1.5"],[5,"5.0"]],[[0,"0%"],[0.5,"50%"],[1,"100%"]],"Coupling J (log-compressed)","Consensus / Chimera",xm,ym);
    [["complete_K8",P],["ring_C8",G],["modular_2xK4",W]].forEach(([tn,col])=>{
      const pts = s4c.exp_topology_jc.filter(d=>d.topology===tn);
      s += pline(pts.map(d=>[xm(d.J),ym(d.unan_rate)]), col, 2.2);
      s += pline(pts.map(d=>[xm(d.J),ym(d.chimera_rate)]), col, 1.3, "4,3");
      pts.forEach(d=>s+=dot(xm(d.J), ym(d.unan_rate), col, 3.8, `${tn} J=${d.J}: unan=${(100*d.unan_rate).toFixed(1)}%, chim=${(100*d.chimera_rate).toFixed(1)}%`));
    });
    document.getElementById('plot4cTopo').innerHTML = s + '</svg>';
  }
  renderTraj(currentTraj);
  // IV-C (c) sqrt(N)
  {
    const w=520,h=280,pad={l:54,r:16,t:14,b:38},pw=w-pad.l-pad.r,ph=h-pad.t-pad.b;
    const xm = n => pad.l + (n-0.2)/16.8*pw, ym = p => pad.t + ph - ((p-0.65)/0.39)*ph;
    let s = makeAxesSVG(w,h,pad,[[1,"1"],[4,"4"],[8,"8"],[16,"16"]],[[0.7,"70%"],[0.85,"85%"],[0.95,"95%"],[1,"100%"]],"Network Size N","MF Positive Rate",xm,ym);
    [["fixed_h_tilde",P],["const_h_sys",G]].forEach(([mk,col])=>{
      const pts = s4c.exp_collective_N.filter(d=>d.mode===mk);
      s += pline(pts.map(d=>[xm(d.N),ym(d.phi_theory)]), col, 1.3, "4,3");
      s += pline(pts.map(d=>[xm(d.N),ym(d.mf_rate)]), col, 2.2);
      pts.forEach(d=>{ s += ebar(xm(d.N), ym(d.ci_lo), ym(d.ci_hi), col); s += dot(xm(d.N), ym(d.mf_rate), col, 4, `${mk} N=${d.N}: ${(100*d.mf_rate).toFixed(1)}%`); });
    });
    document.getElementById('plot4cScale').innerHTML = s + '</svg>';
  }
  // IV-C (d) Theta resilience
  {
    const w=520,h=280,pad={l:54,r:16,t:14,b:38},pw=w-pad.l-pad.r,ph=h-pad.t-pad.b;
    const xm = t => pad.l + t/1.05*pw, ym = p => pad.t + ph - ((p-0.4)/0.65)*ph;
    let s = makeAxesSVG(w,h,pad,[[0,"0"],[0.15,"0.15"],[0.35,"0.35"],[0.65,"0.65"],[1,"1.0"]],[[0.5,"50%"],[0.75,"75%"],[1,"100%"]],"Loop Noise θ_u","MF Positive Rate",xm,ym);
    [[8,P],[1,W]].forEach(([nv,col])=>{
      const pts = s4c.exp_collective_theta.filter(d=>d.N===nv);
      s += pline(pts.map(d=>[xm(d.theta_u),ym(d.phi_theory)]), col, 1.3, "4,3");
      s += pline(pts.map(d=>[xm(d.theta_u),ym(d.mf_rate)]), col, 2.2);
      pts.forEach(d=>{ s += ebar(xm(d.theta_u), ym(d.ci_lo), ym(d.ci_hi), col); s += dot(xm(d.theta_u), ym(d.mf_rate), col, 4, `N=${nv} θ=${d.theta_u}: ${(100*d.mf_rate).toFixed(1)}%`); });
    });
    document.getElementById('plot4cTheta').innerHTML = s + '</svg>';
  }
  // IV-C (e) Fiber sync
  {
    const fs = s4c.exp_fiber_sync;
    const w=520,h=280,pad={l:54,r:46,t:14,b:38},pw=w-pad.l-pad.r,ph=h-pad.t-pad.b;
    const xm = j => pad.l + j/1.25*pw, yml = k => pad.t + ph - ((k-0.5)/8.0)*ph, ymr = m => pad.t + ph - (m/0.75)*ph;
    let s = makeAxesSVG(w,h,pad,[[0,"0"],[0.15,"0.15"],[0.3,"0.3"],[0.6,"0.6"],[1.2,"1.2"]],[[1,"1"],[4,"4"],[8,"8"]],"J_⊥","K_eff (left) / MI (right)",xm,yml);
    s += pline(fs.map(d=>[xm(d.J_perp),yml(d.k_eff)]), P, 2.2);
    s += pline(fs.map(d=>[xm(d.J_perp),ymr(d.mi_pair_mm)]), W, 2.0, "5,3");
    fs.forEach(d=>{ s += dot(xm(d.J_perp), yml(d.k_eff), P, 4.2, `J_⊥=${d.J_perp}: K_eff=${d.k_eff.toFixed(2)}`); s += dot(xm(d.J_perp), ymr(d.mi_pair_mm), W, 4, `J_⊥=${d.J_perp}: MI=${d.mi_pair_mm.toFixed(3)}`); });
    [[0,"0.0"],[0.35,"0.35"],[0.693,"ln2"]].forEach(([v,lbl])=> s += `<text x="${pad.l+pw+6}" y="${ymr(v)+4}" font-size="10.5" fill="${W}">${lbl}</text>`);
    document.getElementById('plot4cFiber').innerHTML = s + '</svg>';
  }
  // IV-C (f) Adversarial
  {
    const w=520,h=280,pad={l:54,r:16,t:14,b:38},pw=w-pad.l-pad.r,ph=h-pad.t-pad.b;
    const xm = k => pad.l + (k+0.35)/4.7*pw, ym = p => pad.t + ph - p/1.06*ph;
    let s = makeAxesSVG(w,h,pad,[[0,"0/8"],[1,"1/8"],[2,"2/8"],[3,"3/8"],[4,"4/8"]],[[0,"0%"],[0.5,"50%"],[1,"100%"]],"Flipped Nodes k_adv","Unanimous+ / Chimera",xm,ym);
    [["complete_K8",P],["ring_C8",G]].forEach(([tn,col])=>{
      const pts = s4c.exp_adversarial.filter(d=>d.topology===tn);
      s += pline(pts.map(d=>[xm(d.k_adv),ym(d.unan_rate)]), col, 2.2);
      s += pline(pts.map(d=>[xm(d.k_adv),ym(d.chimera_rate)]), col, 1.3, "4,3");
      pts.forEach(d=>{ s += ebar(xm(d.k_adv), ym(d.ci_lo), ym(d.ci_hi), col); s += dot(xm(d.k_adv), ym(d.unan_rate), col, 4, `${tn} k=${d.k_adv}: unan+=${(100*d.unan_rate).toFixed(1)}%`); });
    });
    document.getElementById('plot4cAdv').innerHTML = s + '</svg>';
  }

  // Audit Tables
  let gRows = `<tr><th>Stage</th><th>Gate</th><th>Verdict</th><th>Metric</th><th>Disposition (L0–L3)</th></tr>`;
  lin.stage4_runs.forEach(r => r.gates.forEach(g => {
    gRows += `<tr><td>${esc(r.stage)}</td><td class="mono">${esc(g.id)}</td><td><span class="badge ${g.passed?'badge-pass':'badge-fail'}">${g.passed?'PASS':'LINEAGE FAIL'}</span></td><td class="mono">${esc(g.metric)}</td><td>${esc(g.disposition)}</td></tr>`;
  }));
  document.getElementById('tblGates').innerHTML = gRows;
  document.getElementById('tblPrior').innerHTML = `<tr><th>Run</th><th>Script</th><th>Seed</th><th>Status</th></tr>` +
    lin.prior_paper_lineage.map(p => `<tr><td>${esc(p.run)}</td><td class="mono">${esc(p.script)}</td><td class="mono">${esc(p.seed)}</td><td>${esc(p.status)}</td></tr>`).join('');
}

let currentLam2 = 0, currentTraj = 0;
function renderPortrait(idx) {
  currentLam2 = idx;
  const p = DATA.s4a.exp_k2_portraits[idx];
  const P = cssVar('--primary'), W = cssVar('--warn'), PU = cssVar('--purple'), FG = cssVar('--text'), GR = cssVar('--grid'), BD = cssVar('--border');
  const col = [P, PU, W][idx];
  const w=320,h=250,pad={l:42,r:16,t:14,b:34},pw=w-pad.l-pad.r,ph=h-pad.t-pad.b;
  const xm = q => pad.l + (q+1.5)/3*pw, ym = q => pad.t + ph - (q+1.5)/3*ph;
  let s = makeAxesSVG(w,h,pad,[[-1.5,"-1.5"],[0,"0"],[1.5,"+1.5"]],[[-1.5,"-1.5"],[0,"0"],[1.5,"+1.5"]],`q₁ (PR=${p.pr_emp.toFixed(2)})`,"q₂",xm,ym);
  p.points.forEach(([q1,q2]) => s += `<circle cx="${xm(q1).toFixed(1)}" cy="${ym(q2).toFixed(1)}" r="2.6" fill="${col}" opacity="0.65"/>`);
  document.getElementById('plot4aPort').innerHTML = s + '</svg>';
}
function renderTraj(idx) {
  currentTraj = idx;
  const tr = DATA.s4c.modular_trajectories[idx];
  const P = cssVar('--primary'), W = cssVar('--warn');
  const w=520,h=250,pad={l:46,r:14,t:14,b:34},pw=w-pad.l-pad.r,ph=h-pad.t-pad.b;
  const xm = t => pad.l + t/5360*pw, ym = m => pad.t + ph/2 - m/1.65*(ph/2);
  let s = makeAxesSVG(w,h,pad,[[0,"0"],[1000,"1k"],[3000,"3k"],[5000,"5k"]],[[-1.5,"-1.5"],[0,"0"],[1.5,"+1.5"]],"Time t","mᵢ(t)",xm,ym);
  for (let node=0; node<8; node++) {
    s += pline(tr.samples.map(pt=>[xm(pt.t),ym(pt.m[node])]), node<4?P:W, 1.4);
  }
  document.getElementById('plot4cTraj').innerHTML = s + '</svg>';
}

function updateCalcs() {
  // 4A
  const K = +document.getElementById('inK').value;
  const lam = +document.getElementById('inLam').value;
  const ap = +document.getElementById('inAp').value;
  document.getElementById('valK').textContent = K;
  document.getElementById('valLam').textContent = lam.toFixed(2);
  document.getElementById('valAp').textContent = ap.toFixed(2);
  const rp = -0.50 + 0.70 * 1.44022 * 1.44022;
  const dv = lam < ap ? (rp*rp*(ap-lam))/(4*(ap+(K-1)*lam)*(ap+(K-2)*lam)) : 0;
  const regime = lam < ap ? "Hypercube (2ᴷ wells)" : (Math.abs(lam-ap)<1e-6 ? "O(K) Hypersphere" : "WTA (2K axial wells)");
  document.getElementById('out4aCalc').innerHTML =
    `<span>ΔV_flip = <b>${dv.toFixed(5)}</b></span><span>ΔV/D_⊥ = <b>${(dv/0.05).toFixed(2)}</b></span><span>Regime = <b>${regime}</b></span>`;

  // 4B
  const a = +document.getElementById('inAlpha').value;
  const tau = +document.getElementById('inTau').value;
  const g = +document.getElementById('inG').value;
  document.getElementById('valAlpha').textContent = a.toFixed(2);
  document.getElementById('valTau').textContent = tau;
  document.getElementById('valG').textContent = g.toFixed(1);
  const rig = -0.85 + (1 - Math.exp(-1/0.15));
  const htilde = 0.02 / Math.sqrt(8), gam = Math.sqrt(0.01);
  const za = (htilde/gam)*Math.pow(a,1/a)*Math.pow(rig,1/a-1)*Math.pow((g-rig)*tau,1-1/a);
  const fs = stableCdf(za, a);
  document.getElementById('out4bCalc').innerHTML =
    `<span>z_α = <b>${za.toFixed(3)}</b></span><span>F_Sα(z_α) = <b>${(100*fs).toFixed(2)}%</b></span><span>τ_u exponent = <b>${(1-1/a).toFixed(3)}</b></span>`;

  // 4C
  const topo = document.getElementById('inTopo').value;
  const netN = +document.getElementById('inNetN').value;
  document.getElementById('valNetN').textContent = netN;
  const tMap = {K8: DATA.s4c.topologies[0], C8: DATA.s4c.topologies[1], MOD: DATA.s4c.topologies[2]}[topo];
  const z0_45 = htilde * Math.sqrt((4-rig)*45/(0.01*rig));
  const snrGain = Math.sqrt(netN);
  document.getElementById('out4cCalc').innerHTML =
    `<span>λ₂ = <b>${tMap.lambda2.toFixed(4)}</b></span><span>J_c = r_ig/λ₂ = <b>${tMap.Jc_theory.toFixed(4)}</b></span><span>K_N SNR gain = <b>√${netN} = ${snrGain.toFixed(2)}×</b></span><span>Φ(√N·z₀) = <b>${(100*normCdf(snrGain*z0_45)).toFixed(3)}%</b></span>`;
}

document.querySelectorAll('[data-tab]').forEach(btn => btn.addEventListener('click', () => {
  document.querySelectorAll('[data-tab]').forEach(b=>b.classList.remove('active'));
  btn.classList.add('active');
  document.querySelectorAll('.panel').forEach(p=>p.classList.remove('active'));
  document.getElementById('tab-' + btn.dataset.tab).classList.add('active');
}));
document.querySelectorAll('[data-lam2]').forEach(btn => btn.addEventListener('click', () => {
  document.querySelectorAll('[data-lam2]').forEach(b=>b.classList.remove('active'));
  btn.classList.add('active');
  renderPortrait(+btn.dataset.lam2);
}));
document.querySelectorAll('[data-traj]').forEach(btn => btn.addEventListener('click', () => {
  document.querySelectorAll('[data-traj]').forEach(b=>b.classList.remove('active'));
  btn.classList.add('active');
  renderTraj(+btn.dataset.traj);
}));
['inK','inLam','inAp','inAlpha','inTau','inG','inTopo','inNetN'].forEach(id => {
  document.getElementById(id).addEventListener('input', updateCalcs);
});
document.getElementById('themeBtn').addEventListener('click', () => {
  const html = document.documentElement;
  const next = html.getAttribute('data-theme') === 'light' ? 'dark' : 'light';
  html.setAttribute('data-theme', next);
  document.getElementById('themeBtn').textContent = next === 'light' ? 'Dark Mode' : 'Light Mode';
  renderAll();
});

renderAll();
updateCalcs();
</script>
</body>
</html>
"""


def main() -> int:
    DOCS.mkdir(parents=True, exist_ok=True)
    payload = {
        "s0": load_json("stage0_baseline.json"),
        "s4a": load_json("stage4a_multi_dof.json"),
        "s4b": load_json("stage4b_nongaussian.json"),
        "s4c": load_json("stage4c_network.json"),
        "lineage": load_json("audit_lineage.json"),
    }
    raw_json = json.dumps(payload, separators=(",", ":"), ensure_ascii=False)
    out = HTML_TEMPLATE.replace("__DATA_PAYLOAD__", raw_json)
    out_path = DOCS / "index.html"
    out_path.write_text(out, encoding="utf-8")
    print(f"[build_dashboard] Wrote {out_path} ({len(out):,} bytes).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
